#include "AnniversaryHero.h"

namespace {
AnnivOption readMove(const Action& a) {
    return {static_cast<int>(a.action_id()), {a.card_ids().begin(),a.card_ids().end()},
            {a.dst_ids().begin(),a.dst_ids().end()}, {a.args().begin(),a.args().end()},
            12, {}, static_cast<int>(a.action_type())};
}
}

AnniversaryHero::AnniversaryHero(GameGrail* game, int seat, int role, int color)
    : PlayerEntity(game,seat,color) {
    roleID = role;
    coverCardsMax = 0;
    if (role == 205 || role == 211) crossMax = 3;
    if (role == 209) crossMax = 1;
    if (role == 217) crossMax = 0;
}

std::vector<LocalSkillAction> AnniversaryHero::legalActions(int allowed, bool mayPass) {
    std::vector<LocalSkillAction> result;
    for (const auto& option : activeSkills()) {
        Action a;
        a.set_src_id(id); a.set_action_type(option.type); a.set_action_id(option.skill);
        for (int c : option.cards) a.add_card_ids(c);
        for (int t : option.targets) a.add_dst_ids(t);
        for (int arg : option.args) a.add_args(arg);
        if (v_allow_action(&a,allowed,mayPass) == GE_SUCCESS)
            result.push_back({std::move(a),option.label,option.score});
    }
    return result;
}

int AnniversaryHero::validate(Action* action) {
    if (action->src_id()!=id) return GE_INVALID_ACTION;
    const auto move = readMove(*action);
    for (const auto& legal : activeSkills())
        if (legal.skill == move.skill && legal.type == move.type && legal.cards == move.cards &&
            legal.targets == move.targets && legal.args == move.args) return GE_SUCCESS;
    return GE_INVALID_ACTION;
}
int AnniversaryHero::v_magic_skill(Action* a) { return validate(a); }
int AnniversaryHero::v_special_skill(Action* a) { return validate(a); }
int AnniversaryHero::v_attack_skill(Action* a) { return validate(a); }
int AnniversaryHero::perform(int& step, Action* a) {
    return resolveSkill(step,readMove(*a));
}
int AnniversaryHero::p_magic_skill(int& step, Action* a) { return perform(step,a); }
int AnniversaryHero::p_attack_skill(int& step, Action* a) { return perform(step,a); }
int AnniversaryHero::p_special_skill(int& step, Action* a) { return perform(step,a); }

int AnniversaryHero::ask(int skill, const std::vector<AnnivOption>& options, bool optional) {
    return askAs(id,skill,options,optional);
}
int AnniversaryHero::askAs(int chooser, int skill, const std::vector<AnnivOption>& options, bool optional) {
    if (options.empty()) return -1;
    CommandRequest request;
    Coder::askForSkill(chooser,skill,request);
    pending = &options;
    pendingSeat = chooser;
    pendingSkill = skill;
    pendingOptional = optional;
    const bool accepted = engine->waitForOne(chooser,MSG_CMD_REQ,request);
    pending = nullptr;
    void* reply = nullptr;
    if (accepted && engine->getReply(chooser,reply)==GE_SUCCESS) {
        auto* response = static_cast<Respond*>(reply);
        if (response->args_size() && response->args(0) < options.size())
            return static_cast<int>(response->args(0));
    }
    if(optional) return -1;
    return static_cast<int>(std::max_element(options.begin(),options.end(),
        [](const AnnivOption& a,const AnnivOption& b){return a.score<b.score;})-options.begin());
}

LocalSkillResponses AnniversaryHero::pendingResponses() {
    LocalSkillResponses replies;
    replies.optional = pendingOptional;
    for (size_t i=0; i<pending->size(); ++i) {
        const auto& option=(*pending)[i];
        Respond reply;
        reply.set_src_id(pendingSeat); reply.set_respond_id(pendingSkill); reply.add_args(static_cast<int>(i));
        for (int c : option.cards) reply.add_card_ids(c);
        for (int t : option.targets) reply.add_dst_ids(t);
        replies.choices.push_back({std::move(reply),option.label,option.score});
    }
    return replies;
}

void AnniversaryHero::notice(int skill, int target) {
    SkillMsg msg;
    Coder::skillNotice(id,target,skill,msg);
    engine->sendMessage(-1,MSG_SKILL,msg);
}
void AnniversaryHero::draw(int target, int n, int skill) {
    if (n<=0) return;
    HARM move{}; move.srcID=id; move.cause=skill; move.point=n; move.type=HARM_NONE;
    engine->setStateMoveCardsToHand(-1,DECK_PILE,target,DECK_HAND,n,{},move,false);
}
void AnniversaryHero::damage(int target, int n, int skill) {
    if (n<=0) return;
    HARM harm{}; harm.srcID=id; harm.cause=skill; harm.point=n; harm.type=HARM_MAGIC;
    engine->setStateTimeline3(target,harm);
}
void AnniversaryHero::discard(const std::vector<int>& cards, int skill) {
    if (!cards.empty()) engine->setStateMoveCardsNotToHand(id,DECK_HAND,-1,DECK_DISCARD,cards.size(),cards,id,skill,true);
}
void AnniversaryHero::pay(int n, bool gemsOnly) {
    const int c=gemsOnly ? 0 : std::min(n,crystal);
    setCrystal(crystal-c);
    setGem(gem-(n-c));
    GameInfo info; Coder::energyNotice(id,gem,crystal,info);
    engine->sendMessage(-1,MSG_GAME,info);
}
std::vector<int> AnniversaryHero::players(int team) {
    std::vector<int> result;
    for (int i=0; i<engine->getGameMaxPlayers(); ++i)
        if (team==-1 || engine->getPlayerEntity(i)->getColor()==team) result.push_back(i);
    return result;
}

bool GameGrail::effectsSuppressed(int seat) {
    if (!roleInited) return false;
    for (int i=0; i<getGameMaxPlayers(); ++i) {
        auto* hero = dynamic_cast<AnniversaryHero*>(getPlayerEntity(i));
        if (hero && hero->suppressesBasicEffects(seat)) return true;
    }
    return false;
}

int GameGrail::nextTurnSeat(int current) {
    std::vector<int> ring;
    for (auto* p=getPlayerEntity(current); ring.size()<static_cast<size_t>(getGameMaxPlayers()); p=p->getPost())
        ring.push_back(p->getID());
    for (int i=0; i<getGameMaxPlayers(); ++i) {
        auto* h=dynamic_cast<AnniversaryHero*>(getPlayerEntity(i));
        const int before=h ? h->followsSeat() : -1;
        if (before<0 || before==i) continue;
        ring.erase(std::find(ring.begin(),ring.end(),i));
        auto pos=std::find(ring.begin(),ring.end(),before);
        ring.insert(pos+1,i);
    }
    auto it=std::find(ring.begin(),ring.end(),current);
    return ++it==ring.end() ? ring.front() : *it;
}
