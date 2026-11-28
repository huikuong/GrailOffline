#include "AnnivVariants.h"
#include "AnnivExtras.h"
#include <algorithm>
#include <functional>

namespace {
using Ids = std::vector<int>;
using Options = std::vector<AnnivOption>;

class AfterVariantEffect final : public GrailState {
public:
    explicit AfterVariantEffect(std::function<void()> effect)
        : GrailState(STATE_IDLE), effect(std::move(effect)) {}
    int handle(GameGrail* game) override {
        auto run = std::move(effect);
        game->popGameState();
        run();
        return GE_SUCCESS;
    }
private:
    std::function<void()> effect;
};

bool magicCard(int c) { return getCardByID(c)->getType() == TYPE_MAGIC; }
bool realMissile(int c) { return getCardByID(c)->getName() == NAME_MISSILE; }
int element(int c) { return getCardByID(c)->getElement(); }
bool labelled(int c, int skill) { return getCardByID(c)->checkSpeciality(skill); }

class Variant : public AnniversaryHero {
public:
    using AnniversaryHero::AnniversaryHero;
protected:
    PlayerEntity& at(int seat) { return *engine->getPlayerEntity(seat); }
    void after(std::function<void()> effect) {
        engine->pushGameState(new AfterVariantEffect(std::move(effect)));
    }
    void drop(int seat, int n, int skill, bool show=false) {
        n = std::min(n, at(seat).getHandCardNum());
        if (n > 0) engine->pushGameState(new StateRequestHand(seat,{HARM_NONE,n,id,skill},-1,DECK_DISCARD,show));
    }
    void dropCard(int seat,int card,int skill) {
        engine->setStateMoveOneCardNotToHand(seat,DECK_HAND,-1,DECK_DISCARD,card,id,skill,true);
    }
    void heal(int seat, int n) {
        at(seat).addCrossNum(n);
        GameInfo info;
        Coder::crossNotice(seat,at(seat).getCrossNum(),info);
        engine->sendMessage(-1,MSG_GAME,info);
    }
    bool offer(int skill, int score=18) {
        return ask(skill,{{skill,{},{},{},score,"发动"}})>=0;
    }
    int chooseCard(int seat,int skill,const std::function<bool(int)>& legal,bool optional=true) {
        Options opts;
        for(int card : at(seat).getHandCards()) if(legal(card))
            opts.push_back({skill,{card},{},{},(realMissile(card)?16:20),"选择手牌"});
        const int which=opts.empty() ? -1 : askAs(seat,skill,opts,optional);
        return which<0 ? -1 : opts[which].cards.front();
    }
    std::vector<int> inTurnOrder(const Ids& selected) {
        Ids out;
        auto* p=getPost();
        for(int i=0;i<engine->getGameMaxPlayers();++i,p=p->getPost())
            if(std::find(selected.begin(),selected.end(),p->getID())!=selected.end()) out.push_back(p->getID());
        return out;
    }
    void payOrHit(int target,int skill,std::function<void()> ifDeclined) {
        int card=chooseCard(target,skill,magicCard);
        if(card>=0) dropCard(target,card,skill);
        else ifDeclined();
    }
    void teamGain(int g,int c) {
        engine->gainTeamStones(id,g,c);
        GameInfo n;
        if(color==RED) {n.set_red_gem(teamArea->getGem(color));n.set_red_crystal(teamArea->getCrystal(color));}
        else {n.set_blue_gem(teamArea->getGem(color));n.set_blue_crystal(teamArea->getCrystal(color));}
        engine->sendMessage(-1,MSG_GAME,n);
    }
    virtual bool convertsMissile(int) const {return false;}
    virtual bool reverseMissile() const {return false;}
    void missileOptions(Options& opts,int skill) {
        for(int c : handCards) if(convertsMissile(c) && !realMissile(c))
            for(int t:players(1-color)) if(v_missile(c,t)==GE_SUCCESS)
                opts.push_back({skill,{c},{t},{},24,"作为魔弹"});
    }
    void launch(int card,int target,int skill) {
        notice(skill,target);
        engine->pushGameState(StateMissiled::create(engine,card,target,id));
        engine->setStateUseCard(card,target,id);
    }
    int v_missile(int card,int target,bool real=true) override {
        if(v_remissile(card,real)!=GE_SUCCESS) return GE_INVALID_CARDID;
        return target==firstMissileTarget(false) || (reverseMissile() && target==firstMissileTarget(true))
               ? GE_SUCCESS : GE_INVALID_PLAYERID;
    }
    int v_remissile(int card,bool real=true) override {
        if(real && checkOneHandCard(card)!=GE_SUCCESS) return GE_INVALID_CARDID;
        return realMissile(card) || convertsMissile(card) ? GE_SUCCESS : GE_INVALID_CARDID;
    }
};

class ExArcher final : public Variant {
public:
    using Variant::Variant;
    Options activeSkills() override {
        Options out;
        for(int t:players()) {
            for(int c:handCards) if(labelled(c,SHAN_GUANG_XIAN_JING))
                out.push_back({sid(3),{c},{t},{},at(t).getColor()!=color?36:-50,"闪光陷阱"});
            if(getEnergy()) {
                int draws=std::max(0,5-at(t).getHandCardNum());
                out.push_back({sid(4),{},{t},{},at(t).getColor()==color?25+draws*3:8-draws*3,"狙击"});
            }
        }
        return out;
    }
    int resolveSkill(int& step,const AnnivOption& move) override {
        int t=move.targets[0];
        notice(move.skill,t);
        if(move.skill==sid(3)) {
            damage(t,2,move.skill);
            discard(move.cards,move.skill);
        } else {
            pay(1); addAction(ACTION_ATTACK,move.skill);
            draw(t,std::max(0,5-at(t).getHandCardNum()),move.skill);
        }
        step=STEP_DONE; return GE_URGENT;
    }
    int p_timeline_1(int&,CONTEXT_TIMELINE_1* c) override {
        if(c->attack.srcID!=id) return GE_SUCCESS;
        const int card=c->attack.cardID;
        if(element(card)==ELEMENT_WIND) {
            notice(sid(1),c->attack.dstID);
            if(c->hitRate==RATE_NORMAL) c->hitRate=RATE_NOREATTACK;
        }
        if(labelled(card,JING_ZHUN_SHE_JI) && offer(sid(3))) {
            notice(sid(3),c->attack.dstID); c->hitRate=RATE_NOMISS;
            c->harm.point=std::max(0,c->harm.point-1);
        }
        return GE_SUCCESS;
    }
    int p_timeline_2_miss(int& step,CONTEXT_TIMELINE_2_MISS* c) override {
        if(c->srcID!=id || !c->isActive) return GE_SUCCESS;
        int card=chooseCard(id,sid(2),magicCard);
        if(card<0) return GE_SUCCESS;
        notice(sid(2),c->dstID);damage(c->dstID,2,sid(2));discard({card},sid(2));
        step=STEP_DONE;return GE_URGENT;
    }
};

class Greedy final : public Variant {
    bool usedHole=false;
    bool convertsMissile(int c) const override { return element(c)==ELEMENT_FIRE || element(c)==ELEMENT_THUNDER; }
public:
    using Variant::Variant;
    int p_before_turn_begin(int&,int) override {usedHole=false;return GE_SUCCESS;}
    Options activeSkills() override {
        Options out;
        Ids enemies=players(1-color);
        for(int t:enemies) for(int c:handCards) if(magicCard(c) && !usedHole)
            out.push_back({sid(1),{c},{t},{},36,"贪欲黑洞"});
        missileOptions(out,sid(3));
        if(!usedHole && getEnergy()) for(size_t a=0;a<enemies.size();++a) for(size_t b=a+1;b<enemies.size();++b) {
            Ids ts{enemies[a],enemies[b]};
            out.push_back({sid(4),{},ts,{0},33,"保留团队星石"});
            if(teamArea->getEnergy(color)) out.push_back({sid(4),{},ts,{1},
                teamArea->getEnergy(color)>=2?42:10,"移除全部团队星石"});
        }
        return out;
    }
    int resolveSkill(int& step,const AnnivOption& m) override {
        int t=m.targets[0], skill=m.skill;
        if(skill==sid(3)) launch(m.cards[0],t,skill);
        else if(skill==sid(1)) {
            usedHole=true;notice(skill,t);
            after([=]{teamGain(0,1);payOrHit(t,skill,[=]{damage(t,2,skill);addAction(ACTION_MAGIC,skill);});});
            discard(m.cards,skill);
        } else {
            notice(skill,t); pay(1);
            int value=1;
            if(m.args[0]) {
                value+=teamArea->getEnergy(color)/2;
                if(teamArea->getGem(color)>1) after([=]{
                    if(teamArea->getMorale(1-color)<=0) return;
                    teamArea->setMorale(color,teamArea->getMorale(color)+1);
                    teamArea->setMorale(1-color,teamArea->getMorale(1-color)-1);
                    if(!teamArea->getMorale(1-color)) engine->pushGameState(new StateGameOver(color));
                });
                teamArea->setCrystal(color,0); teamArea->setGem(color,0);
            }
            Ids order=inTurnOrder(m.targets);
            for(auto it=order.rbegin();it!=order.rend();++it) damage(*it,value,skill);
        }
        step=STEP_DONE; return GE_URGENT;
    }
    int p_timeline_6(int&,CONTEXT_TIMELINE_6* ctx) override {
        if(ctx->harm.cause==CAUSE_MISSILE && ctx->harm.srcID==id && ctx->harm.point>0 &&
           at(ctx->dstID).getColor()!=color && offer(sid(2))) {
            notice(sid(2),ctx->dstID);teamGain(0,1);
        }
        return GE_SUCCESS;
    }
};

class Envious final : public Variant {
    int quota=0;
    bool convertsMissile(int c) const override { return element(c)==ELEMENT_EARTH || element(c)==ELEMENT_WIND; }
    bool reverseMissile() const override {return quota==23202;}
public:
    using Variant::Variant;
    int followUp(int cause){
        if(cause==23202){
            for(int c:handCards)if(realMissile(c) || convertsMissile(c))return 3;
            return -1;
        }
        if(cause==23204 && getEnergy()>0)for(int t:players(1-color))for(int c:handCards)
            if(at(t).getHandCardNum()>getHandCardNum() && PlayerEntity::v_attack(c,t)==GE_SUCCESS)return 1;
        return -1;
    }
    Options activeSkills() override {
        Options out;missileOptions(out,sid(3));return out;
    }
    int resolveSkill(int& step,const AnnivOption& m) override {
        launch(m.cards[0],m.targets[0],m.skill);step=STEP_DONE;return GE_URGENT;
    }
    int p_before_turn_begin(int&,int) override {quota=0;return GE_SUCCESS;}
    int p_timeline_2_miss(int& step,CONTEXT_TIMELINE_2_MISS* c) override {
        if(c->srcID!=id || !c->isActive) return GE_SUCCESS;
        Options opts;
        for(int t:players()) opts.push_back({sid(1),{},{t},{},at(t).getColor()!=color?25:-38,"醋意羞心"});
        auto choice=ask(sid(1),opts);
        if(choice<0) return GE_SUCCESS;
        int t=opts[choice].targets[0];notice(sid(1),t);
        payOrHit(t,sid(1),[=]{damage(t,2,sid(1));teamGain(0,1);});
        step=STEP_DONE;return GE_URGENT;
    }
    int p_timeline_2_hit(int&,CONTEXT_TIMELINE_2_HIT* c) override {
        if(c->attack.srcID==id && c->attack.isActive && !containsAction(sid(2))) addAction(ACTION_MAGIC,sid(2));
        return GE_SUCCESS;
    }
    int p_after_attack(int&,int player) override {return afterAction(player);}
    int p_after_magic(int&,int player) override {return afterAction(player);}
    int afterAction(int player) {
        if(player!=id) return GE_SUCCESS;
        quota=0;
        if(getEnergy() && !containsAction(sid(4))) {
            for(int c:handCards) for(int t:players(1-color))
                if(at(t).getHandCardNum()>getHandCardNum() && PlayerEntity::v_attack(c,t)==GE_SUCCESS) {
                    addAction(ACTION_ATTACK,sid(4)); return GE_SUCCESS;
                }
        }
        return GE_SUCCESS;
    }
    int v_additional_action(int chosen) override {
        if(chosen==sid(4) && !getEnergy()) return GE_INVALID_ACTION;
        return PlayerEntity::v_additional_action(chosen);
    }
    int p_additional_action(int chosen) override {
        if(v_additional_action(chosen)!=GE_SUCCESS) return GE_INVALID_ACTION;
        quota=chosen;
        if(chosen==sid(4)) pay(1);
        return PlayerEntity::p_additional_action(chosen);
    }
    int v_allow_action(Action* a,int allowed,bool pass) override {
        if(quota==sid(2) && a->action_type()!=ACTION_NONE &&
           !(a->action_type()==ACTION_MAGIC_SKILL && a->action_id()==sid(3)) &&
           !(a->action_type()==ACTION_MAGIC && a->card_ids_size() && realMissile(a->card_ids(0))))
            return GE_INVALID_ACTION;
        return PlayerEntity::v_allow_action(a,allowed,pass);
    }
    int v_attack(int card,int t,bool real=true) override {
        if(quota==sid(4) && at(t).getHandCardNum()<=getHandCardNum()) return GE_INVALID_PLAYERID;
        return PlayerEntity::v_attack(card,t,real);
    }
};

class CurseMage final : public Variant {
    Options targetSets(int skill,bool donors,bool doubled,bool fire) {
        Options opts;
        auto all=players();
        auto value=[&](int t){
            if(donors) return at(t).getCrossNum()>0 ? (at(t).getColor()!=color ? 40:8) : 1;
            if(fire) return at(t).getColor()!=color ? 35+at(t).getHandCardNum():-45;
            return at(t).getColor()==color ? at(t).getHandCardNum()*3:2;
        };
        for(size_t a=0;a<all.size();++a) {
            int t=all[a];
            if(donors && t==id) continue;
            if(!doubled) opts.push_back({skill,{},{t},{},value(t),"选择目标"});
            else for(size_t b=a+1;b<all.size();++b) {
                int u=all[b];
                if(!donors || u!=id) opts.push_back({skill,{},{t,u},{},value(t)+value(u),"选择两名目标"});
            }
        }
        return opts;
    }
    void chant(int skill) {
        if(getCoverCardNum()>=getCoverCardMax()) return;
        int card=chooseCard(id,sid(3),[](int){return true;});
        if(card>=0){
            notice(sid(3),id);
            engine->setStateMoveOneCardNotToHand(id,DECK_HAND,id,DECK_COVER,card,id,skill,false);
        }
    }
    void spell(bool fire,int amount,bool fromCover) {
        int skill=sid(fire?1:2);
        bool doubled=getEnergy()>0 && offer(sid(5),12);
        if(doubled){notice(sid(5));pay(1);}
        auto options=targetSets(skill,false,doubled,fire);
        const int i=ask(skill,options,false);
        if(i<0) return;
        Ids targets=inTurnOrder(options[i].targets);
        if(fire) {
            after([=]{drop(id,1,skill);});
            after([=]{draw(id,1,skill);});
            for(auto t=targets.rbegin();t!=targets.rend();++t)damage(*t,amount,skill);
        } else {
            after([=]{
                auto choices=targetSets(skill,true,doubled,false);
                int idx=ask(skill,choices,false);
                if(idx<0)return;
                for(int t:inTurnOrder(choices[idx].targets)) if(at(t).getCrossNum()>0) {
                    at(t).subCrossNum(1);heal(id,1);
                }
            });
            for(auto t=targets.rbegin();t!=targets.rend();++t){
                int seat=*t; after([=]{drop(seat,amount,skill);});
            }
        }
        if(!fromCover) chant(skill);
    }
public:
    CurseMage(GameGrail* game,int seat,int role,int color):Variant(game,seat,role,color){coverCardsMax=2;}
    Options activeSkills() override {
        Options out;
        for(int c:handCards) if(element(c)==ELEMENT_FIRE || element(c)==ELEMENT_WATER)
            out.push_back({sid(element(c)==ELEMENT_FIRE?1:2),{c},{},{},28,"发动咒符"});
        return out;
    }
    int resolveSkill(int& step,const AnnivOption& m) override {
        const bool fire=m.skill==sid(1);
        notice(m.skill);
        after([=]{spell(fire,1,false);});
        discard(m.cards,m.skill);step=STEP_DONE;return GE_URGENT;
    }
    int p_timeline_2_hit(int& step,CONTEXT_TIMELINE_2_HIT* ctx) override {
        if(ctx->attack.srcID!=id || !ctx->attack.isActive || coverCards.empty()) return GE_SUCCESS;
        Options opts;
        for(int c:coverCards) for(int mode:{1,2}) {
            opts.push_back({sid(4),{c},{},{mode,0},21,mode==1?"发动火璃":"发动冻天"});
            if(element(c)==ELEMENT_EARTH) opts.push_back({sid(4),{c},{},{mode,1},30,
                mode==1?"展示地系妖力，强化火璃":"展示地系妖力，强化冻天"});
        }
        int i=ask(sid(4),opts);
        if(i<0)return GE_SUCCESS;
        auto m=opts[i];notice(sid(4));bool fire=m.args[0]==1, show=m.args[1]!=0;
        after([=]{notice(sid(fire?1:2));spell(fire,show?2:1,true);});
        engine->setStateMoveOneCardNotToHand(id,DECK_COVER,-1,DECK_DISCARD,m.cards[0],id,sid(4),show);
        step=STEP_DONE;return GE_URGENT;
    }
};

class Glutton final : public Variant {
    bool convertsMissile(int c) const override {return element(c)==ELEMENT_FIRE || element(c)==ELEMENT_WATER;}
public:
    using Variant::Variant;
    Options activeSkills() override {
        Options opts;missileOptions(opts,sid(3));
        Ids enemy=players(1-color);
        for(size_t a=0;a<enemy.size();++a) for(size_t b=a+1;b<enemy.size();++b){
            Ids targets{enemy[a],enemy[b]};
            for(int c:handCards) if(magicCard(c)) opts.push_back({sid(1),{c},targets,{},40,"甜点冲击"});
            if(gem>0) opts.push_back({sid(5),{},targets,{},44,"美食风暴"});
        }
        return opts;
    }
    int resolveSkill(int& step,const AnnivOption& m) override {
        if(m.skill==sid(3)){launch(m.cards[0],m.targets[0],m.skill);}
        else {
            Ids order=inTurnOrder(m.targets);notice(m.skill,order.front());
            if(m.skill==sid(5)){
                pay(1,true);for(auto it=order.rbegin();it!=order.rend();++it)damage(*it,2,m.skill);
            } else {
                for(auto it=order.rbegin();it!=order.rend();++it) {
                    int t=*it;after([=]{payOrHit(t,sid(1),[=]{after([=]{drop(id,1,sid(1));});damage(t,2,sid(1));});});
                }
                after([=]{teamGain(1,0);});discard(m.cards,m.skill);
            }
        }
        step=STEP_DONE;return GE_URGENT;
    }
    void teammateDiscarded(int source,int card) {
        if(source==id || at(source).getColor()!=color || handCards.empty() || !realMissile(card) || !engine->discardContains(card))return;
        const int skill=sid(4);
        if(askAs(source,skill,{{skill,{},{},{},15,"展示弃置的魔弹"}},true)<0)return;
        CardMsg shown;Coder::showCardNotice(source,1,card,shown);engine->sendMessage(-1,MSG_CARD,shown);
        int cost=chooseCard(id,skill,[](int){return true;});
        if(cost<0)return;
        notice(skill,source);
        if(engine->setStateMoveOneCardToHand(-1,DECK_DISCARD,id,DECK_HAND,card,{HARM_NONE,1,id,skill},true)!=GE_SUCCESS)return;
        dropCard(id,cost,skill);
    }
    int p_timeline_6(int& step,CONTEXT_TIMELINE_6* ctx) override {
        if(at(ctx->dstID).getColor()!=color || ctx->harm.point<=0 || ctx->harm.moraleProtectedSeat>=0) return GE_SUCCESS;
        int c=chooseCard(id,sid(2),realMissile);
        if(c<0)return GE_SUCCESS;
        notice(sid(2),ctx->dstID);
        ctx->dstID=id;ctx->harm.moraleProtectedSeat=id;
        dropCard(id,c,sid(2));
        step=STEP_DONE;return GE_URGENT;
    }
    int p_before_lose_morale(int&,CONTEXT_LOSE_MORALE* ctx) override {
        if(ctx->dstID==id && ctx->harm.moraleProtectedSeat==id)ctx->howMany=0;
        return GE_SUCCESS;
    }
};

class Sloth final : public Variant {
    bool skipping=false;
    bool acted=false;
    int rightAlly(){
        auto* ally=getPost();
        while(ally!=this && ally->getColor()!=color)ally=ally->getPost();
        return ally->getID();
    }
    void afterSkipping(){
        if(!gem)return;
        int skill=sid(5);notice(skill,id);pay(1,true);
        after([=]{
            bool overflow=false;
            for(int t:players(color)) if(t!=id){
                if(at(t).getCrossNum()>=at(t).getCrossMax())overflow=true;
                heal(t,1);
            }
            if(overflow)teamArea->setMorale(color,teamArea->getMorale(color)+1);
        });
        drop(id,1,skill);
    }
public:
    using Variant::Variant;
    int v_extract(Action*,TeamArea*) override {return GE_INVALID_ACTION;}
    int p_before_turn_begin(int&,int current) override {if(current==id){skipping=false;acted=false;}return GE_SUCCESS;}
    int p_turn_begin(int&,int current) override {
        if(current!=id || getHandCardNum()<=3)return GE_SUCCESS;
        Options opts;
        for(int t:players(color)) if(t!=id) opts.push_back({sid(2),{},{t},{},
            gem>0 && at(t).getCrossNum()<at(t).getCrossMax()?22:-8,"获得治疗并跳过行动"});
        int i=ask(sid(2),opts);
        if(i>=0){skipping=true;notice(sid(2),opts[i].targets[0]);heal(opts[i].targets[0],1);}
        return GE_SUCCESS;
    }
    int p_before_action(int& step,int current) override {
        if(current!=id)return GE_SUCCESS;
        if(!skipping){acted=true;return GE_SUCCESS;}
        engine->popGameState();engine->pushGameState(new StateTurnEnd);
        step=STEP_DONE;return GE_URGENT;
    }
    int p_turn_end(int& step,int current) override {
        if(current!=id || acted || !gem)return GE_SUCCESS;
        acted=true;afterSkipping();step=STEP_DONE;return GE_URGENT;
    }
    Options activeSkills() override {
        Options opts;
        if(!handCards.empty()) opts.push_back({sid(1),{},{},{},35,"别烦我……"});
        int t=firstMissileTarget(false);
        for(const auto& pair:slothMissilePairs(*this)) opts.push_back({sid(3),pair,{t},{},26,"作为魔弹"});
        return opts;
    }
    int resolveSkill(int& step,const AnnivOption& m) override {
        int skill=m.skill;
        if(skill==sid(3)){
            int t=m.targets[0];notice(skill,t);
            engine->pushGameState(new StateMissiled(t,id,false));discard(m.cards,skill);
        } else {
            int ally=rightAlly();
            Ids hand(handCards.begin(),handCards.end());
            int lost=hand[std::rand()%hand.size()];
            notice(skill);
            after([=]{
                Options opts;
                for(int t:players(1-color))opts.push_back({skill,{},{t},{},20+2*at(t).getHandCardNum(),"指定摸牌对手"});
                int i=askAs(ally,skill,opts,false);
                if(i<0)return;
                int target=opts[i].targets[0];
                after([=]{teamGain(0,1);payOrHit(target,skill,[=]{after([=]{heal(ally,1);}); draw(target,1,skill);});});
                draw(target,1,skill);
            });
            engine->setStateMoveOneCardNotToHand(id,DECK_HAND,-1,DECK_DISCARD,lost,ally,skill,false);
        }
        step=STEP_DONE;return GE_URGENT;
    }
    void onExtract(int seat,int,int) override{
        if(at(seat).getColor()!=color || seat==id)return;
        notice(sid(4),seat);engine->gainPersonalStones(id,id,1,0);
        if(teamArea->getEnergy(color)){
            Options opts;
            if(teamArea->getCrystal(color))opts.push_back({sid(4),{},{},{0},30,"移除团队水晶"});
            if(teamArea->getGem(color))opts.push_back({sid(4),{},{},{1},15,"移除团队宝石"});
            int i=ask(sid(4),opts,false);
            if(i>=0 && opts[i].args[0])teamArea->setGem(color,teamArea->getGem(color)-1);
            else if(i>=0)teamArea->setCrystal(color,teamArea->getCrystal(color)-1);
        }
    }
};
class SwordChild final : public Variant {
    bool hit=false,shadow=false,sever=false,chain=false,windOnly=false;
    bool extra=false,empowered=false;
    int resume=-1,cupStart=0,attacks=0,lockedTarget=-1;
    bool witch() {
        for(int t:players()) if(at(t).getRoleID()==215)return true;
        return false;
    }
    bool canAttack(int t,bool wind=false) {
        for(int c:handCards) if((!wind || element(c)==ELEMENT_WIND) && PlayerEntity::v_attack(c,t)==GE_SUCCESS)return true;
        return false;
    }
    void swordCard(CONTEXT_TIMELINE_1* c,bool borrowed) {
        const int card=c->attack.cardID,t=c->attack.dstID;
        const bool swift=labelled(card,JI_FENG_JI) && c->attack.isActive;
        const bool gale=labelled(card,LIE_FENG_JI) &&
            (at(t).checkBasicEffectByName(NAME_SHIELD)==GE_SUCCESS || at(t).checkBasicEffectByName(TIAN_SHI_ZHI_QIANG)==GE_SUCCESS);
        if(!swift && !gale)return;
        if(borrowed){
            if(!c->attack.isActive || getCardByID(card)->getProperty()!=PROPERTY_MARTIAL)return;
            Options opts;
            if(teamArea->getCrystal(color))opts.push_back({22802,{},{},{0},26,"移除团队水晶"});
            if(teamArea->getGem(color))opts.push_back({22802,{},{},{1},13,"移除团队宝石"});
            int i=ask(22802,opts);if(i<0)return;
            if(opts[i].args[0])teamArea->setGem(color,teamArea->getGem(color)-1);
            else teamArea->setCrystal(color,teamArea->getCrystal(color)-1);
            notice(22802,t);
        }
        if(gale && (borrowed || offer(LIE_FENG_JI))){
            notice(LIE_FENG_JI,t);c->checkShield=false;
            if(c->hitRate==RATE_NORMAL)c->hitRate=RATE_NOREATTACK;
        }
        if(swift){notice(JI_FENG_JI,t);addAction(ACTION_ATTACK,JI_FENG_JI);}
    }
public:
    using Variant::Variant;
    int next(int normal) {
        if(extra){resume=normal;extra=false;empowered=true;return id;}
        if(empowered && engine->getCurrentPlayerID()==id){empowered=false;int original=resume;resume=-1;return original;}
        return normal;
    }
    int followUp(int cause){
        for(int t:players(1-color))if((lockedTarget<0 || lockedTarget==t) && canAttack(t,cause==LIAN_XU_JI))
            return cause==JIAN_YING?1:cause==LIAN_XU_JI?4:3;
        return -1;
    }
    int p_before_turn_begin(int&,int current) override {
        hit=false;cupStart=teamArea->getCup(RED)+teamArea->getCup(BLUE);
        if(current==id){shadow=sever=chain=windOnly=false;attacks=0;lockedTarget=-1;}
        return GE_SUCCESS;
    }
    int p_timeline_1(int&,CONTEXT_TIMELINE_1* c) override {
        if(c->attack.srcID!=id)return GE_SUCCESS;
        bool active=c->attack.isActive;
        if(active)lockedTarget=-1;
        swordCard(c,roleID==228);
        if(empowered)++c->harm.point;
        if(active && roleID==1 && attacks==2){notice(SHENG_JIAN,c->attack.dstID);c->hitRate=RATE_NOMISS;}
        if(active && roleID==228 && witch() && attacks>0){
            notice(21503,c->attack.dstID);c->checkShield=false;
            if(attacks>=4)c->hitRate=RATE_NOMISS;
            else if(attacks>=2 && c->hitRate==RATE_NORMAL)c->hitRate=RATE_NOREATTACK;
        }
        return GE_SUCCESS;
    }
    int p_timeline_2_hit(int&,CONTEXT_TIMELINE_2_HIT* c) override {
        if(c->attack.srcID==id && c->attack.isActive)hit=true;
        return GE_SUCCESS;
    }
    int p_after_attack(int& step,int current) override {
        if(current!=id)return GE_SUCCESS;
        ++attacks;
        if(roleID==1){
            for(int t:players(1-color)){
                if(!chain && !containsAction(LIAN_XU_JI) && canAttack(t,true))addAction(ACTION_ATTACK,LIAN_XU_JI);
                if(!shadow && !containsAction(JIAN_YING) && getEnergy()>0 && canAttack(t))addAction(ACTION_ATTACK,JIAN_YING);
            }
            return GE_SUCCESS;
        }
        auto shadowEffect=[=]{
            if(shadow || !getEnergy())return;
            Options choices;
            for(int t:players(1-color))choices.push_back({22804,{},{t},{},canAttack(t)?34:-10,"令对手弃牌并追击"});
            int i=ask(22804,choices);
            if(i<0)return;
            int t=choices[i].targets[0];notice(22804,t);pay(1);lockedTarget=t;shadow=true;
            addAction(ACTION_ATTACK,22804);drop(t,1,22804);
        };
        if(witch() && !sever && gem && handCards.size()>=2){
            Options costs;
            for(auto a=handCards.begin();a!=handCards.end();++a)for(auto b=std::next(a);b!=handCards.end();++b)
                costs.push_back({21504,{*a,*b},{},{},handCards.size()>=4?24:-9,"弃两张牌并追加攻击"});
            int i=ask(21504,costs);
            if(i>=0){
                sever=true;notice(21504);pay(1,true);addAction(ACTION_ATTACK,21504);
                after(shadowEffect);after([=]{draw(id,1,21504);});discard(costs[i].cards,21504);
                step=STEP_DONE;return GE_URGENT;
            }
        }
        if(shadow || !getEnergy())return GE_SUCCESS;
        shadowEffect();
        if(shadow){step=STEP_DONE;return GE_URGENT;}
        return GE_SUCCESS;
    }
    int p_additional_action(int chosen) override {
        windOnly=chosen==LIAN_XU_JI;
        if(windOnly)chain=true;
        if(chosen==JIAN_YING){if(shadow || !getEnergy())return GE_INVALID_ACTION;shadow=true;pay(1);}
        return PlayerEntity::p_additional_action(chosen);
    }
    int v_additional_action(int chosen) override {
        if((chosen==JIAN_YING && (shadow || !getEnergy())) || (chosen==LIAN_XU_JI && chain))return GE_INVALID_ACTION;
        return PlayerEntity::v_additional_action(chosen);
    }
    int v_attack(int card,int target,bool real=true) override {
        if((lockedTarget>=0 && target!=lockedTarget) || (windOnly && element(card)!=ELEMENT_WIND))return GE_INVALID_ACTION;
        return PlayerEntity::v_attack(card,target,real);
    }
    int p_after_turn_end(int& step,int) override {
        int cups=teamArea->getCup(RED)+teamArea->getCup(BLUE);
        if(roleID!=228 || witch() || (!hit && cups<=cupStart) || !offer(22803,40))return GE_SUCCESS;
        notice(22803);
        auto cards=engine->revealTopToDiscard(id,cups+1,22803);
        Options opts;bool transform=false;
        static const char* names[]={"","中毒","虚弱","圣盾","魔弹","圣光","风神斩","水涟斩","火焰斩","地裂斩","雷光斩","暗灭"};
        for(int card:cards){
            int name=getCardByID(card)->getName();
            opts.push_back({22803,{},{},{card},25,std::string("获得")+(name>=1 && name<=11 ? names[name]:"牌")+" #"+std::to_string(card)});
            if(magicCard(card))transform=true;
        }
        int i=ask(22803,opts);
        if(i>=0)engine->setStateMoveOneCardToHand(-1,DECK_DISCARD,id,DECK_HAND,opts[i].args[0],{HARM_NONE,1,id,22803},true);
        if(transform){
            engine->gainPersonalStones(id,id,0,2);roleID=1;extra=true;
            engine->getPlayerInfo(id)->set_role_id(1);
            GameInfo n;auto* p=n.add_player_infos();p->set_id(id);p->set_role_id(1);
            engine->sendMessage(-1,MSG_GAME,n);
        }
        if(i>=0){step=STEP_DONE;return GE_URGENT;}
        return GE_SUCCESS;
    }
};
} // namespace

PlayerEntity* createAnnivVariants(GameGrail* game,int seat,int role,int color) {
    switch(role) {
    case 228:return new SwordChild(game,seat,role,color);
    case 229:return new Glutton(game,seat,role,color);
    case 230:return new Greedy(game,seat,role,color);
    case 231:return new Sloth(game,seat,role,color);
    case 232:return new Envious(game,seat,role,color);
    case 233:return new CurseMage(game,seat,role,color);
    case 234:return new ExArcher(game,seat,role,color);
    default:return nullptr;
    }
}

std::vector<std::vector<int>> slothMissilePairs(PlayerEntity& p) {
    std::vector<std::vector<int>> out;
    if(p.getRoleID()!=231)return out;
    auto hand=p.getHandCards();
    for(auto a=hand.begin();a!=hand.end();++a)
        for(auto b=std::next(a);b!=hand.end();++b) if(element(*a)==element(*b))out.push_back({*a,*b});
    return out;
}

bool playSlothMissilePair(GameGrail& game,PlayerEntity& p,const network::Respond& response,int target) {
    auto* sloth=dynamic_cast<Sloth*>(&p);
    if(!sloth || response.card_ids_size()!=2)return false;
    Ids pair{static_cast<int>(response.card_ids(0)),static_cast<int>(response.card_ids(1))};
    if(pair[0]==pair[1] || p.checkHandCards(2,pair)!=GE_SUCCESS || element(pair[0])!=element(pair[1])) return false;
    sloth->notice(23103,target);sloth->discard(pair,23103);return true;
}
int anniversaryNextSeat(GameGrail& game,int normal) {
    normal=anniversaryTrickNextSeat(game,normal);
    for(int i=0;i<game.getGameMaxPlayers();++i)
        if(auto* sword=dynamic_cast<SwordChild*>(game.getPlayerEntity(i)))normal=sword->next(normal);
    return normal;
}
bool variantExtraPriority(PlayerEntity& player,int cause,int& priority){
    if(auto* sword=dynamic_cast<SwordChild*>(&player)){
        if(cause==JI_FENG_JI || cause==LIAN_XU_JI || cause==JIAN_YING || cause==22804 || cause==21504){
            priority=sword->followUp(cause);return true;
        }
    }
    if(auto* envy=dynamic_cast<Envious*>(&player))if(cause==23202 || cause==23204){
        priority=envy->followUp(cause);return true;
    }
    return false;
}
void anniversaryPublicDiscard(GameGrail& game,int source,const std::vector<int>& cards,int cause) {
    if(source<0 || cause==22904)return;
    for(int i=0;i<game.getGameMaxPlayers();++i) {
        auto* g=dynamic_cast<Glutton*>(game.getPlayerEntity(i));
        if(!g || i==source || g->getColor()!=game.getPlayerEntity(source)->getColor())continue;
        for(auto it=cards.rbegin();it!=cards.rend();++it)if(realMissile(*it)){
            int c=*it;
            game.pushGameState(new AfterVariantEffect([=]{g->teammateDiscarded(source,c);}));
        }
    }
}
