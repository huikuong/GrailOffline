#include "AnnivMiddle.h"
#include "AnniversaryHero.h"
#include <algorithm>
#include <functional>
#include <memory>

namespace {
using Ids = std::vector<int>;
using Options = std::vector<AnnivOption>;

// Resume a multi-part effect after the states it queued (including overload and responses).
class ContinueMiddleSkill : public GrailState {
public:
    explicit ContinueMiddleSkill(std::function<void()> fn):GrailState(-120),work(std::move(fn)) {}
    int handle(GameGrail* game) override {
        auto run=std::move(work);
        game->popGameState();
        run();
        return GE_SUCCESS;
    }
private:
    std::function<void()> work;
};

// A skill can require an immediate action while another action is still resolving.
// Run native after-action hooks without advancing the enclosing player's turn.
class EndEmbeddedAction : public GrailState {
public:
    EndEmbeddedAction(int who,bool isAttack):GrailState(-121),source(who),attack(isAttack){}
    int handle(GameGrail* game) override {
        PlayerEntity* handler=nullptr;
        while(iterator<game->getGameMaxPlayers()) {
            handler=game->getNextPlayerEntity(handler,iterator,step);
            int ret=attack?handler->p_after_attack(step,source):handler->p_after_magic(step,source);
            moveIterator(ret);
            if(ret!=GE_SUCCESS)return ret;
        }
        game->popGameState();
        return GE_SUCCESS;
    }
private:
    int source;
    bool attack;
};

std::vector<Ids> groups(const Ids& values, int count) {
    std::vector<Ids> out;
    Ids current;
    std::function<void(size_t)> visit = [&](size_t pos) {
        if (static_cast<int>(current.size()) == count) {
            out.push_back(current);
            return;
        }
        for (size_t i=pos; i<values.size(); ++i) {
            current.push_back(values[i]);
            visit(i+1);
            current.pop_back();
        }
    };
    visit(0);
    return out;
}

class MiddleHero : public AnniversaryHero {
public:
    using AnniversaryHero::AnniversaryHero;
protected:
    PlayerEntity& at(int seat) { return *engine->getPlayerEntity(seat); }
    void after(std::function<void()> task) {engine->pushGameState(new ContinueMiddleSkill(std::move(task)));}
    void embeddedAttack(int card,int target) {
        engine->pushGameState(new EndEmbeddedAction(id,true));
        engine->setStateTimeline1(card,target,id,true);
        engine->pushGameState(new StateBeforeAttack(target,id));
        engine->setStateUseCard(card,target,id);
    }
    Ids covers() {return {coverCards.begin(),coverCards.end()};}
    void move(int seat,int from,int toSeat,int to,const Ids& cards,int skill,bool show=true) {
        if(cards.empty()) return;
        engine->setStateMoveCards(seat,from,toSeat,to,cards.size(),cards,effect(cards.size(),skill),show);
    }
    Ids chooseCards(int skill,int chooser,const Ids& pool,int count,bool optional=false) {
        Options opts;
        for(auto c:groups(pool,count)) opts.push_back({skill,c,{},{},12});
        int i=askAs(chooser,skill,opts,optional);return i<0?Ids{}:opts[i].cards;
    }
    // Claim only a printed card still in discard when this part of an effect resolves.
    bool reclaim(int card,int seat,int dest,int skill,bool show=true) {
        if(card<0 || card>=CARDSUM || !engine->discardPile().contains(card)) return false;
        move(-1,DECK_DISCARD,seat,dest,{card},skill,show);
        return true;
    }
    Ids cardsOf(int seat) {
        auto list = at(seat).getHandCards();
        return {list.begin(),list.end()};
    }
    HARM effect(int n, int skill) const { return {HARM_NONE,n,id,skill}; }
    void requestCards(int seat,int n,int skill,bool show=false,int owner=-1,int dest=DECK_DISCARD) {
        engine->pushGameState(new StateRequestHand(seat,effect(n,skill),owner,dest,show));
    }
    void heal(int seat,int n) {
        if (n>=0) at(seat).addCrossNum(n);
        else at(seat).subCrossNum(-n);
        GameInfo update;
        Coder::crossNotice(seat,at(seat).getCrossNum(),update);
        engine->sendMessage(-1,MSG_GAME,update);
    }
    void tokens(int slot,int delta) {
        setToken(slot,getToken(slot)+delta);
        GameInfo update;
        Coder::tokenNotice(id,slot,getToken(slot),update);
        engine->sendMessage(-1,MSG_GAME,update);
    }
    void adjustHand(int seat,int count,int skill) {
        int delta=count-at(seat).getHandCardNum();
        if (delta>0) draw(seat,delta,skill);
        if (delta<0) requestCards(seat,-delta,skill);
    }
    void teamCost(bool useGem) {
        if (useGem) teamArea->setGem(color,teamArea->getGem(color)-1);
        else teamArea->setCrystal(color,teamArea->getCrystal(color)-1);
        GameInfo update;
        if (color==RED) {
            update.set_red_gem(teamArea->getGem(color));
            update.set_red_crystal(teamArea->getCrystal(color));
        } else {
            update.set_blue_gem(teamArea->getGem(color));
            update.set_blue_crystal(teamArea->getCrystal(color));
        }
        engine->sendMessage(-1,MSG_GAME,update);
    }
    bool confirm(int skill,int score=12,const std::string& label={}) {
        return ask(skill,{{skill,{},{},{},score,label}})>=0;
    }
    Ids pickTargets(int skill,const Ids& pool,int count,bool benefit,bool optional=false) {
        Options choices;
        for (auto group:groups(pool,count)) {
            int score=0;
            for (int target:group) {
                bool friendly=at(target).getColor()==color;
                if (benefit)
                    score+=(friendly?1:-1)*(at(target).getCrossNum()<at(target).getCrossMax()?15:1);
                else score+=(friendly?-1:1)*(10+at(target).getHandCardNum()-at(target).getCrossNum());
            }
            choices.push_back({skill,{},group,{},score});
        }
        const int i=choices.empty()?-1:ask(skill,choices,optional);
        return i<0?Ids{}:choices[i].targets;
    }
    int finish(int& step) { step=STEP_DONE; return GE_URGENT; }
    int revealedDraw(int seat,int skill) {
        Ids cards;
        if(engine->drawCardsFromPile(1,cards)!=GE_SUCCESS) return -1;
        GameInfo board;
        board.set_pile(engine->drawPile().get_size());
        board.set_discard(engine->discardPile().get_size());
        engine->sendMessage(-1,MSG_GAME,board);
        CardMsg revealed;
        Coder::showCardNotice(seat,1,cards,revealed);
        engine->sendMessage(-1,MSG_CARD,revealed);
        engine->pushGameState(new StateHandChange(seat,CHANGE_ADD,1,cards,effect(1,skill),DECK_PILE));
        return cards.front();
    }
    Ids picked;
public:
    int v_request_hand(int seat,int n,Ids cards,HARM harm) override {
        int result=PlayerEntity::v_request_hand(seat,n,cards,harm);
        if(result==GE_SUCCESS && harm.srcID==id && harm.cause/100==roleID) picked=cards;
        return result;
    }
};

class SwordWitch : public MiddleHero {
public:
    using MiddleHero::MiddleHero;
    int p_before_turn_begin(int&,int) override {
        attacks=0;
        imagined=false;
        shadow=false;
        martialOnly=false;
        return GE_SUCCESS;
    }
    int p_after_attack(int& step,int source) override {
        if(source!=id) return GE_SUCCESS;
        ++attacks;
        martialOnly=false;
        if(attacks==1 || attacks==2 || attacks==4) notice(sid(3));
        addAction(ACTION_ATTACK,sid(1));
        if(!shadow && gem>0 && getHandCardNum()>=2 && confirm(sid(4),getHandCardNum()>=4?18:5)) {
            shadow=true;
            pay(1,true);
            notice(sid(4));
            addAction(ACTION_ATTACK,sid(4));
            draw(id,1,sid(4));
            requestCards(id,2,sid(4));
            return finish(step);
        }
        return GE_SUCCESS;
    }
    int p_additional_action(int chosen) override {
        martialOnly=chosen==sid(1);
        return PlayerEntity::p_additional_action(chosen);
    }
    int v_additional_action(int chosen) override {
        const int base=PlayerEntity::v_additional_action(chosen);
        if(base!=GE_SUCCESS || chosen!=sid(1))return base;
        for(int c:handCards)if(getCardByID(c)->getProperty()==PROPERTY_MARTIAL)
            for(int t:players(1-color))if(PlayerEntity::v_attack(c,t)==GE_SUCCESS)return GE_SUCCESS;
        return GE_INVALID_ACTION;
    }
    int v_attack(int card,int dst,bool real=true) override {
        if(martialOnly && getCardByID(card)->getProperty()!=PROPERTY_MARTIAL) return GE_INVALID_ACTION;
        return PlayerEntity::v_attack(card,dst,real);
    }
    int p_timeline_1(int&,CONTEXT_TIMELINE_1* c) override {
        if(c->attack.isActive && c->attack.srcID==id) {
            if(attacks>=1) c->checkShield=false;
            if(attacks>=2) c->hitRate=std::max(c->hitRate,static_cast<int>(RATE_NOREATTACK));
            if(attacks>=4) c->hitRate=RATE_NOMISS;
        }
        return GE_SUCCESS;
    }
    int p_timeline_2_hit(int& step,CONTEXT_TIMELINE_2_HIT* c) override {
        if(!c->attack.isActive || c->attack.srcID!=id) return GE_SUCCESS;
        int target=c->attack.dstID;
        if(step==STEP_INIT) {
            if(imagined || !at(target).getHandCardNum() || !confirm(sid(2),25)) return GE_SUCCESS;
            imagined=true;
            notice(sid(2),target);
            picked.clear();
            requestCards(target,1,sid(2),true);
            step=1;
            return GE_URGENT;
        }
        if(!picked.empty()) {
            const int card=picked.front();
            picked.clear();
            if(getCardByID(card)->getType()==TYPE_MAGIC) c->harm.point+=2;
            else {
                addAction(ACTION_ATTACK,sid(2));
                if(confirm(sid(2),getHandCardNum()<getHandCardMax()?18:-5,"获得展示的攻击牌")) {
                    if(engine->discardPile().deleteOne(card)) {
                        engine->discardPile().push(1,&card);
                        engine->setStateMoveOneCardToHand(-1,DECK_DISCARD,id,DECK_HAND,card,effect(1,sid(2)),true);
                        return finish(step);
                    }
                }
            }
        }
        return GE_SUCCESS;
    }
private:
    int attacks=0;
    bool imagined=false,shadow=false,martialOnly=false;
};

class NobleLady : public MiddleHero {
public:
    using MiddleHero::MiddleHero;
    int p_before_turn_begin(int&,int) override {
        lessons=0;
        friendship=false;
        return GE_SUCCESS;
    }
    void onExtract(int seat,int gems,int) override {
        if(seat==id && gems>0) {
            notice(sid(1));
            engine->gainPersonalStones(id,id,0,1);
        }
    }
    int p_boot(int& step,int seat) override {
        if(seat!=id) return GE_SUCCESS;
        if(step==STEP_INIT) {
            if(getEnergy()==0 || !confirm(sid(4),getHandCardNum()<3?20:-5)) return GE_SUCCESS;
            notice(sid(4));
            pay(1);
            adjustHand(id,4,sid(4));
            step=1;
            return GE_URGENT;
        }
        Options options;
        for(int target:players()) if(target!=id) {
            int diff=4-at(target).getHandCardNum();
            int value=(at(target).getColor()==color?1:-1)*diff;
            for(int gemCost:{0,1}) {
                if((gemCost?teamArea->getGem(color):teamArea->getCrystal(color))==0) continue;
                options.push_back({sid(4),{},{target},{gemCost},value*8-(gemCost?5:2),gemCost?"支付团队宝石":"支付团队水晶"});
            }
        }
        int i=ask(sid(4),options);
        if(i<0) return GE_SUCCESS;
        teamCost(options[i].args[0]!=0);
        adjustHand(options[i].targets[0],4,sid(4));
        return finish(step);
    }
    Options activeSkills() override {
        return {{sid(2),{},{},{},getHandCardNum()<getHandCardMax()?23:6}};
    }
    int resolveSkill(int& step,const AnnivOption& move) override {
        if(move.skill!=sid(2)) return GE_INVALID_ACTION;
        if(step==STEP_INIT) {
            ++lessons;
            seen.clear(); partners.clear();
            notice(sid(2));
            if(gem>0 && !friendship) partners=pickTargets(sid(5),players(color),2,true,true);
            if(!partners.empty()) {
                friendship=true;
                pay(1,true);
                notice(sid(5));
                partnerIndex=0;
                step=1;
            } else {
                int card=revealedDraw(id,sid(2));
                if(card>=0) seen.push_back(card);
                step=3;
                return GE_URGENT;
            }
        }
        if(step==2) {
            seen.insert(seen.end(),picked.begin(),picked.end());
            step=1;
        }
        if(step==1) {
            if(partnerIndex<partners.size()) {
                int target=partners[partnerIndex++];
                picked.clear();
                requestCards(target,1,sid(5),true);
                step=2;
                return GE_URGENT;
            }
            for(auto i=partners.rbegin();i!=partners.rend();++i) draw(*i,1,sid(5));
            step=3;
            return GE_URGENT;
        }
        int water=0,cast=0;
        bool magic=false;
        for(int card:seen) {
            CardEntity* data=getCardByID(card);
            magic|=data->getType()==TYPE_MAGIC;
            cast+=data->getProperty()==PROPERTY_CAST;
            water+=data->getElement()==ELEMENT_WATER;
        }
        if(step==3) {
            step=4;
            if(magic) {
                auto targets=pickTargets(sid(2),players(1-color),2,false);
                for(auto i=targets.rbegin();i!=targets.rend();++i) damage(*i,1,sid(2));
                return GE_URGENT;
            }
        }
        if(step==4) {
            step=5;
            if(cast>0) {
                auto targets=pickTargets(sid(2),players(),cast,false);
                for(auto i=targets.rbegin();i!=targets.rend();++i) damage(*i,1,sid(2));
                return GE_URGENT;
            }
        }
        if(step==5) {
            if(water>0) for(int target:pickTargets(sid(2),players(),water,true)) heal(target,1);
            step=6;
        }
        if(step==6) {
            bool triggered=magic || cast || water;
            if(confirm(sid(3),triggered?(lessons==3?35:-7):30)) {
                notice(sid(3));
                if(!triggered) addAction(ACTION_MAGIC,sid(3));
                else requestCards(id,2,sid(3));
                step=7;
                if(triggered) return GE_URGENT;
            } else return GE_SUCCESS;
        }
        if(lessons==3) engine->gainTeamStones(id,2,0);
        return GE_SUCCESS;
    }
private:
    int lessons=0;
    bool friendship=false;
    Ids seen,partners;
    size_t partnerIndex=0;
};

class FirstBow : public MiddleHero {
public:
    FirstBow(GameGrail* g,int seat,int role,int team): MiddleHero(g,seat,role,team) {
        tokenMax[0]=10; tokenMax[1]=2; token[1]=2;
    }
    Options activeSkills() override {
        Options out;
        auto hand=cardsOf(id);
        for(const auto& pair:groups(hand,2)) {
            auto* a=getCardByID(pair[0]); auto* b=getCardByID(pair[1]);
            if(a->getElement()!=b->getElement()) continue;
            for(int enemy:players(1-color))
                out.push_back({sid(2),pair,{enemy},{},15});
        }
        if(!tap && !transformed) {
            if(crossNum>=2) out.push_back({sid(3),{},{},{0},17,"移除2治疗"});
            if(token[0]>=2) out.push_back({sid(3),{},{},{1},23,"移除2信仰"});
        } else if(tap) {
            // 第一个分支在摸牌后选择目标。
            if(crossNum>0) out.push_back({sid(4),{},{},{0},15,"摸牌并攻击"});
            for(int n=1;n<=crossNum && n<=getHandCardNum();++n) {
                Ids pool;
                for(int e:players(1-color)) if(at(e).getHandCardNum()<=getHandCardNum()-n) pool.push_back(e);
                for(int count=1;count<=n;++count)
                    for(auto targets:groups(pool,count))
                        out.push_back({sid(4),{},targets,{n},12+9*count,"移除"+std::to_string(n)+"治疗并弃牌"});
            }
            int cost=4+std::max(0,teamArea->getMorale(1-color)-teamArea->getMorale(color));
            if(token[1]>0 && token[0]>=cost) out.push_back({sid(token[1]==2?6:7),{},{},{},45});
        }
        return out;
    }
    int resolveSkill(int& step,const AnnivOption& o) override {
        const int s=o.skill;
        if(s==sid(2)) {
            int elem=getCardByID(o.cards[0])->getElement();
            int attack=virtualAttack(elem==ELEMENT_LIGHT?ELEMENT_DARKNESS:elem,PROPERTY_HOLY);
            notice(s,o.targets[0]);virtualCard=attack;
            engine->setStateTimeline1(attack,o.targets[0],id,true);
            engine->setStateUseCard(attack,o.targets[0],id,false,false);
            discard(o.cards,s);
            return finish(step);
        }
        if(s==sid(3)) {
            notice(s);
            if(o.args[0]) tokens(0,-2);else heal(id,-2);
            transformed=true;setTap(true);addAction(ACTION_MAGIC,s);
            return GE_SUCCESS;
        }
        if(s==sid(4)) {
            const int n=o.args[0];
            if(step==STEP_INIT) {
                notice(s);heal(id,-std::max(1,n));
                if(n==0) draw(id,1,s);else requestCards(id,n,s);
                step=1;return GE_URGENT;
            }
            Ids targets=o.targets;
            int points=2;
            if(n==0 && step==1) {
                Ids valid; for(int e:players(1-color)) if(at(e).getHandCardNum()<getHandCardNum()) valid.push_back(e);
                targets=pickTargets(s,valid,1,false);
            } else for(int t:targets) if(at(t).getCrossNum()>0) ++points;
            if(step==1) {
                for(auto it=targets.rbegin();it!=targets.rend();++it)
                    engine->setStateTimeline3(*it,{HARM_ATTACK,points,id,s});
                step=2;
                if(!targets.empty()) return GE_URGENT;
            }
            tokens(0,std::max(n,1));return GE_SUCCESS;
        }
        if(s==sid(6) || s==sid(7)) {
            if(step==STEP_INIT) {
                notice(s);tokens(0,-4-std::max(0,teamArea->getMorale(1-color)-teamArea->getMorale(color)));
                auto* p=getPre(); do {adjustHand(p->getID(),4,s);p=p->getPre();} while(p!=getPre());
                step=1;return GE_URGENT;
            }
            int ours=teamArea->getMorale(color),theirs=teamArea->getMorale(1-color);
            Options adjustments{{s,{},{},{0},ours<theirs?20:0,"调整我方士气"},{s,{},{},{1},ours>theirs?20:0,"调整对方士气"}};
            engine->gainCup(id);
            if(ask(s,adjustments,false)==0) teamArea->setMorale(color,theirs);
            else teamArea->setMorale(1-color,ours);
            if(s==sid(6)) {
                for(int ally:players(color)) heal(ally,1);
                Options extra{{s,{},{},{0},10,"攻击行动"},{s,{},{},{1},10,"法术行动"}};
                addAction(ask(s,extra,false)==0?ACTION_ATTACK:ACTION_MAGIC,s);
            }
            tokens(1,-1);
            if(teamArea->getCup(color)>=5) {
                engine->pushGameState(new StateGameOver(color));return finish(step);
            }
            return GE_SUCCESS;
        }
        return GE_INVALID_ACTION;
    }
    int p_before_turn_begin(int&,int seat) override {
        if(seat==id) {special=false;transformed=false;}
        return GE_SUCCESS;
    }
    int p_before_special(int&,int seat) override {
        if(seat==id) { special=true; if(tap) {notice(sid(3));setTap(false);heal(id,1);} }
        return GE_SUCCESS;
    }
    int p_timeline_1(int&,CONTEXT_TIMELINE_1* c) override {
        if(c->attack.srcID!=id || !c->attack.isActive) return GE_SUCCESS;
        if(getCardByID(c->attack.cardID)->getProperty()!=PROPERTY_HOLY) {notice(sid(1));--c->harm.point;}
        if(tap) {
            Options opts;
            for(int ally:players(color)) {
                int score=at(ally).getCrossNum()<at(ally).getCrossMax()?10:-4;
                if(crossNum) opts.push_back({sid(5),{},{ally},{0},ally==id?-4:score,"移除1治疗"});
                if(token[0]) opts.push_back({sid(5),{},{ally},{1},score-1,"移除1信仰"});
            }
            int i=ask(sid(5),opts);
            if(i>=0) {
                notice(sid(5),opts[i].targets[0]);
                if(opts[i].args[0]) tokens(0,-1);else heal(id,-1);
                heal(opts[i].targets[0],1);
            }
        }
        return GE_SUCCESS;
    }
    int p_timeline_2_hit(int&,CONTEXT_TIMELINE_2_HIT* c) override {
        if(c->attack.srcID==id && getCardByID(c->attack.cardID)->getProperty()==PROPERTY_HOLY) {
            notice(sid(1));tokens(0,1);
        }
        if(c->attack.srcID==id && c->attack.isActive) virtualCard=-1;
        return GE_SUCCESS;
    }
    int p_timeline_2_miss(int& step,CONTEXT_TIMELINE_2_MISS* c) override {
        if(c->srcID!=id || !c->isActive || virtualCard!=c->cardID) return GE_SUCCESS;
        virtualCard=-1; Options options;
        for(int n=1;n<=std::min(2,crossNum);++n) for(int ally:players(color)) if(ally!=id)
            options.push_back({sid(2),{},{ally},{n},at(ally).getHandCardNum()>=at(ally).getHandCardMax()?12:1,"移除"+std::to_string(n)+"治疗"});
        int i=ask(sid(2),options);
        if(i<0) return GE_SUCCESS;
        heal(id,-options[i].args[0]);requestCards(options[i].targets[0],options[i].args[0],sid(2));return finish(step);
    }
    int p_turn_end(int&,int seat) override {
        if(seat!=id || special || getEnergy()==0) return GE_SUCCESS;
        Options opts;
        for(int faith:{0,1}) {
            opts.push_back({sid(8),{},{},{faith,0},faith?10:6,faith?"支付水晶，+1信仰":"支付水晶，+1治疗"});
            if(gem) opts.push_back({sid(8),{},{},{faith,1},faith?12:7,faith?"支付宝石，+1水晶+2信仰":"支付宝石，+1水晶+2治疗"});
        }
        int i=ask(sid(8),opts,false);if(i<0) return GE_SUCCESS;
        auto a=opts[i].args;notice(sid(8));pay(1,a[1]);
        if(a[1]) engine->gainPersonalStones(id,id,0,1);
        if(a[0]) tokens(0,1+a[1]);else heal(id,1+a[1]);
        return GE_SUCCESS;
    }
private:
    bool special=false,transformed=false;
    int virtualCard=-1;
};

class BarrierKeeper : public MiddleHero {
public:
    BarrierKeeper(GameGrail* g,int seat,int role,int team):MiddleHero(g,seat,role,team) {
        coverCardsMax=2;tokenMax[0]=3;
    }
    std::vector<std::string> markersFor(int seat) const override {
        return seat==zone?std::vector<std::string>{"绝界"}:std::vector<std::string>{};
    }
    bool suppressesBasicEffects(int seat) override {return zone==seat;}
    Options activeSkills() override {
        Options out;
        if(coverCards.empty()) for(auto pair:groups(cardsOf(id),2)) out.push_back({sid(1),pair,{},{},25});
        if(token[0]>0) for(int t:players()) if(t!=zone)
            out.push_back({sid(4),{},{t},{},at(t).getBasicEffect().empty()?6:15});
        return out;
    }
    int resolveSkill(int& step,const AnnivOption& o) override {
        notice(o.skill,o.targets.empty()?id:o.targets[0]);
        if(o.skill==sid(1)) {
            after([this]{gainRite();});move(id,DECK_HAND,id,DECK_COVER,o.cards,o.skill);
        } else if(o.skill==sid(4)) {
            tokens(0,-1);zone=o.targets[0];requestCards(id,1,o.skill);
            if(coverCards.empty()) clearZone();
        } else return GE_INVALID_ACTION;
        return finish(step);
    }
    int p_timeline_2_hit(int&,CONTEXT_TIMELINE_2_HIT* c) override {
        if(matches(c->attack.cardID)) {notice(sid(2),c->attack.dstID);++c->harm.point;}
        return GE_SUCCESS;
    }
    int p_timeline_1(int& step,CONTEXT_TIMELINE_1* c) override {
        if(!c->attack.isActive || !matches(c->attack.cardID) || !confirm(sid(3),20)) return GE_SUCCESS;
        notice(sid(3));after([this]{
            if(token[0]<3 || coverCards.empty()) return;
            auto chosen=chooseCards(sid(3),id,covers(),1,true);
            if(chosen.empty()) return;
            tokens(0,-3);
            after([this]{setTap(true);if(coverCards.empty()) clearZone();});
            move(id,DECK_COVER,-1,DECK_DISCARD,chosen,sid(3));
            requestCards(id,1,sid(3));
        });gainRite();
        return finish(step);
    }
    int p_after_attack(int& step,int seat) override {
        if(seat!=zone || coverCards.empty()) return GE_SUCCESS;
        Options opts;for(int c:coverCards) opts.push_back({sid(7),{c},{},{},10});
        int i=askAs(seat,sid(7),opts,true);
        if(i<0) return GE_SUCCESS;
        notice(sid(7),seat);int card=opts[i].cards[0];
        after([this,card,seat] {
            if(checkOneCoverCard(card)==GE_SUCCESS) move(id,DECK_COVER,seat,DECK_HAND,{card},sid(7));
        });
        gainRite();return finish(step);
    }
    int p_turn_end(int& step,int seat) override {
        if(seat!=zone || coverCards.empty()) return GE_SUCCESS;
        auto chosen=chooseCards(sid(6),id,covers(),1);
        if(chosen.empty()) return GE_SUCCESS;
        notice(sid(6),seat);move(id,DECK_COVER,-1,DECK_DISCARD,chosen,sid(6));return finish(step);
    }
    int p_cover_change(int&,int owner,int direction,int,Ids,int,int) override {
        if(owner==id && direction==CHANGE_REMOVE && coverCards.empty() && zone>=0) clearZone();
        return GE_SUCCESS;
    }
    int p_true_lose_morale(int& step,CONTEXT_LOSE_MORALE* c) override {
        if(c->howMany<=0) return GE_SUCCESS;
        if(at(c->dstID).getColor()!=color) {
            if(c->harm.srcID==id && c->harm.cause==sid(9)) {
                Options opts;
                if(teamArea->getCrystal(color)) opts.push_back({sid(9),{},{},{0},15,"移除团队水晶"});
                if(teamArea->getGem(color)) opts.push_back({sid(9),{},{},{1},6,"移除团队宝石"});
                int i=ask(sid(9),opts);
                if(i>=0) {teamCost(opts[i].args[0]);engine->gainPersonalStones(id,id,0,1);}
            }
            return GE_SUCCESS;
        }
        if(!tap || !confirm(sid(5))) return GE_SUCCESS;
        setTap(false);notice(sid(5));engine->gainTeamStones(id,1,0);
        auto targets=pickTargets(sid(5),players(),1,false);if(targets.empty())return GE_SUCCESS;
        int t=targets[0];auto shown=chooseCards(sid(5),t,cardsOf(t),1);
        if(shown.empty())return GE_SUCCESS;
        int card=shown[0];after([this,card]{
            if(getCoverCardNum()<2 && confirm(sid(5))) reclaim(card,id,DECK_COVER,sid(5));
        });move(t,DECK_HAND,-1,DECK_DISCARD,{card},sid(5));return finish(step);
    }
private:
    int zone=-1;
    bool matches(int card) {
        return std::any_of(coverCards.begin(),coverCards.end(),[&](int c){return getCardByID(c)->getElement()==getCardByID(card)->getElement();});
    }
    void gainRite() {
        if(token[0]>=tokenMax[0])return;
        tokens(0,1);
        if(!getEnergy())return;
        auto target=pickTargets(sid(9),players(1-color),1,false,true);
        if(target.empty())return;
        pay(1);notice(sid(9),target[0]);damage(target[0],1,sid(9));
    }
    void clearZone() {notice(sid(6),zone);zone=-1;setTap(false);}
};

class Clergy : public MiddleHero {
public:
    Clergy(GameGrail* g,int seat,int r,int team):MiddleHero(g,seat,r,team),bishop(r==219) {tokenMax[0]=4;}
    int followsSeat() const override { return holder; }
    std::vector<std::string> markersFor(int seat) const override {
        return seat==holder?std::vector<std::string>{bishop?"路标（大罪司教）":"路标（传教士）"}:std::vector<std::string>{};
    }
    int p_before_turn_begin(int&,int) override {
        confession.clear();oracle=false;authority=false;special=false;return GE_SUCCESS;
    }
    int p_turn_begin(int& step,int seat) override {
        if(seat!=id || holder>=0)return GE_SUCCESS;
        notice(sid(2));place(leftOf(id),false);return finish(step);
    }
    int p_before_special(int&,int seat) override {if(seat==id) special=true;return GE_SUCCESS;}
    int p_turn_end(int& step,int seat) override {
        if(bishop || seat!=id || special || holder<0)return GE_SUCCESS;
        transfer(); return finish(step);
    }
    Options activeSkills() override {
        Options out;
        if(!bishop || holder<0) return out;
        if(!authority) {
            for(int card:handCards) if(getCardByID(card)->getProperty()==PROPERTY_HOLY)
                out.push_back({sid(3),{card},{},{},14});
            if(getEnergy()>0) out.push_back({sid(8),{},{},{},18});
        }
        return out;
    }
    int resolveSkill(int& step,const AnnivOption& o) override {
        notice(o.skill);
        if(o.skill==sid(8)) {pay(1);authority=true;addAction(ACTION_MAGIC,sid(8));transfer();}
        else if(o.skill==sid(3)) {after([this]{transfer();});discard(o.cards,sid(3));}
        else return GE_INVALID_ACTION;
        return finish(step);
    }
    int p_boot(int& step,int seat) override {
        if(bishop || seat!=id || holder<0) return GE_SUCCESS;
        Options opts;
        if(getHandCardNum()>0) opts.push_back({sid(3),{},{},{0},14,"传道 · 直接弃牌"});
        opts.push_back({sid(3),{},{},{1},getHandCardNum()<getHandCardMax()?17:9,"传道 · 先摸1张"});
        if(getEnergy()>0)opts.push_back({sid(7),{},{},{2},getCrossNum()<getCrossMax()&&getHandCardNum()>=5?20:0,"属灵恩赐"});
        int i=ask(sid(3),opts);if(i<0) return GE_SUCCESS;
        int mode=opts[i].args[0];
        if(mode==2) {notice(sid(7));pay(1);heal(id,1);requestCards(id,1,sid(7));}
        else {
            notice(sid(3));
            after([this]{preach();});
            if(mode)draw(id,1,sid(3));
        }
        return finish(step);
    }
    int p_timeline_2_hit(int& step,CONTEXT_TIMELINE_2_HIT* c) override {
        return bishop && c->attack.isActive && c->attack.srcID==id ? absolve(step):GE_SUCCESS;
    }
    int p_after_magic(int& step,int seat) override {return bishop && seat==id?absolve(step):GE_SUCCESS;}
    int p_hand_change(int& step,int seat) override {
        auto* change=dynamic_cast<StateHandChange*>(engine->topGameState());
        if(!change || change->direction!=CHANGE_REMOVE || change->otherArea!=DECK_DISCARD)return GE_SUCCESS;
        const auto& cards=change->cards;
        auto h=change->harm;
        // Only cards discarded by this hero's skills trigger service or gospel.
        if(holder<0 || crossNum==0 || (!bishop && seat!=id) || h.srcID!=id || h.cause/100!=roleID || cards.empty()) return GE_SUCCESS;
        int skill=sid(bishop?6:5);
        if(!confirm(skill,at(holder).getColor()==color?10:-7))return GE_SUCCESS;
        int c=cards[0],target=holder,oldMorale=teamArea->getMorale(1-color);
        if(!engine->discardPile().contains(c))return GE_SUCCESS;
        notice(skill,target);heal(id,-1);
        after([this,skill,oldMorale]{
            if(teamArea->getMorale(1-color)<oldMorale)return;
            Ids pool;for(int t:players())if(t!=id)pool.push_back(t);
            for(int t:pickTargets(skill,pool,1,true))heal(t,1);
        });
        reclaim(c,target,DECK_HAND,skill);return finish(step);
    }
private:
    const bool bishop;
    int holder=-1;
    bool special=false,oracle=false,authority=false;
    Ids confession;
    bool eligible(int seat) {
        int r=at(seat).getRoleID();
        return r!=218 && r!=219;
    }
    int leftOf(int seat) {
        PlayerEntity* p=at(seat).getPre();
        while(!eligible(p->getID())) p=p->getPre();
        return p->getID();
    }
    void transfer() {
        if(holder<0)return;
        int next=leftOf(holder);
        if(bishop) {
            if(!oracle && token[0]>=3) {
                Options strikes;
                for(int card:handCards) for(int t:players(1-color))
                    if(v_attack(card,t)==GE_SUCCESS) strikes.push_back({sid(5),{card},{t},{},12});
                int i=ask(sid(5),strikes);
                if(i>=0) {
                    oracle=true;tokens(0,-3);notice(sid(5),strikes[i].targets[0]);
                    after([this,next]{place(next,true);});
                    embeddedAttack(strikes[i].cards[0],strikes[i].targets[0]);
                    return;
                }
            }
        } else if(token[0]>=2) {
            Options opt{{sid(4),{},{},{1},getHandCardNum()<getHandCardMax()?12:1,"摸1张并展示"}};
            for(int t:players()) opt.push_back({sid(4),{},{t},{0},at(t).getColor()==color && at(t).getCrossNum()<at(t).getCrossMax()?14:0,"获得治疗"});
            int i=ask(sid(4),opt);
            if(i>=0) {
                tokens(0,-2);notice(sid(4));
                if(opt[i].args[0]==0) heal(opt[i].targets[0],1);
                else {
                    auto shown=std::make_shared<int>(-1);
                    after([this,next,shown] {
                        int card=*shown;
                        bool replaces=card>=0&&(getCardByID(card)->getType()==TYPE_MAGIC || getCardByID(card)->getProperty()==PROPERTY_HOLY);
                        if(!replaces){place(next,true);return;}
                        Ids pool;for(int t:players())if(eligible(t))pool.push_back(t);
                        auto targets=pickTargets(sid(4),pool,1,true);
                        if(!targets.empty())place(targets[0],false);
                    });
                    *shown=revealedDraw(id,sid(4));
                    return;
                }
            }
        }
        place(next,true);
    }
    void place(int target,bool transferred) {
        holder=target;
        notice(sid(2),target);
        if(transferred && std::find(confession.begin(),confession.end(),target)==confession.end()) {
            const int s=sid(bishop?7:6);
            Options opt{{s,{},{},{},at(target).getHandCardNum()+2<=at(target).getHandCardMax()?13:-4}};
            if(askAs(target,s,opt)>=0) {
                confession.push_back(target);notice(s,target);
                after([this,s,target] {
                    engine->gainTeamStones(target,0,1);
                    after([this,s]{requestCards(id,1,s,bishop);});
                    transfer();
                });
                draw(target,2,s);
            }
        }
        mass();
    }
    void mass() {
        if(!getEnergy() || holder<0) return;
        const int s=sid(bishop?9:8);
        Options opts;
        for(int card:handCards) opts.push_back({s,{card},{},{0},10,"弃置并检查基础效果"});
        for(auto be:at(holder).getBasicEffect())opts.push_back({s,{},{holder},{1,be.card},16,"收回基础效果 #"+std::to_string(be.card)});
        int i=ask(s,opts);
        if(i<0)return;
        notice(s,holder);pay(1);tokens(0,1);
        if(opts[i].args[0]==1) {
            move(holder,DECK_BASIC_EFFECT,id,DECK_HAND,{opts[i].args[1]},s);
            tokens(0,bishop?2:1);
        } else {
            int c=opts[i].cards[0],t=holder;
            after([this,c,t,s] {
                int name=getCardByID(c)->getName();
                if(name==NAME_SHIELD || name==NAME_WEAKEN || name==NAME_POISON)
                    if(at(t).checkBasicEffectByName(name)!=GE_SUCCESS || name==NAME_POISON)reclaim(c,t,DECK_BASIC_EFFECT,s);
            });discard(opts[i].cards,s);
        }
    }
    void preach() {
        int s=sid(3);auto own=chooseCards(s,id,cardsOf(id),1);
        int first=own.empty()?-1:own[0];
        after([this,s,first] {
            tokens(0,1);int t=holder;
            if(t<0)return;
            auto selected=chooseCards(s,t,cardsOf(t),1);if(selected.empty())return;
            int other=selected[0];
            after([this,s,first,other] {
                reclaim(other,id,DECK_HAND,s);
                if(first>=0 && (getCardByID(first)->getElement()==getCardByID(other)->getElement() ||
                              getCardByID(first)->getProperty()==getCardByID(other)->getProperty()))tokens(0,1);
            });
            move(t,DECK_HAND,-1,DECK_DISCARD,selected,s);
        });
        discard(own,s);
    }
    int absolve(int& step) {
        int s=sid(4);Ids pool;for(int t:players())if(t!=id)pool.push_back(t);
        auto targets=pickTargets(s,pool,1,false,true);if(targets.empty())return GE_SUCCESS;
        notice(s,targets[0]);int t=targets[0];
        auto chosen=chooseCards(s,t,cardsOf(t),1);
        after([this,s,chosen] {
            tokens(0,1);
            if(!chosen.empty() && confirm(s,getHandCardNum()<getHandCardMax()?17:0,"获得弃牌并+1治疗") && reclaim(chosen[0],id,DECK_HAND,s)) heal(id,1);
        });
        move(t,DECK_HAND,-1,DECK_DISCARD,chosen,s);return finish(step);
    }
};

class GodEater : public MiddleHero {
public:
    using MiddleHero::MiddleHero;
    void registerAttack(int seat,int target,int effective,int blade) {
        if(seat==id) strikes.push_back({seat,target,effective,blade});
    }
    void erosion(int holder,int blade,int sideSeat) {
        busy[blade-200]=true;
        after([this,blade]{busy[blade-200]=false;});
        int who=sideSeat>=0?sideSeat:holder;
        int s=sid(sideSeat<0 && holder==id?5:8);
        notice(s,who);damage(who,sideSeat>=0 || holder==id?1:3,s);
    }
    int p_boot(int& step,int seat) override {
        if(seat!=id)return GE_SUCCESS;
        auto options=bladeOptions(sid(1),false);
        int i=ask(sid(1),options);if(i<0)return GE_SUCCESS;
        notice(sid(1));give(id,options[i].args,sid(1));return finish(step);
    }
    Options activeSkills() override {
        if(!gem)return {};
        int value=3;
        for(int b:{200,201}) {
            int t=owner(b);
            if(t>=0)value+=at(t).getColor()!=color?15:-9;
        }
        return {{sid(10),{},{},{},value}};
    }
    int resolveSkill(int& step,const AnnivOption& o) override {
        if(o.skill!=sid(10))return GE_INVALID_ACTION;
        notice(sid(10));pay(1,true);engine->gainPersonalStones(id,id,0,1);
        after([this]{apocalypse();});
        damage(id,2,sid(10));return finish(step);
    }
    int p_timeline_1(int& step,CONTEXT_TIMELINE_1* c) override {
        auto it=findStrike(c->attack.srcID,c->attack.dstID,c->attack.cardID);
        if(it==strikes.rend())return GE_SUCCESS;
        int blade=it->blade,s=sid(blade==200?3:4),dst=c->attack.dstID;
        Options opts;
        for(int card:handCards)for(int t:players(1-color)) {
            if((blade==200)!=(t==dst))continue;
            if(blade==200 && !matches(card,ELEMENT_WATER) && !matches(card,ELEMENT_FIRE))continue;
            if(blade==201 && !matches(card,ELEMENT_WIND) && !matches(card,ELEMENT_THUNDER))continue;
            opts.push_back({s,{card},{t},{},at(t).getCrossNum()?22:-5});
        }
        int i=ask(s,opts);if(i<0)return GE_SUCCESS;
        auto o=opts[i];notice(s,o.targets[0]);
        after([this,t=o.targets[0]]{heal(t,-1);});
        discard(o.cards,s);return finish(step);
    }
    int p_timeline_2_hit(int& step,CONTEXT_TIMELINE_2_HIT* c) override {
        auto it=findStrike(c->attack.srcID,c->attack.dstID,c->attack.cardID);
        if(it==strikes.rend())return GE_SUCCESS;
        int b=it->blade,t=c->attack.dstID;
        strikes.erase(std::next(it).base());
        if(!confirm(sid(2),at(t).getColor()!=color?20:0,"将"+bladeName(b)+"加入攻击目标手牌"))return GE_SUCCESS;
        notice(sid(2),t);int held=owner(b);
        if(held==t)return GE_SUCCESS;
        if(held>=0)move(held,DECK_HAND,t,DECK_HAND,{b},sid(2));
        else give(t,{b},sid(2));
        return finish(step);
    }
    int p_timeline_2_miss(int&,CONTEXT_TIMELINE_2_MISS* c) override {
        auto it=findStrike(c->srcID,c->dstID,c->cardID);
        if(it!=strikes.rend())strikes.erase(std::next(it).base());
        return GE_SUCCESS;
    }
    int p_timeline_3(int& step,CONTEXT_TIMELINE_3* c) override {
        if(c->dstID!=id || c->harm.type!=HARM_MAGIC || !getEnergy())return GE_SUCCESS;
        Options opts;
        for(int n:{2,3})for(auto cost:groups(cardsOf(id),n)) {
            bool legal=false;
            for(int e=ELEMENT_WIND;e<=ELEMENT_DARKNESS;++e)
                if(std::all_of(cost.begin(),cost.end(),[&](int card){return matches(card,e);})) {legal=true;break;}
            if(legal)opts.push_back({sid(9),cost,{},{},bladeOptions(sid(9),true).empty()?-2:16-n});
        }
        int i=ask(sid(9),opts);if(i<0)return GE_SUCCESS;
        notice(sid(9));pay(1);
        after([this] {
            auto available=bladeOptions(sid(9),true);
            int i=ask(sid(9),available);if(i<0)return;
            after([this]{
                auto t=pickTargets(sid(9),players(),1,false);
                if(!t.empty())damage(t[0],1,sid(9));
            });
            give(id,available[i].args,sid(9));
        });
        discard(opts[i].cards,sid(9));return finish(step);
    }
private:
    static constexpr int offBoard=0;
    struct Strike {int src,target,effective,blade;};
    std::vector<Strike> strikes;
    bool busy[2]={};
    std::vector<Strike>::reverse_iterator findStrike(int src,int target,int effective) {
        return std::find_if(strikes.rbegin(),strikes.rend(),[&](const Strike& s){return s.src==src && s.target==target && s.effective==effective;});
    }
    int owner(int blade) {
        for(int t:players())if(at(t).checkOneHandCard(blade)==GE_SUCCESS)return t;
        return -1;
    }
    bool matches(int c,int element) {
        if(c==200)return element==ELEMENT_WATER || element==ELEMENT_FIRE;
        if(c==201)return element==ELEMENT_WIND || element==ELEMENT_THUNDER;
        return getCardByID(c)->getElement()==element;
    }
    std::string bladeName(int b) {return b==200?"魔刃":"异刃";}
    Options bladeOptions(int s,bool both) {
        Options opts;Ids available;
        for(int b:{200,201})if(!busy[b-200] && owner(b)<0) {
            available.push_back(b);opts.push_back({s,{},{},{b},17,bladeName(b)});
        }
        if(both && available.size()==2)opts.push_back({s,{},{},available,getHandCardNum()+2<=getHandCardMax()?22:10,"魔刃和异刃"});
        return opts;
    }
    void give(int t,const Ids& blades,int s) {
        for(int b:blades)busy[b-200]=true;
        after([this,blades]{for(int b:blades)busy[b-200]=false;});
        engine->pushGameState(new StateHandChange(t,CHANGE_ADD,blades.size(),blades,effect(blades.size(),s),offBoard));
    }
    void apocalypse() {
        int s=sid(10);
        std::vector<std::pair<int,int>> removed;
        for(int b:{200,201}){int t=owner(b);if(t>=0)removed.emplace_back(t,b);}
        if(removed.size()==2)after([this,s] {
            auto targets=pickTargets(s,players(1-color),1,false);
            if(!targets.empty())damage(targets[0],2,s);
        });
        for(auto it=removed.rbegin();it!=removed.rend();++it)
            after([this,t=it->first,s]{damage(t,3,s);});
        for(auto it=removed.rbegin();it!=removed.rend();++it)
            engine->pushGameState(new StateHandChange(it->first,CHANGE_REMOVE,1,{it->second},effect(1,s),offBoard));
    }
};

class MysticScholar : public MiddleHero {
public:
    MysticScholar(GameGrail* g,int seat,int r,int team):MiddleHero(g,seat,r,team) {
        coverCardsMax=3;tokenMax[0]=4;
    }
    int v_missile(int card,int target,bool real=true) override {
        return PlayerEntity::v_missile(card,target,real && checkOneCoverCard(card)!=GE_SUCCESS);
    }
    Options activeSkills() override {
        auto out=truthOptions();
        for(int n:{1,2})for(auto selected:groups(cardsOf(id),n))
            out.push_back({sid(1),selected,{},{},getCoverCardNum()<2?15+n:3});
        return out;
    }
    int resolveSkill(int& step,const AnnivOption& o) override {
        if(o.skill==sid(3)) {speak(o);return finish(step);}
        if(o.skill!=sid(1))return GE_INVALID_ACTION;
        notice(sid(1));
        after([this] {
            Ids options;
            for(int c:handCards)for(int cover:coverCards)
                if(getCardByID(c)->getElement()==getCardByID(cover)->getElement()){options.push_back(c);break;}
            auto cost=chooseCards(sid(1),id,options,1,true);
            if(!cost.empty()){after([this]{tokens(0,1);});discard(cost,sid(1));}
        });
        after([this]{draw(id,1,sid(1));});
        move(id,DECK_HAND,id,DECK_COVER,o.cards,sid(1));return finish(step);
    }
    int p_before_turn_begin(int& step,int seat) override {
        fairyUsed=false;fairyCard=-1;
        if(seat!=id || token[0]<3)return GE_SUCCESS;
        auto targets=pickTargets(sid(4),players(),2,false,true);if(targets.empty())return GE_SUCCESS;
        notice(sid(4));tokens(0,-3);
        for(auto it=targets.rbegin();it!=targets.rend();++it)after([this,t=*it] {
            auto chosen=chooseCards(sid(4),t,cardsOf(t),1);
            if(chosen.empty())return;
            after([this,chosen]{reclaim(chosen[0],id,DECK_COVER,sid(4));});
            move(t,DECK_HAND,-1,DECK_DISCARD,chosen,sid(4));
        });
        return finish(step);
    }
    int p_timeline_2_hit(int& step,CONTEXT_TIMELINE_2_HIT* c) override {
        if(!c->attack.isActive)return GE_SUCCESS;
        if(c->attack.srcID==id && fairyCard==c->attack.cardID) {tokens(0,2);fairyCard=-1;}
        if(c->attack.dstID!=id || !getCoverCardNum())return GE_SUCCESS;
        auto removed=chooseCards(sid(2),id,covers(),1);if(removed.empty())return GE_SUCCESS;
        notice(sid(2));
        after([this] {
            if(!token[0])return;
            tokens(0,-1);
            auto fresh=chooseCards(sid(2),id,cardsOf(id),1);
            move(id,DECK_HAND,id,DECK_COVER,fresh,sid(2));
        });
        move(id,DECK_COVER,-1,DECK_DISCARD,removed,sid(2));return finish(step);
    }
private:
    bool fairyUsed=false;
    int fairyCard=-1;
    Options truthOptions() {
        Options out;
        for(int c:coverCards) {
            CardEntity* card=getCardByID(c);
            if(card->getElement()==ELEMENT_LIGHT)continue;
            int name=card->getName();
            for(int t:players()) {
                bool enemy=at(t).getColor()!=color;
                bool valid=false;
                if(card->getType()==TYPE_ATTACK) valid=PlayerEntity::v_attack(c,t,false)==GE_SUCCESS;
                else if(name==NAME_MISSILE)valid=v_missile(c,t,false)==GE_SUCCESS;
                else if(at(t).getRoleID()!=227) {
                    if(name==NAME_POISON)valid=true;
                    if(name==NAME_SHIELD)valid=at(t).checkBasicEffectByName(NAME_SHIELD)!=GE_SUCCESS &&
                        at(t).checkBasicEffectByName(TIAN_SHI_ZHI_QIANG)!=GE_SUCCESS;
                    if(name==NAME_WEAKEN)valid=at(t).checkBasicEffectByName(NAME_WEAKEN)!=GE_SUCCESS;
                }
                if(valid)out.push_back({sid(3),{c},{t},{},(name==NAME_SHIELD?!enemy:enemy)?25:-8});
            }
        }
        return out;
    }
    void speak(const AnnivOption& o) {
        int c=o.cards[0],t=o.targets[0];auto* card=getCardByID(c);notice(sid(3),t);
        after([this,c] {
            after([this]{followTruth(true);});
            auto* card=getCardByID(c);
            if(card->getProperty()!=PROPERTY_CAST && card->getType()!=TYPE_MAGIC) {
                if(!token[0] || !confirm(sid(3),16,"移除1秘术并造成伤害"))return;
                tokens(0,-1);
            }
            auto targets=pickTargets(sid(3),players(1-color),1,false);
            if(!targets.empty())damage(targets[0],1,sid(3));
        });
        if(card->getType()==TYPE_ATTACK)embeddedAttack(c,t);
        else {
            engine->pushGameState(new EndEmbeddedAction(id,false));
            if(card->getName()==NAME_MISSILE)engine->pushGameState(StateMissiled::create(engine,c,t,id));
            engine->setStateUseCard(c,t,id,card->getName()!=NAME_MISSILE);
            engine->pushGameState(new StateBeforeMagic(id));
        }
    }
    void followTruth(bool maySuppress) {
        Options choices;
        if(!fairyUsed)for(int c:handCards)for(int t:players(1-color))
            if(v_attack(c,t)==GE_SUCCESS)choices.push_back({sid(5),{c},{t},{},27,"妖精秘术·立即攻击"});
        if(maySuppress && getEnergy())for(int t:players())
            choices.push_back({sid(6),{},{t},{},at(t).getColor()!=color?23:-6,"真言压制"});
        int i=ask(sid(maySuppress?6:5),choices);if(i<0)return;
        auto o=choices[i];int t=o.targets[0];notice(o.skill,t);
        if(o.skill==sid(5)) {
            fairyUsed=true;fairyCard=o.cards[0];
            after([this]{fairyCard=-1;});embeddedAttack(fairyCard,t);
        } else {
            pay(1);
            after([this] {
                auto opts=truthOptions();int i=ask(sid(3),opts);
                after([this]{followTruth(false);});
                if(i>=0)speak(opts[i]);
            });
            damage(t,1,sid(6));
        }
    }
};

class HeadMaid : public MiddleHero {
public:
    HeadMaid(GameGrail* g,int seat,int r,int team):MiddleHero(g,seat,r,team) {
        coverCardsMax=3; tokenMax[0]=4;
    }
    std::vector<std::string> markersFor(int seat) const override {
        return seat==hole?std::vector<std::string>{"风穴"}:std::vector<std::string>{};
    }
    int p_before_turn_begin(int&,int) override { swift=false;return GE_SUCCESS; }
    int p_boot(int& step,int seat) override {
        if(seat!=id)return GE_SUCCESS;
        Options opt;
        if(token[0]>0) for(int t:players(1-color))
            opt.push_back({sid(1),{},{t},{},t==hole?7:18,"放置风穴"});
        if(gem>0) for(auto c:groups(cardsOf(id),2))
            opt.push_back({sid(9),c,{},{},getCoverCardNum()<2?16:2,"真·摹影"});
        int i=ask(sid(1),opt); if(i<0)return GE_SUCCESS;
        auto o=opt[i];
        if(o.skill==sid(1)) {hole=o.targets[0];notice(o.skill,hole);tokens(0,-1);requestCards(hole,1,o.skill);}
        else {notice(o.skill);pay(1,true);move(id,DECK_HAND,id,DECK_COVER,o.cards,o.skill,false);}
        return finish(step);
    }
    int p_turn_begin(int& step,int seat) override {
        if(seat!=hole || !token[0])return GE_SUCCESS;
        Options choices;
        for(int n=1;n<=3 && n<=token[0];++n)
            choices.push_back({sid(4),{},{seat},{n},10+n+(n>at(seat).getHandCardNum()?18:0),"移除"+std::to_string(n)+"丝"});
        int i=ask(sid(4),choices);if(i<0)return GE_SUCCESS;
        int n=choices[i].args[0];notice(sid(4),seat);tokens(0,-n);
        auto selected=chooseCards(sid(4),seat,cardsOf(seat),std::min(n,at(seat).getHandCardNum()));
        after([this,seat,n,selected] {
            if(selected.size()<static_cast<size_t>(n))
                after([this,seat]{engine->setStateStartLoseMorale(1,seat,effect(1,sid(4)));});
            Ids available;for(int c:selected)if(engine->discardPile().contains(c))available.push_back(c);
            auto kept=chooseCards(sid(4),id,available,1);
            if(!kept.empty())reclaim(kept[0],id,DECK_COVER,sid(4),false);
        });
        move(seat,DECK_HAND,-1,DECK_DISCARD,selected,sid(4),false);
        return finish(step);
    }
    int p_timeline_1(int&,CONTEXT_TIMELINE_1* c) override {
        if(swift && c->attack.isActive && c->attack.srcID==id && c->hitRate==RATE_NORMAL)c->hitRate=RATE_NOREATTACK;
        return GE_SUCCESS;
    }
    int p_timeline_2_hit(int& step,CONTEXT_TIMELINE_2_HIT* c) override {
        if(!c->attack.isActive || !engine->discardPile().contains(c->attack.cardID))return GE_SUCCESS;
        int source=c->attack.srcID;
        if(source==hole) {notice(sid(7),hole);reclaim(c->attack.cardID,id,DECK_COVER,sid(7),false);return finish(step);}
        if(source==id && !swift && confirm(sid(2),getCoverCardNum()<3?18:3)) {
            notice(sid(2));reclaim(c->attack.cardID,id,DECK_COVER,sid(2),false);return finish(step);
        }
        return GE_SUCCESS;
    }
    int p_timeline_2_miss(int& step,CONTEXT_TIMELINE_2_MISS* c) override {
        if(c->srcID!=id || !c->isActive || swift || !getCoverCardNum())return GE_SUCCESS;
        auto cards=chooseCards(sid(3),id,covers(),1,true);if(cards.empty())return GE_SUCCESS;
        notice(sid(3));swift=true;addAction(ACTION_ATTACK,sid(3));
        move(id,DECK_COVER,-1,DECK_DISCARD,cards,sid(3),false);return finish(step);
    }
    int p_after_attack(int&,int source) override {
        if(source==hole){notice(sid(7),source);tokens(0,1);} return GE_SUCCESS;
    }
    int p_after_special(int& step,int source) override {
        if(source==id || !confirm(sid(6),20))return GE_SUCCESS;
        notice(sid(6));tokens(0,1);
        if(!tap || token[0]<3)return GE_SUCCESS;
        Options opts;
        for(int t:players())if(t!=id) {
            bool enemy=at(t).getColor()!=color;
            opts.push_back({sid(6),{},{t},{},enemy?22:1,enemy?"造成2点法术伤害":"弃1张手牌"});
        }
        int i=ask(sid(6),opts);if(i<0)return GE_SUCCESS;
        int t=opts[i].targets[0];tokens(0,-3);setTap(false);
        if(at(t).getColor()==color)requestCards(t,1,sid(6));else damage(t,2,sid(6));
        return finish(step);
    }
    int p_turn_end(int& step,int seat) override {
        if(seat==hole) {
            int s=sid(8);
            if(askAs(seat,s,{{s,{},{},{},at(seat).getHandCardNum()+2<=at(seat).getHandCardMax()?20:-5}})<0)return GE_SUCCESS;
            notice(s,seat);
            after([this,seat,s] {
                auto removed=chooseCards(s,seat,cardsOf(seat),std::min(2,at(seat).getHandCardNum()));
                after([this,s,removed] {
                    hole=-1;
                    for(auto it=removed.rbegin();it!=removed.rend();++it)reclaim(*it,id,DECK_COVER,s,false);
                });
                move(seat,DECK_HAND,-1,DECK_DISCARD,removed,s,false);
            });
            draw(seat,at(seat).getHandCardMax()-at(seat).getHandCardNum(),s);return finish(step);
        }
        if(seat!=id || getCoverCardNum()<2)return GE_SUCCESS;
        int s=sid(5);auto removed=chooseCards(s,id,covers(),2,true);if(removed.empty())return GE_SUCCESS;
        notice(s);
        after([this,removed,s] {
            tokens(0,1);
            if(getCardByID(removed[0])->getElement()!=getCardByID(removed[1])->getElement())return;
            Options opts;
            for(int c:removed) if(engine->discardPile().contains(c))
                for(int t:players())opts.push_back({s,{c},{t},{},at(t).getColor()==color?15:-1});
            int i=ask(s,opts,false);if(i<0)return;
            after([this]{setTap(true);});
            reclaim(opts[i].cards[0],opts[i].targets[0],DECK_HAND,s);
        });
        move(id,DECK_COVER,-1,DECK_DISCARD,removed,s);return finish(step);
    }
private:
    int hole=-1;
    bool swift=false;
};

class Tainted : public MiddleHero {
public:
    Tainted(GameGrail* g,int seat,int r,int team):MiddleHero(g,seat,r,team) {
        crystal=1; crossMax=0; tokenMax[0]=2;
    }
    bool blocksHeal(int target) override {return target==id;}
    int v_block(int card) override {
        return tapped()?GE_INVALID_ACTION:PlayerEntity::v_block(card);
    }
    int p_before_turn_begin(int&,int) override {surged=false;return GE_SUCCESS;}
    int p_turn_begin(int& step,int seat) override {
        return seat==id ? rage(step) : GE_SUCCESS;
    }
    int p_timeline_6_drawn(int& step,CONTEXT_TIMELINE_6_DRAWN* c) override {
        return c->dstID==id && c->harm.point>0 ? rage(step) : GE_SUCCESS;
    }
    int p_after_attack(int&,int seat) override {return surge(seat);}
    int p_after_magic(int&,int seat) override {return surge(seat);}
    int p_timeline_3(int&,CONTEXT_TIMELINE_3* c) override {
        if(c->harm.srcID==id) {
            if(at(c->dstID).getCrossNum()>0) {notice(sid(1),c->dstID); ++c->harm.point;}
            if(tap) {
                notice(sid(3),c->dstID); ++c->harm.point;
                if(token[0]>0 && confirm(sid(5),at(c->dstID).getColor()!=color?25:-12)) {
                    notice(sid(5),c->dstID);
                    tokens(0,-1); ++c->harm.point;
                    // Separate from the printed cause, so follow-up effects retain their source.
                    unhealable.push_back({c->dstID,c->harm.cause});
                }
            }
        }
        if(c->dstID==id && tap && token[0]>0) {
            notice(sid(4)); tokens(0,-1);
            c->harm.point=std::min(c->harm.point+1,4);
        }
        return GE_SUCCESS;
    }
    int p_timeline_4(int&,CONTEXT_TIMELINE_4* c) override {
        if(c->harm.srcID!=id) return GE_SUCCESS;
        auto marker=std::make_pair(c->dstID,c->harm.cause);
        auto it=std::find(unhealable.rbegin(),unhealable.rend(),marker);
        if(it!=unhealable.rend()) {
            c->crossAvailable=0;
            unhealable.erase(std::next(it).base());
        }
        return GE_SUCCESS;
    }
    int p_turn_end(int&,int seat) override {
        if(seat==id && tap && token[0]==0) {
            notice(sid(3)); setTap(false);
            if(crystal>0) { setCrystal(crystal-1);setGem(gem+1); }
        }
        return GE_SUCCESS;
    }
    int p_boot(int& step,int seat) override {
        if(seat!=id || gem==0) return GE_SUCCESS;
        Options opts;
        for(int form:{0,1}) for(int draws:{0,1}) for(int n=0;n<=2;++n)
            opts.push_back({sid(6),{},{},{form,draws,n},(form?6:0)+(draws==(getHandCardNum()<=3)?6:0)+(form?n*2:0)-3,
                            std::string(form?"狂戾 · ":"普通 · ")+(draws?"摸2 · ":"弃2 · ")+"戾气"+std::to_string(n)});
        int i=ask(sid(6),opts); if(i<0) return GE_SUCCESS;
        auto a=opts[i].args; notice(sid(6));pay(1,true);setTap(a[0]!=0);tokens(0,a[2]-token[0]);
        if(a[1]) draw(id,2,sid(6)); else requestCards(id,2,sid(6));
        return finish(step);
    }
private:
    bool surged=false;
    std::vector<std::pair<int,int>> unhealable;
    int surge(int seat) {
        if(seat==id && !tap && token[0]<2 && !surged && confirm(sid(2),19)) {
            surged=true;notice(sid(2));tokens(0,1);addAction(ACTION_ATTACK,sid(2));
        }
        return GE_SUCCESS;
    }
    int rage(int& step) {
        if(tap || token[0]<2) return GE_SUCCESS;
        if(step==STEP_INIT) {
            notice(sid(3));requestCards(id,1,sid(3));
            step=1;return GE_URGENT;
        }
        auto targets=pickTargets(sid(3),players(),1,false);
        if(!targets.empty()) heal(targets[0],-2);
        setTap(true);
        return GE_SUCCESS;
    }
};
}

PlayerEntity* createAnnivMiddle(GameGrail* game,int seat,int role,int color) {
    if(role==215) return new SwordWitch(game,seat,role,color);
    if(role==210) return new NobleLady(game,seat,role,color);
    if(role==217) return new Tainted(game,seat,role,color);
    if(role==211) return new FirstBow(game,seat,role,color);
    if(role==216) return new BarrierKeeper(game,seat,role,color);
    if(role==214) return new HeadMaid(game,seat,role,color);
    if(role==213) return new MysticScholar(game,seat,role,color);
    if(role==212) return new GodEater(game,seat,role,color);
    if(role==218 || role==219) return new Clergy(game,seat,role,color);
    return nullptr;
}

void annivBladeAttack(GameGrail* game,int seat,int target,int effectiveCard,int blade) {
    if(blade!=200 && blade!=201)return;
    if(auto* god=dynamic_cast<GodEater*>(game->getPlayerEntity(seat)))
        god->registerAttack(seat,target,effectiveCard,blade);
}

void annivBladeLeaves(GameGrail* game,int holder,int blade,int sideSeat) {
    if(blade!=200 && blade!=201)return;
    for(int t=0;t<game->getGameMaxPlayers();++t)
        if(auto* god=dynamic_cast<GodEater*>(game->getPlayerEntity(t))) {god->erosion(holder,blade,sideSeat);return;}
}
