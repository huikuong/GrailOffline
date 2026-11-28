#include "AnnivFirst.h"
#include "AnniversaryHero.h"
#include <algorithm>
#include <functional>

namespace {
using Ids = std::vector<int>;
using Options = std::vector<AnnivOption>;

class AfterResolution final : public GrailState {
    std::function<void()> next;
public:
    explicit AfterResolution(std::function<void()> next) : GrailState(STATE_SPECIAL_SKILL),next(std::move(next)) {}
    int handle(GameGrail* g) override {
        auto continuation=std::move(next);
        g->popGameState();
        continuation();
        return GE_SUCCESS;
    }
};

void chooseSets(const Ids& source, int count, const std::function<void(const Ids&)>& visit) {
    Ids selected;
    std::function<void(int)> pick = [&](int from) {
        if (int(selected.size()) == count) {
            visit(selected);
            return;
        }
        for (int i=from; i+count-int(selected.size())<=int(source.size()); ++i) {
            selected.push_back(source[i]);
            pick(i+1);
            selected.pop_back();
        }
    };
    pick(0);
}

class FirstRules : public AnniversaryHero {
public:
    using AnniversaryHero::AnniversaryHero;
protected:
    PlayerEntity* at(int seat) { return engine->getPlayerEntity(seat); }
    int foeScore(int seat) {
        auto target = at(seat);
        return (target->getColor()==color ? -1 : 1) *
            (20+std::max(0,12+target->getHandCardNum()-target->getHandCardMax()-2*target->getCrossNum()));
    }
    Ids hand() const { return {handCards.begin(),handCards.end()}; }
    Ids cover() const { return {coverCards.begin(),coverCards.end()}; }
    bool confirm(int skill, int score=30, int target=-1) {
        return ask(skill,{{skill,{},target<0?Ids{}:Ids{target},{},score,"发动"}})>=0;
    }
    int selectTarget(int skill, const Ids& targets, bool optional, bool friendly=false) {
        Options options;
        for (int seat : targets)
            options.push_back({skill,{},{seat},{},friendly ? -foeScore(seat) : foeScore(seat),""});
        int idx = ask(skill,options,optional);
        return idx<0?-1:targets[idx];
    }
    void updateEnergy(PlayerEntity* target) {
        GameInfo msg;
        Coder::energyNotice(target->getID(),target->getGem(),target->getCrystal(),msg);
        engine->sendMessage(-1,MSG_GAME,msg);
    }
    void teamGem(int count) {
        auto area=engine->getTeamArea();
        if(count>0)engine->gainTeamStones(id,count,0);
        else area->setGem(color,area->getGem(color)+count);
        GameInfo msg;
        if (color==RED) msg.set_red_gem(area->getGem(color)); else msg.set_blue_gem(area->getGem(color));
        engine->sendMessage(-1,MSG_GAME,msg);
    }
    void changeHeal(PlayerEntity* target,int count) {
        if(count>0) target->addCrossNum(count);
        else target->subCrossNum(-count);
        GameInfo msg;
        Coder::crossNotice(target->getID(),target->getCrossNum(),msg);
        engine->sendMessage(-1,MSG_GAME,msg);
    }
    void requestDiscard(int target,int n,int cause,int zone=DECK_DISCARD,int owner=-1,bool show=false){
        HARM h{}; h.point=n; h.cause=cause; h.srcID=id; h.type=HARM_NONE;
        engine->pushGameState(new StateRequestHand(target,h,owner,zone,show));
    }
    void moveCoverToHand(int card,int target,int cause) {
        HARM h{}; h.point=1; h.cause=cause; h.srcID=id; h.type=HARM_NONE;
        engine->setStateMoveOneCardToHand(id,DECK_COVER,target,DECK_HAND,card,h,false);
    }
    void removeCover(const Ids& cards,int cause,bool shown) {
        if(!cards.empty())
            engine->setStateMoveCardsNotToHand(id,DECK_COVER,-1,DECK_DISCARD,int(cards.size()),cards,id,cause,shown);
    }
    void later(std::function<void()> continuation) { engine->pushGameState(new AfterResolution(std::move(continuation))); }
    void tokenChange(int which,int value) {
        token[which]=std::max(0,value);
        GameInfo msg;
        Coder::tokenNotice(id,which,token[which],msg);
        engine->sendMessage(-1,MSG_GAME,msg);
    }
    void turnCard(bool horizontal) {
        setTap(horizontal);
        GameInfo msg;
        Coder::tapNotice(id,horizontal,msg);
        engine->sendMessage(-1,MSG_GAME,msg);
        auto event=new CONTEXT_TAP{}; event->id=id; event->tap=horizontal;
        engine->pushGameState(new StateTap(event));
    }
    Ids clockwise(Ids selected) {
        Ids result; auto p=this->getPost();
        for(int i=0;i<engine->getGameMaxPlayers();++i,p=p->getPost())
            if(std::find(selected.begin(),selected.end(),p->getID())!=selected.end()) result.push_back(p->getID());
        return result;
    }
    void fromPile(int count,int skill,bool faceUp=false) {
        if(count>0) engine->setStateMoveCardsNotToHand(-1,DECK_PILE,id,DECK_COVER,count,{},id,skill,faceUp);
    }
    void coverHand(const Ids& cards,int skill,bool shown=false) {
        if(!cards.empty()) engine->setStateMoveCardsNotToHand(id,DECK_HAND,id,DECK_COVER,cards.size(),cards,id,skill,shown);
    }
};

class BattleMage : public FirstRules {
    bool swapped=false, enchanted=false, moraleLost=false;
    int actions=0;
    bool runic(int c) {
        auto card=getCardByID(c);
        return card->getProperty()==PROPERTY_CAST || card->getType()==TYPE_MAGIC;
    }
    int enchantedStrike(int target) {
        if(!enchanted && confirm(sid(2),40,target)) {
            enchanted=true;
            notice(sid(2),target);
            addAction(ACTION_MAGIC,sid(2));
        }
        return GE_SUCCESS;
    }
    int finishAction(int& step,int actor) {
        if(actor!=id) return GE_SUCCESS;
        if(step==STEP_INIT) {
            ++actions;
            step=1;
            if(actions==3) {
                Options costs;
                if(teamArea->getGem(color)>0)
                    costs.push_back({sid(3),{},{},{-1,0},30,"消耗战绩区宝石"});
                for(int ally:players(color)) if(ally!=id) {
                    if(at(ally)->getCrystal()) costs.push_back({sid(3),{},{ally},{ally,1},32,"消耗队友水晶"});
                    if(at(ally)->getGem()) costs.push_back({sid(3),{},{ally},{ally,0},24,"消耗队友宝石"});
                }
                const int index=costs.empty()?-1:ask(sid(3),costs);
                if(index>=0) {
                    auto cost=costs[index].args;
                    Options victims;
                    chooseSets(players(1-color),2,[&](const Ids& pair) {
                        victims.push_back({sid(3),{},pair,{},foeScore(pair[0])+foeScore(pair[1]),""});
                    });
                    int which=ask(sid(3),victims,false);
                    if(which>=0) {
                        if(cost[0]<0) teamGem(-1);
                        else {
                            auto ally=at(cost[0]);
                            if(cost[1]) ally->setCrystal(ally->getCrystal()-1); else ally->setGem(ally->getGem()-1);
                            updateEnergy(ally);
                        }
                        const auto targets=clockwise(victims[which].targets);
                        notice(sid(3),targets.front());
                        for(auto it=targets.rbegin();it!=targets.rend();++it) damage(*it,1,sid(3));
                        return GE_URGENT;
                    }
                }
            }
        }
        if(step==1 && actions>1 && getEnergy()) {
            int target=selectTarget(sid(4),players(1-color),true);
            if(target>=0) {
                notice(sid(4),target);
                pay(1);
                moraleLost=false;
                step=2;
                damage(target,1,sid(4));
                return GE_URGENT;
            }
        } else if(step==2 && !moraleLost) teamGem(1);
        step=STEP_DONE;
        return GE_SUCCESS;
    }
public:
    using FirstRules::FirstRules;
    int p_before_turn_begin(int&,int actor) override {
        if(actor==id) { swapped=false; enchanted=false; actions=0; }
        return GE_SUCCESS;
    }
    Options activeSkills() override {
        Options options;
        if(!swapped) chooseSets(hand(),2,[&](const Ids& cards) {
            if(getCardByID(cards[0])->getElement()==getCardByID(cards[1])->getElement())
                options.push_back({sid(1),cards,{},{},(runic(cards[0])||runic(cards[1]))?55:15,""});
        });
        return options;
    }
    int resolveSkill(int& step,const AnnivOption& move) override {
        if(move.skill!=sid(1)) return GE_INVALID_ACTION;
        swapped=true;
        notice(move.skill);
        if(runic(move.cards[0])||runic(move.cards[1])) addAction(ACTION_ATTACK,move.skill);
        draw(id,1,move.skill);
        discard(move.cards,move.skill);
        step=STEP_DONE;
        return GE_URGENT;
    }
    int p_timeline_2_hit(int&,CONTEXT_TIMELINE_2_HIT* con) override {
        return con->attack.srcID==id && con->attack.isActive ? enchantedStrike(con->attack.dstID) : GE_SUCCESS;
    }
    int p_timeline_2_miss(int&,CONTEXT_TIMELINE_2_MISS* con) override {
        return con->srcID==id && con->isActive && getCardByID(con->cardID)->getProperty()==PROPERTY_CAST ?
            enchantedStrike(con->dstID) : GE_SUCCESS;
    }
    int p_true_lose_morale(int&,CONTEXT_LOSE_MORALE* con) override {
        if(con->harm.cause==sid(4) && con->harm.srcID==id && con->howMany>0) moraleLost=true;
        return GE_SUCCESS;
    }
    int p_after_magic(int& step,int actor) override { return finishAction(step,actor); }
    int p_after_attack(int& step,int actor) override { return finishAction(step,actor); }
    int p_after_special(int& step,int actor) override { return finishAction(step,actor); }
};

class WitchHunter : public FirstRules {
    bool ambushed=false;
    int converted(int card) {
        auto c=getCardByID(card);
        return c->getType()==TYPE_MAGIC && c->getName()!=NAME_HOLYLIGHT ?
            virtualAttack(c->getElement(),c->getProperty()) : -1;
    }
    int capture(int& step,int target,int skill) {
        notice(skill,target);
        requestDiscard(target,1,skill,DECK_COVER,id);
        step=STEP_DONE;
        return GE_URGENT;
    }
public:
    WitchHunter(GameGrail* g,int seat,int role,int color):FirstRules(g,seat,role,color) { coverCardsMax=4; }
    int p_before_turn_begin(int&,int) override { ambushed=false; return GE_SUCCESS; }
    Options activeSkills() override {
        Options options;
        for(int card:handCards) if(converted(card)>=0) for(int target:players(1-color))
            if(v_attack(converted(card),target,false)==GE_SUCCESS)
                options.push_back({sid(1),{card},{target},{},41+at(target)->getHandCardNum(),"转换攻击",ACTION_ATTACK_SKILL});
        return options;
    }
    int resolveSkill(int& step,const AnnivOption& move) override {
        if(move.skill!=sid(1)) return GE_INVALID_ACTION;
        int target=move.targets[0], attack=converted(move.cards[0]);
        notice(move.skill,target);
        engine->setStateTimeline1(attack,target,id,true);
        engine->setStateUseCard(attack,target,id,false,false);
        discard(move.cards,move.skill);
        step=STEP_DONE;
        return GE_URGENT;
    }
    int v_reattack(int card,int from,int dst,int attacker,int rate,bool real) override {
        int attack=converted(card);
        if(real && attack>=0 && checkOneHandCard(card)==GE_SUCCESS)
            return PlayerEntity::v_reattack(attack,from,dst,attacker,rate,false);
        return PlayerEntity::v_reattack(card,from,dst,attacker,rate,real);
    }
    int p_reattack(int&,int& card,int actor,int dst,bool& real) override {
        if(actor==id && real && converted(card)>=0) { notice(sid(1),dst); card=converted(card); real=false; }
        return GE_SUCCESS;
    }
    int p_timeline_1(int& step,CONTEXT_TIMELINE_1* c) override {
        int dst=c->attack.dstID;
        if(c->attack.srcID==id && c->attack.isActive && getCoverCardNum()<4 &&
           at(dst)->getHandCardNum()>0 && at(dst)->getHandCardNum()<4 && confirm(sid(2),40,dst))
            return capture(step,dst,sid(2));
        return GE_SUCCESS;
    }
    int p_timeline_2_hit(int& step,CONTEXT_TIMELINE_2_HIT* c) override {
        if(c->attack.srcID!=id || !c->attack.isActive || getCoverCardNum()>=4) return GE_SUCCESS;
        Ids eligible;
        for(int seat:players()) if(at(seat)->getHandCardNum()) eligible.push_back(seat);
        int target=eligible.empty()?-1:selectTarget(sid(3),eligible,true);
        return target<0 ? GE_SUCCESS : capture(step,target,sid(3));
    }
    int p_timeline_6(int& step,CONTEXT_TIMELINE_6* c) override {
        if(c->harm.srcID!=id || c->harm.point<1) return GE_SUCCESS;
        Options options;
        for(int card:coverCards) {
            options.push_back({sid(4),{card},{c->dstID},{},at(c->dstID)->getColor()==color ? 45 :
                              (crossNum<crossMax && c->harm.point==1 ? 13 : -10),""});
        }
        int n=options.empty()?-1:ask(sid(4),options);
        if(n<0) return GE_SUCCESS;
        notice(sid(4),c->dstID);
        --c->harm.point;
        later([this]{ changeHeal(this,1); });
        moveCoverToHand(options[n].cards[0],c->dstID,sid(4));
        step=STEP_DONE;
        return GE_URGENT;
    }
    int p_after_attack(int& step,int actor) override {
        if(actor!=id || ambushed || !getEnergy() || getCoverCardNum()<2) return GE_SUCCESS;
        Options options;
        chooseSets(cover(),2,[&](const Ids& pair){
            options.push_back({sid(5),pair,{},{},getCardByID(pair[0])->getElement()==getCardByID(pair[1])->getElement()?55:35,""});
        });
        int idx=ask(sid(5),options);
        if(idx<0) return GE_SUCCESS;
        auto pair=options[idx].cards;
        auto a=getCardByID(pair[0]), b=getCardByID(pair[1]);
        int spells=(a->getType()==TYPE_MAGIC)+(b->getType()==TYPE_MAGIC);
        Ids victims;
        if(spells) {
            Options picks;
            chooseSets(players(1-color),spells,[&](const Ids& pair){
                int bonus=0;for(int p:pair) bonus+=foeScore(p);
                picks.push_back({sid(5),{},pair,{},bonus,""});
            });
            victims=clockwise(picks.at(ask(sid(5),picks,false)).targets);
        }
        int extra=a->getElement()==b->getElement()?selectTarget(sid(5),players(),false):-1;
        ambushed=true;
        notice(sid(5),extra>=0?extra:(victims.empty()?id:victims[0]));
        pay(1);
        if(extra>=0) damage(extra,1,sid(5));
        if(spells==0) addAction(ACTION_ATTACK,sid(5));
        for(auto it=victims.rbegin();it!=victims.rend();++it) damage(*it,1,sid(5));
        removeCover(pair,sid(5),true);
        step=STEP_DONE;
        return GE_URGENT;
    }
};

class Ranger : public FirstRules {
    bool initialized=false, twinUsed=false, hit=false;
    int fired=0, attackElement=0, twinElement=0, restricted=0;
public:
    Ranger(GameGrail* g,int seat,int role,int color):FirstRules(g,seat,role,color) { coverCardsMax=6; }
    int p_before_turn_begin(int& step,int actor) override {
        if(actor==id){ twinUsed=false; restricted=0; }
        if(initialized) return GE_SUCCESS;
        initialized=true;
        notice(sid(1)); fromPile(6,sid(1)); step=STEP_DONE; return GE_URGENT;
    }
    int p_timeline_1(int& step,CONTEXT_TIMELINE_1* c) override {
        if(c->attack.srcID!=id || !c->attack.isActive) return GE_SUCCESS;
        hit=false; fired=0;
        int& card=c->attack.cardID;
        if(getEnergy() && getCardByID(card)->getElement()!=ELEMENT_WIND &&
           confirm(sid(5),getCardByID(card)->getElement()==ELEMENT_DARKNESS?-15:3,c->attack.dstID)) {
            pay(1);notice(sid(5),c->attack.dstID);
            card=virtualAttack(ELEMENT_WIND,getCardByID(card)->getProperty());
        }
        attackElement=getCardByID(card)->getElement();
        Options opts;
        for(int bullet:coverCards) {
            int element=getCardByID(bullet)->getElement();
            for(int e=ELEMENT_WIND;e<=ELEMENT_THUNDER;++e) if(element==e || element>=ELEMENT_LIGHT)
                opts.push_back({sid(2),{bullet},{},{e},e==ELEMENT_FIRE?48:e==ELEMENT_WIND?42:e==ELEMENT_WATER?25:35,
                     std::string("使用")+std::vector<std::string>{"","风","水","火","地","雷"}[e]+"系子弹"});
        }
        int chosen=ask(sid(2),opts);
        if(chosen<0) return GE_SUCCESS;
        fired=opts[chosen].args[0];
        notice(sid(2),c->attack.dstID);
        if(fired==ELEMENT_FIRE) c->harm.point++;
        if(fired==ELEMENT_THUNDER && c->hitRate==RATE_NORMAL) c->hitRate=RATE_NOREATTACK;
        removeCover(opts[chosen].cards,sid(2),true);
        step=STEP_DONE; return GE_URGENT;
    }
    int p_timeline_2_hit(int& step,CONTEXT_TIMELINE_2_HIT* c) override {
        if(c->attack.srcID!=id || !c->attack.isActive) return GE_SUCCESS;
        hit=true;
        if(fired!=ELEMENT_WATER && fired!=ELEMENT_EARTH) return GE_SUCCESS;
        bool water=fired==ELEMENT_WATER;
        int target=selectTarget(sid(2),players(),false,water);
        notice(sid(2),target);
        if(water) changeHeal(at(target),1); else damage(target,1,sid(2));
        step=STEP_DONE; return GE_URGENT;
    }
    int p_after_attack(int&,int actor) override {
        if(actor!=id) return GE_SUCCESS;
        restricted=0;
        if(fired==ELEMENT_WIND) { notice(sid(2));addAction(ACTION_ATTACK,sid(2)); }
        if(hit && !twinUsed && confirm(sid(3))) {
            twinUsed=true; twinElement=attackElement; notice(sid(3));addAction(ACTION_ATTACK,sid(3));
        }
        fired=0; hit=false;
        return GE_SUCCESS;
    }
    void onExtract(int actor,int gems,int crystals) override {
        if(actor!=id || !coverCards.empty() || (!gems&&!crystals)) return;
        Options opts;
        for(int c:handCards) for(int gemCost=0;gemCost<=1;++gemCost)
            if(gemCost ? (gems && gem) : (crystals && crystal))
                opts.push_back({sid(4),{c},{},{gemCost},gemCost?18:30,gemCost?"消耗刚提炼的宝石":"消耗刚提炼的水晶"});
        int index=ask(sid(4),opts);
        if(index<0) return;
        notice(sid(4));
        if(opts[index].args[0])setGem(gem-1);else setCrystal(crystal-1);
        updateEnergy(this); coverHand(opts[index].cards,sid(4));
    }
    int p_additional_action(int chosen) override {
        restricted=chosen==sid(3)?twinElement:0;
        return PlayerEntity::p_additional_action(chosen);
    }
    int v_allow_action(Action* a,int allow,bool mayPass) override {
        if(restricted && a->action_type()==ACTION_ATTACK && a->card_ids_size() &&
           getCardByID(a->card_ids(0))->getElement()!=restricted) return GE_INVALID_CARDID;
        return PlayerEntity::v_allow_action(a,allow,mayPass);
    }
};

class Templar : public FirstRules {
    bool noMight=false, expires=false;
    Ids blocked;
    void addSeal(int amount,int limit) {
        if(token[0]>=limit) return;
        tokenChange(0,std::min(limit,token[0]+amount));
        if(!tap) {
            notice(sid(5)); changeHeal(this,-crossNum);
            setTap(true);
            GameInfo info; Coder::tapNotice(id,true,info);engine->sendMessage(-1,MSG_GAME,info);
            expires=false;
        }
    }
    void resetFlame() {
        if(!tap) return;
        notice(sid(5));turnCard(false);
        if(!getEnergy()) return;
        int target=selectTarget(sid(7),players(),true,true);
        if(target>=0){ pay(1);notice(sid(7),target);changeHeal(at(target),2); }
    }
public:
    Templar(GameGrail* g,int seat,int role,int color):FirstRules(g,seat,role,color){crossMax=1;tokenMax[0]=2;}
    void onHeal(int target,int requested,int gained) override {
        if(target==id && requested>gained && token[0]<2) { notice(sid(1));addSeal(1,2); }
    }
    bool blocksHeal(int target) override { return std::find(blocked.begin(),blocked.end(),target)!=blocked.end(); }
    int p_before_turn_begin(int&,int actor) override {
        blocked.clear(); noMight=false;
        if(actor==id) expires=tap;
        return GE_SUCCESS;
    }
    Options activeSkills() override {
        Options opts;
        for(int target:players(color)) if(target!=id) for(int n=1;n<=token[0];++n)
            opts.push_back({sid(4),{},{target},{n},35+std::min(n,at(target)->getCrossMax()-at(target)->getCrossNum())*9,
                            "移除 "+std::to_string(n)+" 圣印"});
        if(getEnergy()) opts.push_back({sid(6),{},{},{},token[0]>=4?12:55,""});
        return opts;
    }
    int resolveSkill(int& step,const AnnivOption& m) override {
        if(m.skill==sid(4)) {
            const int n=m.args[0], target=m.targets[0];
            notice(m.skill,target);tokenChange(0,token[0]-n);
            changeHeal(at(target),n);
            requestDiscard(id,1,m.skill);
        } else if(m.skill==sid(6)) {
            notice(m.skill);pay(1);noMight=true;addSeal(2,4);
            Options opts;
            for(int c:handCards) opts.push_back({m.skill,{c},{},{},getHandCardNum()>=getHandCardMax()?15:-5,"弃1张牌"});
            int i=ask(m.skill,opts);
            if(i>=0) discard(opts[i].cards,m.skill);
        } else return GE_INVALID_ACTION;
        addAction(ACTION_ATTACK,m.skill);
        step=STEP_DONE; return GE_URGENT;
    }
    int p_timeline_1(int& step,CONTEXT_TIMELINE_1* c) override {
        if(c->attack.srcID!=id || !c->attack.isActive) return GE_SUCCESS;
        int dst=c->attack.dstID;
        if(!noMight && token[0]>=2 && confirm(sid(2),32,dst)) {
            notice(sid(2),dst);tokenChange(0,token[0]-2);
            if(c->hitRate==RATE_NORMAL)c->hitRate=RATE_NOREATTACK;
            if(getCardByID(c->attack.cardID)->getProperty()==PROPERTY_HOLY) ++c->harm.point;
            blocked.push_back(id);blocked.push_back(dst);
        }
        Options opts;
        for(int n=1;n<=token[0];++n) opts.push_back({sid(3),{},{dst},{n},32+n,"移除 "+std::to_string(n)+" 圣印"});
        int i=ask(sid(3),opts);
        if(i<0)return GE_SUCCESS;
        const int n=opts[i].args[0];notice(sid(3),dst);tokenChange(0,token[0]-n);
        c->harm.point+=n-1;damage(dst,1,sid(3));step=STEP_DONE;return GE_URGENT;
    }
    int p_timeline_2_hit(int&,CONTEXT_TIMELINE_2_HIT* c) override {
        if(c->attack.srcID==id && c->attack.isActive) {notice(sid(1));changeHeal(this,1);}
        return GE_SUCCESS;
    }
    int p_fix_morale(int&,CONTEXT_LOSE_MORALE* c) override {
        if(tap && at(c->dstID)->getColor()==color)
            c->howMany=std::min(c->howMany,std::max(0,teamArea->getMorale(color)-1));
        return GE_SUCCESS;
    }
    int p_timeline_3(int& step,CONTEXT_TIMELINE_3* c) override {
        if(!tap || c->dstID!=id || c->harm.point<=0) return GE_SUCCESS;
        notice(sid(5)); c->harm.point=0;
        later([this]{resetFlame();});
        HARM h{};h.type=HARM_MAGIC;h.srcID=id;h.point=1;h.cause=sid(5);
        engine->setStateTimeline6(id,h);step=STEP_DONE;return GE_URGENT;
    }
    int p_turn_end(int& step,int actor) override {
        if(actor!=id || !tap || !expires)return GE_SUCCESS;
        resetFlame();
        int target=selectTarget(sid(5),players(1-color),false);
        notice(sid(5),target);damage(target,2,sid(5));
        step=STEP_DONE;return GE_URGENT;
    }
};

class Inquisitor : public FirstRules {
    bool judged=false;
    bool holyAlly() {
        const Ids holy{6,7,10,15,25,35,37,201,205,209,211,218,219,220,231};
        for(int p:players(color)) if(p!=id && std::find(holy.begin(),holy.end(),at(p)->getRoleID())!=holy.end()) return true;
        return false;
    }
public:
    Inquisitor(GameGrail* g,int seat,int role,int color):FirstRules(g,seat,role,color){tokenMax[0]=3;tokenMax[1]=4;}
    int p_before_turn_begin(int&,int) override {
        judged=false;crossMax=2+int(holyAlly());return GE_SUCCESS;
    }
    int p_after_attack(int&,int actor) override {
        if(actor==id) {
            int target=selectTarget(sid(1),players(),false,true);
            notice(sid(1),target);changeHeal(at(target),1);
        }
        return GE_SUCCESS;
    }
    void onHeal(int target,int requested,int gained) override {
        if(judged || at(target)->getColor()!=color || requested<=gained || !confirm(sid(2),token[1]<4?55:-5,target)) return;
        judged=true;notice(sid(2),target);
        if(token[1]<4) {
            tokenChange(1,token[1]+1); engine->gainPersonalStones(id,id,0,1); updateEnergy(this);
        }
    }
    void onExtract(int actor,int jewels,int crystals) override {
        if(actor!=id || !jewels&&!crystals) return;
        Options costs;
        for(int target:players(color)) if(target!=id) {
            if(at(target)->getEnergy()+jewels+crystals>at(target)->getEnergyMax()) continue;
            if(token[1]>=3) costs.push_back({sid(3),{},{target},{-1},30,"移除裁决所3治疗"});
            Ids team=players(color);
            for(size_t i=0;i<team.size();++i) for(size_t j=i;j<team.size();++j)
                if(at(team[i])->getCrossNum()>=1 && at(team[j])->getCrossNum()>=(i==j?2:1))
                    costs.push_back({sid(3),{},{target},{team[i],team[j]},18,"移除 "+std::to_string(team[i]+1)+" 与 "+std::to_string(team[j]+1)+" 各1治疗"});
        }
        int k=ask(sid(3),costs);if(k<0)return;
        auto& m=costs[k];auto target=at(m.targets[0]);notice(m.skill,target->getID());
        if(m.args[0]<0) tokenChange(1,token[1]-3); else for(int p:m.args) changeHeal(at(p),-1);
        setGem(gem-jewels);setCrystal(crystal-crystals);target->setGem(target->getGem()+jewels);target->setCrystal(target->getCrystal()+crystals);updateEnergy(this);updateEnergy(target);
        if(handCards.empty())return;
        Options cards;
        for(int c:handCards) cards.push_back({sid(3),{c},{},{},getCardByID(c)->getProperty()==PROPERTY_HOLY?45:20,""});
        int ix=ask(sid(3),cards,false), c=cards[ix].cards[0];
        int enemy=getCardByID(c)->getProperty()==PROPERTY_HOLY?selectTarget(sid(3),players(1-color),true):-1;
        if(enemy>=0) damage(enemy,1,sid(3));
        engine->setStateMoveOneCardNotToHand(id,DECK_HAND,-1,DECK_DISCARD,c,id,sid(3),enemy>=0);
    }
    int p_timeline_6_drawn(int& step,CONTEXT_TIMELINE_6_DRAWN* c) override {
        if(c->dstID!=id) return GE_SUCCESS;
        Options opts;
        for(int card:handCards) if(getCardByID(card)->getType()==TYPE_MAGIC) opts.push_back({sid(4),{card},{},{},28,""});
        int i=ask(sid(4),opts);
        if(i<0) return GE_SUCCESS;
        notice(sid(4));
        later([this]{tokenChange(1,token[1]-1);});
        draw(id,1,sid(4));later([this]{changeHeal(this,1);});
        discard(opts[i].cards,sid(4));step=STEP_DONE;return GE_URGENT;
    }
    int p_timeline_3(int&,CONTEXT_TIMELINE_3* c) override {
        if(at(c->dstID)->getColor()==color && token[1]>=3 && c->harm.point>0 && confirm(sid(5),30,c->dstID)) {
            notice(sid(5),c->dstID);tokenChange(1,token[1]-3);tokenChange(0,std::min(3,token[0]+1));--c->harm.point;
        }
        return GE_SUCCESS;
    }
    int p_boot(int&,int actor) override {
        if(actor==id && getEnergy() && confirm(sid(6),token[1]<=2 || token[0]<3?35:-10)) {
            notice(sid(6));pay(1);tokenChange(0,std::min(3,token[0]+1));tokenChange(1,std::min(4,token[1]+2));
        }
        return GE_SUCCESS;
    }
    Options activeSkills() override {
        Options opts;
        if(!getEnergy()) return opts;
        for(int n=1;n<=token[0];++n) chooseSets(players(),n,[&](const Ids& targets){
            int score=12;for(int t:targets)score+=at(t)->getHandCardNum()>=at(t)->getHandCardMax()?foeScore(t):0;
            opts.push_back({sid(7),{},targets,{},score,"移除 "+std::to_string(n)+" 裁决"});
        });
        return opts;
    }
    int resolveSkill(int& step,const AnnivOption& m) override {
        if(m.skill!=sid(7))return GE_INVALID_ACTION;
        int n=int(m.targets.size());notice(m.skill,m.targets.front());pay(1);tokenChange(0,token[0]-n);
        requestDiscard(id,n,m.skill);
        auto targets=clockwise(m.targets);for(auto it=targets.rbegin();it!=targets.rend();++it)draw(*it,1,m.skill);
        step=STEP_DONE;return GE_URGENT;
    }
};

class StarWitch : public FirstRules {
    bool ringUsed=false,freeHand=false;
    bool law[3]={true,false,false};
    int laws()const{return int(law[0])+law[1]+law[2];}
    void stats() {
        token[0]=int(law[0]);token[1]=int(law[1]);token[2]=int(law[2]);
    }
    struct Pattern {int different=0,pairs=0,triples=0;};
    Pattern pattern(const Ids& cards,bool element) {
        int count[8]={};Pattern p;
        for(int c:cards) ++count[element?getCardByID(c)->getElement():getCardByID(c)->getProperty()];
        for(int n:count){p.different+=(n>0);p.pairs+=n/2;p.triples+=n/3;}
        return p;
    }
    void golden() {
        if(getHandCardNum()>=2 || !confirm(sid(5),45)) return;
        notice(sid(5));
        later([this]{
            Options swaps;
            for(int c:handCards) for(int r:coverCards) swaps.push_back({sid(5),{c,r},{},{},1,"交换手牌与卢恩"});
            int i=ask(sid(5),swaps);
            if(i>=0) {
                const auto p=swaps[i].cards;
                moveCoverToHand(p[1],id,sid(5)); coverHand({p[0]},sid(5));
            }
        });
        draw(id,1,sid(5));
    }
    void invoke(int k,const Ids& cards) {
        auto e=pattern(cards,true),p=pattern(cards,false);
        notice(sid(6+k));
        if(!k) {
            if(e.different>=4 && p.different>=4){
                Ids allies;for(int t:players(color))if(t!=id)allies.push_back(t);
                int t=selectTarget(sid(6),allies,false,true);
                later([this,t]{engine->gainPersonalStones(id,t,1,0);updateEnergy(at(t));});
            }
            auto e=clockwise(players(1-color));
            for(auto it=e.rbegin();it!=e.rend();++it)damage(*it,1,sid(6));
        } else if(k==1){
            if(p.pairs>1) later([this,p]{
                Options opts;
                for(int a:players(color)){
                    opts.push_back({sid(7),{},{a},{p.pairs},20,"分配全部治疗"});
                    for(int b:players(color))if(a<b)for(int n=1;n<p.pairs;++n)
                        opts.push_back({sid(7),{},{a,b},{n,p.pairs-n},24,"分别分配 "+std::to_string(n)+"、"+std::to_string(p.pairs-n)});
                }
                auto m=opts.at(ask(sid(7),opts,false));for(size_t i=0;i<m.targets.size();++i)changeHeal(at(m.targets[i]),m.args[i]);
            });
            if(e.pairs>1){int dst=selectTarget(sid(7),players(),false);damage(dst,e.pairs,sid(7));}
        } else{
            if(e.triples){engine->gainPersonalStones(id,id,e.triples,0);updateEnergy(this);}
            if(p.triples)teamGem(p.triples);
        }
    }
public:
    StarWitch(GameGrail* g,int seat,int role,int color):FirstRules(g,seat,role,color){
        coverCardsMax=6;for(int& n:tokenMax)n=1;stats();
    }
    int handLimitModifier(int target) override {return target==id?(freeHand?100:1-laws()):0;}
    int p_before_turn_begin(int&,int actor) override {if(actor==id)ringUsed=false;return GE_SUCCESS;}
    Options activeSkills() override {
        Options opts; Ids earth,others;
        for(int c:handCards)if(getCardByID(c)->getElement()==ELEMENT_EARTH)earth.push_back(c);
        for(int t:players())if(t!=id)others.push_back(t);
        if(!ringUsed)for(int n=1;n<=std::min(int(earth.size()),int(others.size())+1);++n)
            chooseSets(earth,n,[&](const Ids& cost){chooseSets(others,n-1,[&](const Ids& dst){
                opts.push_back({sid(2),cost,dst,{},35+int(cost.size()),""});});});
        if(gem && (coverCards.size()<6||!handCards.empty()))
            opts.push_back({sid(9),{},{},{},getHandCardNum()>3?30:7,""});
        return opts;
    }
    int resolveSkill(int& step,const AnnivOption& m) override {
        if(m.skill==sid(2)) {
            ringUsed=true;addAction(ACTION_MAGIC,m.skill);
            notice(m.skill);Ids dst=m.targets;dst.push_back(id);dst=clockwise(dst);
            for(auto it=dst.rbegin();it!=dst.rend();++it){int t=*it;draw(t,1,m.skill);later([this,t]{changeHeal(at(t),1);});}
            discard(m.cards,m.skill);
        } else if(m.skill==sid(9)){
            notice(m.skill);pay(1,true);freeHand=true;
            later([this]{
                Options opts;
                for(int n=1;n<=std::min({1+laws(),int(handCards.size()),6-int(coverCards.size())});++n)
                    chooseSets(hand(),n,[&](const Ids& cs){opts.push_back({sid(9),cs,{},{},10+n,"盖为卢恩"});});
                int k=ask(sid(9),opts);
                later([this]{freeHand=false;HARM h{};h.srcID=id;h.cause=sid(9);h.type=HARM_NONE;engine->setStateHandOverLoad(id,h);});
                if(k>=0)coverHand(opts[k].cards,sid(9));
            });
            if(confirm(sid(9),30))draw(id,1,sid(9));
        } else return GE_INVALID_ACTION;
        step=STEP_DONE;return GE_URGENT;
    }
    int engrave(int& step,int actor){
        if(actor!=id || coverCards.size()>=6 || !confirm(sid(3)))return GE_SUCCESS;
        notice(sid(3));fromPile(1,sid(3));step=STEP_DONE;return GE_URGENT;
    }
    int p_after_attack(int& step,int actor) override{return engrave(step,actor);}
    int p_after_magic(int& step,int actor) override{return engrave(step,actor);}
    int p_boot(int& step,int actor) override {
        if(actor!=id)return GE_SUCCESS;
        const char* labels[]={"繁星","影月","蚀日"};
        Options opts;
        if(coverCards.size()<6) for(int c:handCards) for(int k=0;k<3;++k)if(!law[k])
            opts.push_back({sid(4),{c},{},{0,k},30,std::string("放置律法·")+labels[k]});
        for(int n=1;n<=int(coverCards.size());++n)chooseSets(cover(),n,[&](const Ids& cs){
            auto e=pattern(cs,true),p=pattern(cs,false);
            bool fits[]={e.different>=4||p.different>=4,e.pairs>=2||p.pairs>=2,e.triples||p.triples};
            int eligible=0;
            for(int k=0;k<3;++k)if(law[k]&&fits[k])eligible|=1<<k;
            if(laws())for(int mask=0;mask<8;++mask)if(!(mask&~eligible)){
                std::string label=mask?"发动":"仅移除卢恩和律法";int score=mask?35:0;
                for(int k=0;k<3;++k)if(mask&(1<<k)){label+=std::string("·")+labels[k];score+=10;}
                opts.push_back({sid(4),cs,{},{1,mask},score,label});
            }
        });
        int i=ask(sid(4),opts);if(i<0)return GE_SUCCESS;
        auto m=opts[i];int k=m.args[1];notice(sid(4));
        later([this]{golden();});
        if(!m.args[0]){
            law[k]=true;stats();
            if(confirm(sid(4),getHandCardNum()<=4?34:-5))draw(id,1,sid(4));
            coverHand(m.cards,sid(4));
        } else{
            later([this]{
                Options remove;
                const char* labels[]={"繁星","影月","蚀日"};
                for(int i=0;i<3;++i)if(law[i])remove.push_back({sid(4),{},{},{i},25,labels[i]});
                int idx=ask(sid(4),remove,false);law[remove[idx].args[0]]=false;stats();
            });
            for(int index=2;index>=0;--index)if(k&(1<<index))
                later([this,index,m]{invoke(index,m.cards);});
            removeCover(m.cards,sid(4),true);
        }
        step=STEP_DONE;return GE_URGENT;
    }
};

class Recorder : public FirstRules {
    bool initialized=false, rebutted=false;
    static constexpr int book=192;
    HARM movement(int skill,int n) {
        HARM h{};h.srcID=id;h.cause=skill;h.point=n;h.type=HARM_NONE;return h;
    }
    void gainHistory(int n) {
        if(n<1)return;
        tokenChange(0,std::min(3,token[0]+n));
        if(token[0]<3)return;
        notice(sid(3));tokenChange(0,0);
        later([this]{
            if(checkOneHandCard(book)!=GE_SUCCESS)
                engine->pushGameState(new StateHandChange(id,CHANGE_ADD,1,{book},movement(sid(3),1),DECK_DISCARD));
        });
        requestDiscard(id,1,sid(3));
    }
    void exchange(int skill,bool twoForAny) {
        Ids hs=hand(),rs=cover();
        if(rs.empty() || hs.size()<(twoForAny?2:1))return;
        Options give;
        for(int n=twoForAny?2:1;n<=std::min(2,int(hs.size()));++n){
            if(!twoForAny && int(rs.size())<n)continue;
            chooseSets(hs,n,[&](const Ids& cs){give.push_back({skill,cs,{},{},15,"放入遗迹"});});
        }
        int first=ask(skill,give);if(first<0)return;
        Ids cost=give[first].cards;
        Options take;
        int low=twoForAny?1:int(cost.size()),high=twoForAny?int(rs.size()):low;
        for(int n=low;n<=high;++n)chooseSets(rs,n,[&](const Ids& cs){
            int expected=getHandCardNum()-cost.size()+n;
            take.push_back({skill,cs,{},{},32-std::abs(getHandCardMax()-2-expected)*7,"取回手牌"});
        });
        int second=ask(skill,take,false);if(second<0)return;
        const Ids gain=take[second].cards;
        auto h=movement(skill,gain.size());
        // Send hand cards first. Release the cover limit only during the two halves of the exchange.
        int limit=coverCardsMax;coverCardsMax+=cost.size();
        later([this,limit]{coverCardsMax=limit;engine->setStateCoverOverLoad(id);});
        engine->setStateMoveCardsToHand(id,DECK_COVER,id,DECK_HAND,gain.size(),gain,h,true);
        coverHand(cost,skill,true);
    }
    void playHeld(int card,int target) {
        // Staged only for the built-in use-card transfer; this is not a card gained by the player.
        addHandCards(1,{card});
        auto c=getCardByID(card);
        if(c->getType()==TYPE_ATTACK){
            engine->setStateTimeline1(card,target,id,true);
            engine->setStateUseCard(card,target,id);
        }else if(c->getName()==NAME_MISSILE){
            engine->pushGameState(StateMissiled::create(engine,card,target,id));
            engine->setStateUseCard(card,target,id);
        }else engine->setStateUseCard(card,target,id,true);
    }
    void revealTwo(){
        Ids held=engine->revealAndHoldTop(id,2);
        Options opts;
        const char* names[]={"","中毒","虚弱","圣盾","魔弹","圣光","风斩","水斩","火斩","地斩","雷斩","暗灭"};
        for(int c:held){
            const auto card=getCardByID(c);
            for(int p:players()){
                int name=card->getName();
                bool legal=false;
                if(card->getType()==TYPE_ATTACK)legal=v_attack(c,p,false)==GE_SUCCESS;
                else if(name==NAME_MISSILE)legal=v_missile(c,p,false)==GE_SUCCESS;
                else if(name==NAME_POISON)legal=at(p)->getRoleID()!=227;
                else if(name==NAME_WEAKEN || name==NAME_SHIELD){
                    handCards.push_back(c);
                    legal=(name==NAME_SHIELD?v_shield(c,at(p)):v_weaken(c,at(p)))==GE_SUCCESS;
                    handCards.pop_back();
                }
                if(legal)opts.push_back({sid(2),{},{p},{c},(name==NAME_SHIELD?-1:1)*foeScore(p),
                    std::string("打出")+names[name]+" #"+std::to_string(c)});
            }
        }
        int i=ask(sid(2),opts);
        if(i<0){engine->discardHeld(held);gainHistory(held.size());return;}
        int c=opts[i].args[0],target=opts[i].targets[0];
        held.erase(std::find(held.begin(),held.end(),c));
        later([this,held]{engine->discardHeld(held);gainHistory(held.size());});
        later([this,c,target]{playHeld(c,target);});
        requestDiscard(id,1,sid(2));
    }
    void discover(){
        bool seen[8]={};Ids revealed;
        while(revealed.size()<8){
            auto one=engine->revealAndHoldTop(id,1);if(one.empty())break;
            revealed.push_back(one.front());
            int e=getCardByID(one.front())->getElement();
            if(seen[e])break;
            seen[e]=true;
        }
        int n=std::min(int(revealed.size())-3,engine->getGameMaxPlayers());
        if(n>0)later([this,n]{
            Options victims;chooseSets(players(),n,[&](const Ids& group){
                int score=0;for(int p:group)score+=foeScore(p);
                victims.push_back({sid(6),{},group,{},score,"受到2点法术伤害"});
            });
            int i=ask(sid(6),victims,false);if(i<0)return;
            auto victimsInOrder=clockwise(victims[i].targets);
            for(auto it=victimsInOrder.rbegin();it!=victimsInOrder.rend();++it)damage(*it,2,sid(6));
        });
        if(!revealed.empty())engine->pushGameState(new StateCoverChange(id,CHANGE_ADD,revealed.size(),revealed,movement(sid(6),revealed.size()),DECK_PILE));
    }
public:
    Recorder(GameGrail* g,int seat,int role,int color):FirstRules(g,seat,role,color){coverCardsMax=8;tokenMax[0]=3;}
    int p_before_turn_begin(int& step,int) override{
        rebutted=false;if(initialized)return GE_SUCCESS;
        initialized=true;notice(sid(1));
        auto cs=engine->revealAndHoldTop(id,3);
        if(cs.empty())return GE_SUCCESS;
        engine->pushGameState(new StateCoverChange(id,CHANGE_ADD,cs.size(),cs,movement(sid(1),cs.size()),DECK_PILE));
        step=STEP_DONE;return GE_URGENT;
    }
    int p_boot(int& step,int actor) override {
        if(actor!=id||!getEnergy()||!confirm(sid(9)))return GE_SUCCESS;
        pay(1);notice(sid(9));
        later([this]{exchange(sid(9),true);});
        gainHistory(2);step=STEP_DONE;return GE_URGENT;
    }
    Options activeSkills() override {
        Options opts{{sid(2),{},{},{},handCards.empty()?55:33,""}};
        if(checkOneHandCard(book)==GE_SUCCESS)opts.push_back({sid(6),{book},{},{},coverCards.size()<4?62:30,""});
        return opts;
    }
    int resolveSkill(int& step,const AnnivOption& m) override {
        if(m.skill==sid(2)){notice(m.skill);later([this]{revealTwo();});}
        else if(m.skill==sid(6)){
            notice(m.skill);
            later([this]{discover();});
            removeCover(cover(),m.skill,true);discard({book},m.skill);
        }else return GE_INVALID_ACTION;
        step=STEP_DONE;return GE_URGENT;
    }
    int p_timeline_1(int& step,CONTEXT_TIMELINE_1* c) override{
        if(c->attack.srcID!=id||!c->attack.isActive)return GE_SUCCESS;
        if(step==STEP_INIT && c->attack.cardID==book && confirm(sid(8),40,c->attack.dstID)){
            notice(sid(8),c->attack.dstID);step=1;
            later([this]{exchange(sid(8),false);});
            requestDiscard(c->attack.dstID,1,sid(8),DECK_COVER,id,true);
            return GE_URGENT;
        }
        if(rebutted || coverCards.empty())return GE_SUCCESS;
        int element=getCardByID(c->attack.cardID)->getElement();Ids matching;
        for(int relic:coverCards){
            int e=getCardByID(relic)->getElement();
            if(e==element||e==ELEMENT_LIGHT||e==ELEMENT_DARKNESS)matching.push_back(relic);
        }
        Options opts;
        for(int n=1;n<=int(matching.size());++n)chooseSets(matching,n,[&](const Ids& cs){
            opts.push_back({sid(4),cs,{},{},n>1||n==coverCards.size()?30+n:-3,"移除遗迹"});
        });
        int i=ask(sid(4),opts);if(i<0)return GE_SUCCESS;
        const auto cs=opts[i].cards;
        for(int relic:cs)if(getCardByID(relic)->getElement()!=element){notice(sid(5));break;}
        notice(sid(4));rebutted=true;
        c->harm.point+=int(cs.size())-1;
        if(cs.size()>1)addAction(ACTION_MAGIC,sid(4));
        if(cs.size()==coverCards.size())teamGem(1);
        removeCover(cs,sid(4),true);step=STEP_DONE;return GE_URGENT;
    }
};

class Cardinal : public FirstRules {
    bool didSpecial=false,silverPraise=false,reforged=false;
    bool pendingLimit[MAXPLAYER]={};
    bool cardinal()const{return roleID==201;}
    void bullets(int amount){tokenChange(0,std::max(0,std::min(3,token[0]+amount)));}
    void relics(int amount){tokenChange(1,std::max(0,std::min(3,token[1]+amount)));}
    void checkHandLimit(int seat) {
        if(pendingLimit[seat]||at(seat)->getHandCardNum()<=at(seat)->getHandCardMax())return;
        pendingLimit[seat]=true;
        engine->afterCurrentHandler([this,seat]{later([this,seat]{
            pendingLimit[seat]=false;
            HARM h{};h.srcID=id;h.cause=CAUSE_OVERLOAD;h.type=HARM_NONE;
            engine->setStateHandOverLoad(seat,h);
        });});
    }
    void swapForm(int role){
        setRoleID(role);
        engine->getPlayerInfo(id)->set_role_id(role);
        if(role==202)for(int seat:players())checkHandLimit(seat);
    }
    void purge(int cause){
        auto effects=getBasicEffect();
        for(auto it=effects.rbegin();it!=effects.rend();++it)
            engine->setStateMoveOneCardNotToHand(id,DECK_BASIC_EFFECT,-1,DECK_DISCARD,it->card,id,cause,true);
        changeHeal(this,-crossNum);
    }
    void healCosts(Options& opts,int skill,bool friendly){
        Ids targets=players(friendly?color:-1);
        for(size_t i=0;i<targets.size();++i) for(size_t j=i;j<targets.size();++j){
            int a=targets[i],b=targets[j];
            if(at(a)->getCrossNum()<1 || at(b)->getCrossNum()<(a==b?2:1))continue;
            opts.push_back({skill,{},{a,b},{},24+(at(a)->getColor()!=color?17:0)+(at(b)->getColor()!=color?17:0),"移除2治疗"});
        }
    }
    void removeOrb() {
        if(coverCards.empty())return;
        removeCover({coverCards.front()},20208,true);
    }
    void orbVisits(int seat){
        if(coverCards.empty())return;
        auto holder=at(seat); int type=getCardByID(coverCards.front())->getType();
        Options opts;
        for(int c:holder->getHandCards()) if(getCardByID(c)->getType()==type)
            opts.push_back({20206,{c},{},{},holder->getColor()==color?40:4,"弃同种类牌"});
        opts.push_back({20206,{},{},{},holder->getColor()==color?0:30,"摸2张，铸律者阵营士气-1"});
        AnnivOption m=opts.at(askAs(seat,20206,opts,false));
        notice(20206,seat);
        bool end=m.cards.empty()&&token[1]<1;
        later([this,seat,end]{
            if(end){removeOrb();return;}
            const int next=at(seat)->getPost()->getID();
            notice(20207,next);
            if(next!=id){orbVisits(next);return;}
            Options opts{{20207,{},{},{-1},15,"变为红衣主教"}};
            for(int n=0;n<=std::min(2,token[0]);++n)for(int t:players())
                opts.push_back({20207,{},{t},{n},n?foeScore(t):0,"移除 "+std::to_string(n)+" 银制子弹"});
            auto m=opts.at(ask(20207,opts,false));
            if(m.args[0]<0)swapForm(201);
            else {bullets(-m.args[0]);draw(m.targets[0],m.args[0],20207);}
            removeOrb();
        });
        if(m.cards.empty()){
            later([this]{
                HARM h{};h.srcID=id;h.cause=20206;h.type=HARM_NONE;h.point=1;
                engine->setStateStartLoseMorale(1,id,h,{});
            });
            draw(seat,2,20206);
        } else engine->setStateMoveOneCardNotToHand(seat,DECK_HAND,-1,DECK_DISCARD,m.cards[0],id,20206,true);
    }
public:
    Cardinal(GameGrail* g,int seat,int role,int color):FirstRules(g,seat,role,color){tokenMax[0]=tokenMax[1]=3;coverCardsMax=1;}
    int handLimitModifier(int target) override {
        return !cardinal()&&crossNum<crossMax&&!at(target)->getCrossNum()?-1:0;
    }
    void onHealSpent(int target,int before,int after) override {
        if(cardinal() || crossNum>=crossMax)return;
        if(target==id && before>=crossMax)for(int seat:players())checkHandLimit(seat);
        else if(!after)checkHandLimit(target);
    }
    void onHeal(int target,int,int gained) override {
        if(!cardinal() && target==id && gained>0) {
            notice(sid(1));
            engine->afterCurrentHandler([this]{
                HARM h{};h.srcID=id;h.cause=20201;h.type=HARM_NONE;
                if(teamArea->getMorale(color)>1)engine->setStateStartLoseMorale(1,id,h,{});
            });
        }
    }
    int p_fix_morale(int&,CONTEXT_LOSE_MORALE* c) override{
        if(c->harm.srcID==id && c->harm.cause==20201)
            c->howMany=std::max(0,std::min(c->howMany,teamArea->getMorale(color)-1));
        return GE_SUCCESS;
    }
    int p_before_turn_begin(int&,int actor) override {
        silverPraise=false;reforged=false;if(actor==id)didSpecial=false;return GE_SUCCESS;
    }
    Options activeSkills() override {
        Options opts;const int skill=cardinal()?sid(4):sid(3);
        if(cardinal() && token[0])opts.push_back({skill,{},{},{1},26,"移除1银制子弹"});
        healCosts(opts,skill,cardinal());
        return opts;
    }
    int resolveSkill(int& step,const AnnivOption& m) override{
        bool was=cardinal();
        if(m.skill!=(was?sid(4):sid(3)))return GE_INVALID_ACTION;
        notice(m.skill);
        if(!m.args.empty())bullets(-1);else for(int p:m.targets)changeHeal(at(p),-1);
        if(was){
            relics(2);
            later([this]{swapForm(202);});
            if(getHandCardNum()>4)requestDiscard(id,getHandCardNum()-4,m.skill);
        }else{
            bullets(2);later([this]{swapForm(201);});addAction(ACTION_ATTACK,m.skill);
        }
        purge(m.skill);step=STEP_DONE;return GE_URGENT;
    }
    int p_boot(int& step,int actor) override {
        if(actor!=id||!cardinal())return GE_SUCCESS;
        if(step==STEP_INIT && token[0]>=2){
            int dst=selectTarget(sid(2),players(color),true,true);
            if(dst>=0){
                notice(sid(2),dst);bullets(-2);auto cards=at(dst)->getHandCards();
                Options opts;for(int c:cards)opts.push_back({sid(2),{c},{},{},getCardByID(c)->getProperty()==PROPERTY_HOLY?44:20,""});
                if(!opts.empty()){
                    auto m=opts.at(askAs(dst,sid(2),opts,false));
                    if(getCardByID(m.cards[0])->getProperty()==PROPERTY_HOLY) {
                        later([this]{changeHeal(this,1);draw(id,1,20102);});
                    }
                    engine->setStateMoveOneCardNotToHand(dst,DECK_HAND,-1,DECK_DISCARD,m.cards[0],id,sid(2),true);
                    step=STEP_DONE;return GE_URGENT;
                }
                return GE_SUCCESS;
            }
        }
        int empty=0;for(int t:players(color))empty+=!at(t)->getCrossNum();
        if(empty&&getEnergy()&&confirm(sid(6),empty>1?40:12)){notice(sid(6));pay(1);for(int t:players(color))if(!at(t)->getCrossNum())changeHeal(at(t),1);}
        return GE_SUCCESS;
    }
    int p_after_magic(int&,int actor) override {
        if(actor==id&&cardinal()){notice(sid(1));bullets(1);}
        return GE_SUCCESS;
    }
    int p_after_attack(int&,int actor) override{
        if(actor!=id)return GE_SUCCESS;
        if(cardinal()){notice(sid(1));bullets(1);}
        else if(!silverPraise&&token[0]>=2){
            int dst=selectTarget(sid(5),players(),true,true);
            if(dst>=0){silverPraise=true;notice(sid(5),dst);bullets(-2);addAction(ACTION_ATTACK,sid(5));changeHeal(at(dst),1);}
        }
        return GE_SUCCESS;
    }
    int p_after_special(int&,int actor) override {if(actor==id)didSpecial=true;return GE_SUCCESS;}
    int p_timeline_1(int&,CONTEXT_TIMELINE_1* c) override{
        if(cardinal() && c->attack.srcID==id&& c->attack.isActive && token[0]){
            int dst=selectTarget(sid(3),players(),true,true);
            if(dst>=0){notice(sid(3),dst);bullets(-1);changeHeal(at(dst),1);}
        }
        return GE_SUCCESS;
    }
    int p_timeline_2_hit(int&,CONTEXT_TIMELINE_2_HIT* c) override{
        if(!cardinal() && c->attack.srcID==id && c->attack.isActive){notice(sid(2),c->attack.dstID);++c->harm.point;changeHeal(this,1);}
        return GE_SUCCESS;
    }
    int p_before_lose_morale(int&,CONTEXT_LOSE_MORALE* c) override{
        if(at(c->dstID)->getColor()!=color||c->harm.type!=HARM_NONE ||c->howMany<=0||token[1]==0)return GE_SUCCESS;
        int skill=cardinal()?sid(5):sid(4),max=std::min({c->howMany,token[1],cardinal()?1:3});
        Options opts;for(int n=1;n<=max;++n)opts.push_back({skill,{},{},{n},26+n,"移除 "+std::to_string(n)+" 圣遗物"});
        int k=ask(skill,opts);if(k>=0){int n=opts[k].args[0];notice(skill);relics(-n);c->howMany-=n;bullets(n);}
        return GE_SUCCESS;
    }
    int p_turn_end(int& step,int actor) override{
        if(actor!=id ||cardinal()||didSpecial||reforged||!getEnergy()||!coverCards.empty())return GE_SUCCESS;
        Options opts;for(int c:handCards)if(c!=192)opts.push_back({sid(8),{c},{},{},26,"放置在王权宝珠上"});
        int i=ask(sid(8),opts);if(i<0)return GE_SUCCESS;
        reforged=true;notice(sid(8));pay(1);
        later([this]{relics(2);orbVisits(id);});draw(id,1,sid(8));coverHand(opts[i].cards,sid(8),true);
        step=STEP_DONE;return GE_URGENT;
    }
};
}

PlayerEntity* createAnnivFirst(GameGrail* g,int seat,int role,int color) {
    switch(role) {
    case 201: case 202: return new Cardinal(g,seat,role,color);
    case 203:return new Recorder(g,seat,role,color);
    case 204: return new Ranger(g,seat,role,color);
    case 205: return new Inquisitor(g,seat,role,color);
    case 206: return new StarWitch(g,seat,role,color);
    case 207: return new BattleMage(g,seat,role,color);
    case 208: return new WitchHunter(g,seat,role,color);
    case 209: return new Templar(g,seat,role,color);
    default: throw GE_INVALID_ROLEID;
    }
}
