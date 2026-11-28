#include "AnnivExtras.h"
#include <algorithm>
#include <functional>
#include <memory>

namespace {
using Options=std::vector<AnnivOption>;
using Ids=std::vector<int>;
class Continuation final:public GrailState{
    std::function<void()> fn;
public:
    explicit Continuation(std::function<void()> callback):GrailState(STATE_IDLE),fn(std::move(callback)){}
    int handle(GameGrail* game)override{auto callback=std::move(fn);game->popGameState();callback();return GE_SUCCESS;}
};
class Extra:public AnniversaryHero{
public:
    using AnniversaryHero::AnniversaryHero;
protected:
    PlayerEntity& at(int t){return *engine->getPlayerEntity(t);}
    void after(std::function<void()> fn){engine->pushGameState(new Continuation(std::move(fn)));}
    void drop(int t,int skill){
        if(at(t).getHandCardNum())engine->pushGameState(new StateRequestHand(t,{HARM_NONE,1,id,skill},-1,DECK_DISCARD,false));
    }
    void move(int from,int source,int to,int dest,int c,int skill,bool visible){
        if(dest==DECK_HAND)engine->setStateMoveOneCardToHand(from,source,to,dest,c,{HARM_NONE,1,id,skill},visible);
        else engine->setStateMoveOneCardNotToHand(from,source,to,dest,c,id,skill,visible);
    }
    Ids order(const Ids& targets){
        Ids result;auto* p=this->getPost();
        for(size_t i=0;i<(size_t)engine->getGameMaxPlayers();++i,p=p->getPost())
            if(std::find(targets.begin(),targets.end(),p->getID())!=targets.end())result.push_back(p->getID());
        return result;
    }
    bool hasRole(int role){for(int t:players())if(at(t).getRoleID()==role)return true;return false;}
    void show(int owner,const Ids& cards){
        CardMsg msg;Coder::showCardNotice(owner,cards.size(),cards,msg);engine->sendMessage(-1,MSG_CARD,msg);
    }
};

class Trickster final:public Extra {
    bool raised=false,extra=false;
    int resume=-1;
    int trap(int t){
        int card=-1;at(t).checkBasicEffectByName(EFFECT_TRICKY,&card);return card;
    }
    Ids holders(){
        Ids result;for(int t:players())if(trap(t)>=0)result.push_back(t);return order(result);
    }
    Ids openTargets(){
        Ids result;for(int t:players())if(at(t).getRoleID()!=227 && trap(t)<0)result.push_back(t);
        return result;
    }
    Options matchCost(int seat,int skill,int hidden){
        static const char* elements[]={"","风","水","火","地","雷","光","暗"};
        int element=getCardByID(hidden)->getElement();
        std::string label=std::string("弃一张")+elements[element]+"系牌";
        Options opts;for(int c:at(seat).getHandCards())if(getCardByID(c)->getElement()==element)
            opts.push_back({skill,{c},{},{},28,label});
        return opts;
    }
    void placeFromHand(){
        auto targets=openTargets();Options opts;int skill=sid(6);
        for(int t:targets)for(int c:handCards)opts.push_back({skill,{c},{t},{},handCards.size()>2?10:-5,"放置 Tricky"});
        int i=ask(skill,opts);if(i<0)return;
        after([=]{placeFromHand();});
        move(id,DECK_HAND,opts[i].targets[0],DECK_BASIC_EFFECT,opts[i].cards[0],skill,false);
    }
    void payout(int allies,int enemies){
        int skill=sid(5);
        if(allies>enemies){
            Options opts{{skill,{},{},{0},20,"自己和团队各获得一颗水晶"}};
            if(!handCards.empty())opts.push_back({skill,{},{},{1},getHandCardNum()>3?26:4,"弃一张牌并获得额外回合"});
            int i=ask(skill,opts,false);
            if(i==1){extra=true;drop(id,skill);}
            else {engine->gainTeamStones(id,0,1);engine->gainPersonalStones(id,id,0,1);}
        }else if(enemies>allies){
            teamArea->setGem(1-color,teamArea->getGem(1-color)+1);
        }
    }
    void resolveTreat(const Ids& seats,unsigned which,int allies,int enemies){
        int skill=sid(5);
        if(which>=seats.size()){
            after([=]{payout(allies,enemies);});
            for(auto t=seats.rbegin();t!=seats.rend();++t)if(trap(*t)>=0)
                move(*t,DECK_BASIC_EFFECT,-1,DECK_DISCARD,trap(*t),skill,true);
            return;
        }
        int t=seats[which],c=trap(t);
        if(c<0){resolveTreat(seats,which+1,allies,enemies);return;}
        auto opts=matchCost(t,skill,c);
        int i=askAs(t,skill,opts);
        if(i>=0){if(at(t).getColor()==color)++allies;else ++enemies;}
        after([=]{resolveTreat(seats,which+1,allies,enemies);});
        if(i>=0)move(t,DECK_HAND,-1,DECK_DISCARD,opts[i].cards[0],skill,true);
        else damage(t,2,skill);
    }
public:
    using Extra::Extra;
    std::vector<std::string> markersFor(int t)const override{
        return engine->getPlayerEntity(t)->checkBasicEffectByName(EFFECT_TRICKY)==GE_SUCCESS?
            std::vector<std::string>{"Tricky（盖放）"}:std::vector<std::string>{};
    }
    int next(int normal){
        if(extra){extra=false;if(resume<0)resume=normal;return id;}
        if(resume>=0 && engine->getCurrentPlayerID()==id){int seat=resume;resume=-1;return seat;}
        return normal;
    }
    Options activeSkills()override{
        Options out;
        for(int c:handCards){
            for(int t:players())if(at(t).getRoleID()!=227){
                if(getCardByID(c)->checkSpeciality(TIAN_SHI_ZHI_QIANG) && v_shield(c,&at(t))==GE_SUCCESS)
                    out.push_back({sid(1),{c},{t},{},at(t).getColor()==color?26:-30,"作为圣盾"});
                if(getCardByID(c)->getName()!=NAME_SHIELD)continue;
                int shield=-1;
                if(at(t).checkBasicEffectByName(NAME_SHIELD,&shield)!=GE_SUCCESS)
                    at(t).checkBasicEffectByName(TIAN_SHI_ZHI_QIANG,&shield);
                for(auto e:at(t).getBasicEffect())if(shield<0 || e.card==shield){
                    std::string label=e.asName==EFFECT_TRICKY?"交换 Tricky":"交换基础效果 #"+std::to_string(e.card);
                    out.push_back({sid(2),{c},{t},{e.card},at(t).getColor()==color && shield<0?28:4,label});
                }
            }
            if(getEnergy()>0)out.push_back({sid(6),{c},{},{},holders().size()>=3?31:2,"Surprise!"});
        }
        return out;
    }
    int resolveSkill(int& step,const AnnivOption& o)override{
        int skill=o.skill,c=o.cards[0];notice(skill,o.targets.empty()?-1:o.targets[0]);
        if(skill==sid(6)){
            pay(1);if(!raised){raised=true;addHandCardsRange(5);}
            after([=]{placeFromHand();});
            auto ts=holders();for(auto t=ts.rbegin();t!=ts.rend();++t)move(*t,DECK_BASIC_EFFECT,id,DECK_HAND,trap(*t),skill,false);
            discard({c},skill);
        }else{
            int t=o.targets[0];
            if(skill==sid(2)){
                after([=]{drop(id,skill);});
                // Take the replaced card after the shield has left our hand.
                move(t,DECK_BASIC_EFFECT,id,DECK_HAND,o.args[0],skill,false);
            }
            move(id,DECK_HAND,t,DECK_BASIC_EFFECT,c,skill,true);
        }
        step=STEP_DONE;return GE_URGENT;
    }
    int p_after_magic(int& step,int current)override{
        if(current!=id)return GE_SUCCESS;
        auto ts=openTargets();Options opts;int skill=sid(3);
        auto score=[&](int t){return at(t).getColor()!=color?20:6;};
        for(size_t a=0;a<ts.size();++a){
            opts.push_back({skill,{},{ts[a]},{},score(ts[a]),"盖放一张 Tricky"});
            for(size_t b=a+1;b<ts.size();++b)
                opts.push_back({skill,{},{ts[a],ts[b]},{},score(ts[a])+score(ts[b]),"各盖放一张 Tricky"});
        }
        int i=ask(skill,opts,false);if(i<0)return GE_SUCCESS;
        notice(skill);
        for(auto t=opts[i].targets.rbegin();t!=opts[i].targets.rend();++t)
            engine->setStateMoveCardsNotToHand(-1,DECK_PILE,*t,DECK_BASIC_EFFECT,1,{},id,skill,false);
        step=STEP_DONE;return GE_URGENT;
    }
    int p_timeline_2_miss(int& step,CONTEXT_TIMELINE_2_MISS* c)override{
        if(c->srcID!=id || !c->isActive)return GE_SUCCESS;
        int skill=sid(4);Options opts;
        for(int t:holders())opts.push_back({skill,{},{t},{},at(t).getColor()==color?-5:22,"查看该角色的 Tricky"});
        int i=ask(skill,opts);if(i<0)return GE_SUCCESS;int t=opts[i].targets[0],card=trap(t);notice(skill,t);
        CardMsg view;Coder::showCardNotice(id,1,card,view);engine->sendMessage(id,MSG_CARD,view);
        auto costs=matchCost(id,skill,card);i=ask(skill,costs);if(i<0)return GE_SUCCESS;
        damage(t,2,skill);discard(costs[i].cards,skill);show(t,{card});
        move(t,DECK_BASIC_EFFECT,-1,DECK_DISCARD,card,skill,true);
        step=STEP_DONE;return GE_URGENT;
    }
    int p_turn_end(int& step,int current)override{
        if(current!=id)return GE_SUCCESS;
        auto ts=holders();
        if(ts.size()>4){
            int skill=sid(5);Ids cards;for(int t:ts)cards.push_back(trap(t));notice(skill);show(id,cards);
            resolveTreat(ts,0,0,0);step=STEP_DONE;return GE_URGENT;
        }
        return GE_SUCCESS;
    }
    int p_after_turn_end(int& step,int current)override{
        if(current!=id || !raised)return GE_SUCCESS;
        raised=false;addHandCardsRange(-5);
        int result=engine->setStateHandOverLoad(id,{HARM_NONE,0,id,sid(6)});
        if(result==GE_URGENT)step=STEP_DONE;
        return result;
    }
};

class SpiritTide final:public Extra{
    bool bell=false;
    void tide(int n){setToken(0,n);GameInfo g;Coder::tokenNotice(id,0,token[0],g);engine->sendMessage(-1,MSG_GAME,g);}
    int swift(int t){
        if(hasRole(16) || engine->effectsSuppressed(t))return GE_SUCCESS;
        if(at(t).checkBasicEffectByName(XUN_JIE_CI_FU)==GE_SUCCESS && !at(t).containsAction(XUN_JIE_CI_FU) && at(t).getHandCardNum())
            at(t).addAction(ACTION_ATTACK,XUN_JIE_CI_FU);
        return GE_SUCCESS;
    }
public:
    SpiritTide(GameGrail* g,int seat,int role,int color):Extra(g,seat,role,color){tokenMax[0]=4;}
    Options activeSkills()override{
        Options opts;if(!getEnergy())return opts;
        for(int c:handCards)for(int sub:{FENG_ZHI_FENG_YIN,SHUI_ZHI_FENG_YIN,HUO_ZHI_FENG_YIN,DI_ZHI_FENG_YIN,LEI_ZHI_FENG_YIN,XUN_JIE_CI_FU,WEI_LI_CI_FU}){
            if(!getCardByID(c)->checkSpeciality(sub))continue;
            bool bless=sub==WEI_LI_CI_FU || sub==XUN_JIE_CI_FU;
            for(int t:players(bless?color:1-color))if(t!=id && at(t).getRoleID()!=227 && at(t).checkBasicEffectByName(sub)!=GE_SUCCESS)
                opts.push_back({sid(6),{c},{t},{sub},31,bless?"使用赐福":"使用封印"});
        }
        return opts;
    }
    int resolveSkill(int& step,const AnnivOption& o)override{
        int t=o.targets[0];notice(o.skill,t);notice(o.args[0],t);pay(1);
        after([=]{drop(id,sid(6));});move(id,DECK_HAND,t,DECK_BASIC_EFFECT,o.cards[0],o.args[0],true);
        step=STEP_DONE;return GE_URGENT;
    }
    int p_basic_effect_change(int& step,int t,int card,int source,int cause)override{
        bool added=at(t).checkBasicEffectByCard(card)==GE_SUCCESS;
        if(!added && (cause==CAUSE_DEFAULT || (cause>=FENG_ZHI_FENG_YIN && cause<=LEI_ZHI_FENG_YIN) ||
                      cause==XUN_JIE_CI_FU || cause==WEI_LI_CI_FU)){
            notice(sid(4),t);tide(token[0]+1);
        }
        if(!added || source!=id)return GE_SUCCESS;
        Options opts;for(int enemy:players(1-color))opts.push_back({sid(2),{},{enemy},{},20+at(enemy).getHandCardNum(),"造成一点法术伤害"});
        int i=ask(sid(2),opts);if(i<0)return GE_SUCCESS;
        int enemy=opts[i].targets[0];notice(sid(2),enemy);damage(enemy,1,sid(2));step=STEP_DONE;return GE_URGENT;
    }
    int p_before_turn_begin(int&,int t)override{if(t==id)bell=false;return GE_SUCCESS;}
    int p_true_lose_morale(int& step,CONTEXT_LOSE_MORALE* c)override{
        if(bell || engine->getCurrentPlayerID()!=id || c->howMany<=0 || c->harm.type==HARM_NONE || c->harm.srcID!=id || at(c->dstID).getColor()==color)return GE_SUCCESS;
        int skill=sid(3);if(ask(skill,{{skill,{},{},{},30,"对其余对手造成伤害"}})<0)return GE_SUCCESS;
        bell=true;notice(skill);auto ts=order(players(1-color));
        for(auto t=ts.rbegin();t!=ts.rend();++t)if(*t!=c->dstID)damage(*t,1,skill);
        step=STEP_DONE;return GE_URGENT;
    }
    int p_after_attack(int&,int t)override{return swift(t);}
    int p_after_magic(int&,int t)override{return swift(t);}
    int p_timeline_2_hit(int& step,CONTEXT_TIMELINE_2_HIT* c)override{
        if(hasRole(16) || engine->effectsSuppressed(c->attack.srcID))return GE_SUCCESS;
        int t=c->attack.srcID,card=-1;
        if(at(t).checkBasicEffectByName(WEI_LI_CI_FU,&card)!=GE_SUCCESS)return GE_SUCCESS;
        if(askAs(t,WEI_LI_CI_FU,{{WEI_LI_CI_FU,{},{},{},34,"移除赐福，攻击伤害 +2"}})<0)return GE_SUCCESS;
        notice(WEI_LI_CI_FU,t);c->harm.point+=2;move(t,DECK_BASIC_EFFECT,-1,DECK_DISCARD,card,WEI_LI_CI_FU,true);
        step=STEP_DONE;return GE_URGENT;
    }
    int p_show_hand(int& step,int t,int,std::vector<int> cards,HARM)override{
        if(hasRole(4) || engine->effectsSuppressed(t))return GE_SUCCESS;
        bool fired=false;
        for(auto e:at(t).getPrintedBasicEffects())for(int skill=FENG_ZHI_FENG_YIN;skill<=LEI_ZHI_FENG_YIN;++skill){
            if(e.srcUser!=id || !getCardByID(e.card)->checkSpeciality(skill))continue;
            if(std::none_of(cards.begin(),cards.end(),[&](int c){return at(t).getCardElement(c)==getCardByID(e.card)->getElement();}))continue;
            damage(t,3,skill);move(t,DECK_BASIC_EFFECT,-1,DECK_DISCARD,e.card,skill,true);fired=true;
        }
        if(fired){step=STEP_DONE;return GE_URGENT;}
        return GE_SUCCESS;
    }
    int p_turn_end(int& step,int current)override{
        if(current!=id || token[0]<4)return GE_SUCCESS;
        int skill=sid(5);notice(skill);tide(0);Options opts;auto seats=players();
        for(unsigned a=0;a<seats.size();++a)for(unsigned b=a+1;b<seats.size();++b)
            for(unsigned c=b+1;c<seats.size();++c)for(unsigned d=c+1;d<seats.size();++d){
                Ids ts{seats[a],seats[b],seats[c],seats[d]};int score=0;
                for(int t:ts)score+=(at(t).getColor()==color?-1:1)*(10+at(t).getHandCardNum()+int(at(t).getBasicEffect().size())*5);
                opts.push_back({skill,{},ts,{},score,"对四名角色造成法术伤害"});
            }
        int i=ask(skill,opts,false);if(i<0)return GE_SUCCESS;
        auto ts=order(opts[i].targets);
        for(auto t=ts.rbegin();t!=ts.rend();++t){int seat=*t;after([=]{damage(seat,1+at(seat).getBasicEffect().size(),skill);});}
        step=STEP_DONE;return GE_URGENT;
    }
};
}
PlayerEntity* createAnnivExtras(GameGrail* g,int seat,int role,int color){
    if(role==226)return new Trickster(g,seat,role,color);
    if(role==227)return new SpiritTide(g,seat,role,color);
    return nullptr;
}
int anniversaryTrickNextSeat(GameGrail& game,int normal){
    for(int i=0;i<game.getGameMaxPlayers();++i)
        if(auto* trick=dynamic_cast<Trickster*>(game.getPlayerEntity(i)))normal=trick->next(normal);
    return normal;
}
