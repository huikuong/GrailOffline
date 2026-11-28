#include "AnnivLate.h"
#include "AnniversaryHero.h"
#include <functional>
#include <memory>
#include <random>

namespace {
using Ids = std::vector<int>;
using Options = std::vector<AnnivOption>;

class Resume final : public GrailState {
    std::function<void()> action;
public:
    explicit Resume(std::function<void()> fn) : GrailState(STATE_SPECIAL_SKILL),action(std::move(fn)) {}
    int handle(GameGrail* g) override {
        auto fn=std::move(action);
        g->popGameState();
        fn();
        return GE_SUCCESS;
    }
};

class LateHero : public AnniversaryHero {
protected:
    using AnniversaryHero::AnniversaryHero;
    PlayerEntity* at(int seat) { return engine->getPlayerEntity(seat); }
    Ids handOf(int seat) { auto h=at(seat)->getHandCards(); return {h.begin(),h.end()}; }
    int pressure(int seat) {
        auto* p=at(seat);
        return (p->getColor()==color?-1:1)*(24+p->getHandCardNum()-p->getCrossNum());
    }
    void later(std::function<void()> fn) { engine->pushGameState(new Resume(std::move(fn))); }
    bool accept(int sk,int score=20) { return ask(sk,{{sk,{},{},{},score,"发动"}})>=0; }
    Ids targets(int sk,Ids ids,int count,bool aid=false,bool optional=false) {
        Options opts;
        if(count==1) for(int t:ids) opts.push_back({sk,{},{t},{},(aid?-1:1)*pressure(t),""});
        if(count==2) for(size_t i=0;i<ids.size();++i) for(size_t j=i+1;j<ids.size();++j)
            opts.push_back({sk,{},{ids[i],ids[j]},{},(aid?-1:1)*(pressure(ids[i])+pressure(ids[j])),""});
        int i=ask(sk,opts,optional);
        if(i<0 && !optional && !opts.empty())i=0;
        return i<0?Ids{}:opts[i].targets;
    }
    Ids pickCards(int owner,int sk,Ids pool,int minimum,int maximum,bool inHand=true) {
        Ids out;
        maximum=std::min(maximum,static_cast<int>(pool.size()));
        while(int(out.size())<maximum) {
            Options opts;
            for(int c:pool) {
                auto* data=getCardByID(c);
                const std::string label=inHand?"选择牌":"选择 "+cardText(c);
                opts.push_back({sk,{c},{},{c},5-data->getProperty(),label});
            }
            const int choice=askAs(owner,sk,opts,int(out.size())>=minimum);
            if(choice<0 && int(out.size())>=minimum) break;
            const int chosen=choice<0?0:choice;
            out.push_back(pool[chosen]); pool.erase(pool.begin()+chosen);
        }
        return out;
    }
    static std::string cardText(int c) {
        static const char* elements[]={"","风","水","火","地","雷","光","暗"};
        return std::string(elements[getCardByID(c)->getElement()])+"系 · 牌 "+std::to_string(c+1);
    }
    Ids top(int count) { Ids cards; engine->drawCardsFromPile(count,cards); return cards; }
    void reveal(const Ids& cards) {
        if(cards.empty()) return;
        CardMsg m; Coder::showCardNotice(id,cards.size(),cards,m); engine->sendMessage(-1,MSG_CARD,m);
    }
    void trash(const Ids& cards) {
        for(int c:cards) if(c<CARDSUM) engine->discardPile().push(1,&c);
    }
    void gain(int seat,const Ids& cards,int sk,int harmType=HARM_NONE) {
        if(cards.empty()) return;
        HARM h{}; h.point=cards.size();h.cause=sk;h.srcID=id;h.type=harmType;
        engine->pushGameState(new StateHandChange(seat,CHANGE_ADD,cards.size(),cards,h,DECK_COVER));
    }
    void harm(int t,int n,int sk,int type) {
        HARM h{};h.srcID=id;h.point=n;h.cause=sk;h.type=type;engine->setStateTimeline3(t,h);
    }
    void changeHeal(int t,int amount) {
        auto* p=at(t);p->addCrossNum(amount);GameInfo m;Coder::crossNotice(t,p->getCrossNum(),m);engine->sendMessage(-1,MSG_GAME,m);
    }
    void takeOut(int seat,const Ids& cards,int sk) {
        if(cards.empty()) return;
        HARM h{};h.point=cards.size();h.cause=sk;h.srcID=id;h.type=HARM_NONE;
        engine->pushGameState(new StateShowHand(seat,cards.size(),cards,h));
        engine->pushGameState(new StateHandChange(seat,CHANGE_REMOVE,cards.size(),cards,h,DECK_COVER));
    }
    void toss(int seat,const Ids& cards,int sk) {
        if(!cards.empty()) engine->setStateMoveCardsNotToHand(seat,DECK_HAND,-1,DECK_DISCARD,cards.size(),cards,id,sk,true);
    }
    int done(int& step) {step=STEP_DONE;return GE_URGENT;}
    Ids baseHand(int seat) {auto h=handOf(seat);h.erase(std::remove_if(h.begin(),h.end(),[](int c){return c>=CARDSUM;}),h.end());return h;}
    int teamEnergy() {return teamArea->getCrystal(color)+teamArea->getGem(color);}
    void spendTeam(int n,int g) {
        teamArea->setGem(color,teamArea->getGem(color)-g);
        teamArea->setCrystal(color,teamArea->getCrystal(color)-(n-g));
        GameInfo info;
        if(color==RED){info.set_red_gem(teamArea->getGem(color));info.set_red_crystal(teamArea->getCrystal(color));}
        else {info.set_blue_gem(teamArea->getGem(color));info.set_blue_crystal(teamArea->getCrystal(color));}
        engine->sendMessage(-1,MSG_GAME,info);
    }
    void changeToken(int n) {setToken(0,n); GameInfo m;Coder::tokenNotice(id,0,getToken(0),m);engine->sendMessage(-1,MSG_GAME,m);}
};

class Arbiter final : public LateHero {
    Ids scales[2];
    bool placed=false,blocked=false;
    void sin(){if(!blocked)changeToken(getToken(0)+1);}
    void empty(int side) {
        auto& pile=scales[side];
        if(side==1 && pile.size()>1){notice(sid(6));changeHeal(id,1);}
        trash(pile);pile.clear();
    }
    void place(int side,int c,int sk) {
        auto& pile=scales[side];
        if(pile.size()>=3 || checkOneHandCard(c)!=GE_SUCCESS)return;
        later([this,side,c] {
            auto& pile=scales[side];
            if(!pile.empty() && getCardByID(c)->getElement()!=getCardByID(pile[0])->getElement()){
                notice(sid(5));empty(side);sin();
            }
            pile.push_back(c);
            if(!side && pile.size()>1){
                auto ts=targets(sid(7),players(1-color),int(pile.size())-1);
                for(auto it=ts.rbegin();it!=ts.rend();++it){notice(sid(7),*it);harm(*it,1,sid(7),HARM_ATTACK);}
            }
        });
        takeOut(id,{c},sk);
    }
    bool choosePlace(int sk,bool optional) {
        Options opts;
        for(int c:baseHand(id))for(int side:{0,1}) if(scales[side].size()<3)
            opts.push_back({sk,{c},{},{side},20,side?"天平·右":"天平·左"});
        int i=ask(sk,opts,optional);if(i<0)return false;
        notice(sk);later([=]{draw(id,1,sk);});place(opts[i].args[0],opts[i].cards[0],sk);return true;
    }
    void chain(int n) {
        if(n<=0) return;
        Options opts;
        for(int c:baseHand(id))for(int s:{0,1})if(scales[s].size()<3)opts.push_back({sid(9),{c},{},{s},20,s?"天平·右":"天平·左"});
        int i=ask(sid(9),opts);if(i<0)return;
        later([=]{chain(n-1);});place(opts[i].args[0],opts[i].cards[0],sid(9));
    }
    bool tilt(){
        int d=int(scales[0].size())-int(scales[1].size());if(std::abs(d)<2)return false;
        notice(sid(3));empty(d<0);auto cs=top(4);reveal(cs);
        auto kept=pickCards(id,sid(3),cs,2,2,false);
        for(int c:kept)cs.erase(std::find(cs.begin(),cs.end(),c));
        later([this,cs] {
            trash(cs);sin();auto friends=players(color);friends.erase(std::remove(friends.begin(),friends.end(),id),friends.end());
            auto ts=targets(sid(3),friends,1,true);if(!ts.empty())changeHeal(ts[0],2);
        });
        gain(id,kept,sid(3));return true;
    }
public:
    Arbiter(GameGrail* g,int s,int r,int c):LateHero(g,s,r,c){tokenMax[0]=3;}
    std::vector<std::string> markersFor(int seat)const override{
        if(seat!=id)return {};return {"天平·左 "+std::to_string(scales[0].size()),"天平·右 "+std::to_string(scales[1].size())};
    }
    int p_before_turn_begin(int&,int)override{placed=blocked=false;return GE_SUCCESS;}
    int p_turn_begin(int& step,int seat)override{return seat==id && tilt()?done(step):GE_SUCCESS;}
    int p_turn_end(int& step,int seat)override{
        if(seat!=id)return GE_SUCCESS;
        setTap(false);
        if(tilt())return done(step);
        if(scales[0].size()==3 && scales[1].size()==3){
            auto ts=targets(sid(4),players(),2,false,true);if(!ts.empty()){
                notice(sid(4));empty(0);empty(1);for(int t:ts) harm(t,2,sid(4),HARM_ATTACK);return done(step);
            }
        }return GE_SUCCESS;
    }
    int p_timeline_6_drawn(int& step,CONTEXT_TIMELINE_6_DRAWN* c)override{
        if(placed || c->harm.point<=0 || at(c->dstID)->getColor()!=color)return GE_SUCCESS;
        if(choosePlace(sid(2),true)){placed=true;return done(step);}return GE_SUCCESS;
    }
    int p_boot(int&,int seat)override{
        if(seat==id && getEnergy()>0 && accept(sid(8))){notice(sid(8));pay(1);sin();setTap(true);}return GE_SUCCESS;
    }
    int p_timeline_2_hit(int& step,CONTEXT_TIMELINE_2_HIT* c)override{
        if(!tap || c->attack.srcID!=id || !c->attack.isActive || scales[0].size()==3 || scales[1].size()==3)return GE_SUCCESS;
        auto h=baseHand(id);if(h.size()<2 || !accept(sid(8)))return GE_SUCCESS;
        auto cs=pickCards(id,sid(8),h,2,2);later([=]{place(1,cs[1],sid(8));});place(0,cs[0],sid(8));return done(step);
    }
    Options activeSkills()override{return getEnergy()?Options{{sid(9),{},{},{},getToken(0)*12,"罪迟必到"}}:Options{};}
    int resolveSkill(int& step,const AnnivOption&)override{int n=getToken(0);notice(sid(9));pay(1);blocked=true;changeToken(0);chain(n);return done(step);}
};

class Musician final : public LateHero {
    Ids notes;
    bool locked=false;
    static bool paired(int e){return e==ELEMENT_WIND||e==ELEMENT_EARTH;}
    void finishNote(int c) {
        if(notes.size()==3){trash({notes.front()});notes.erase(notes.begin());}
        notes.push_back(c);
        if(notes.size()!=3 || !accept(sid(3)))return;
        int first=getCardByID(notes[0])->getElement(),middle=getCardByID(notes[1])->getElement(),last=getCardByID(c)->getElement();
        int count=1;Ids pool;
        if(last==ELEMENT_WATER || paired(last)){count=2;pool=last==ELEMENT_WATER?players():players(1-color);}
        else pool=first==ELEMENT_WATER?players():paired(first)?players(1-color):Ids{id};
        auto selected=targets(sid(3),pool,count,middle==ELEMENT_WATER);
        for(auto it=selected.rbegin();it!=selected.rend();++it)later([this,t=*it,middle] {
            notice(sid(3),t);
            if(middle==ELEMENT_WATER)changeHeal(t,1);
            else if(paired(middle))toss(t,pickCards(t,sid(3),handOf(t),1,1),sid(3));
            else damage(t,1,sid(3));
        });
    }
    void note(){
        if(locked)return;
        auto next=top(1);if(next.empty())return;
        int c=next[0];reveal(next);
        if(getEnergy()){
            auto hand=pickCards(id,sid(6),handOf(id),0,1);
            if(!hand.empty()){
                notice(sid(6));pay(1);trash(next);
                locked=true;
                if(hand[0]<CARDSUM) {later([this,h=hand[0]]{finishNote(h);});takeOut(id,hand,sid(6));}
                else engine->setStateMoveOneCardNotToHand(id,DECK_HAND,id,DECK_COVER,hand[0],id,sid(6),true);
                return;
            }
        }
        finishNote(c);
    }
    int after(int& step,int seat){if(seat!=id||locked)return GE_SUCCESS;notice(sid(2));note();return done(step);}
    void sequence(int n){if(n>0&&!locked){later([=]{sequence(n-1);});note();}}
public:
    using LateHero::LateHero;
    std::vector<std::string> markersFor(int seat)const override{
        if(seat!=id)return {};std::vector<std::string> out;for(int c:notes)out.push_back("音符 · "+cardText(c));return out;
    }
    int p_before_turn_begin(int&,int)override{locked=false;return GE_SUCCESS;}
    int p_after_magic(int& step,int s)override{return after(step,s);}
    int p_after_attack(int& step,int s)override{return after(step,s);}
    int p_timeline_2_hit(int& step,CONTEXT_TIMELINE_2_HIT* c)override{
        if(locked || !c->attack.isActive || c->attack.srcID!=id || !accept(sid(4)))return GE_SUCCESS;
        notice(sid(4));later([=]{discard(pickCards(id,sid(4),handOf(id),1,1),sid(4));});note();return done(step);
    }
    int p_boot(int& step,int seat) override{
        if(seat!=id || teamEnergy()<2 || notes.empty())return GE_SUCCESS;
        Options opts;
        for(int gems=0;gems<=2;++gems)if(gems<=teamArea->getGem(color) && 2-gems<=teamArea->getCrystal(color))
            opts.push_back({sid(5),{},{},{gems},12-gems,"消耗 "+std::to_string(gems)+" 宝石、"+std::to_string(2-gems)+" 水晶"});
        int i=ask(sid(5),opts);if(i<0)return GE_SUCCESS;
        auto picked=pickCards(id,sid(5),notes,1,int(notes.size()),false);
        spendTeam(2,opts[i].args[0]);notice(sid(5));for(int c:picked)notes.erase(std::find(notes.begin(),notes.end(),c));
        trash(picked);sequence(int(picked.size())-1);return done(step);
    }
};

class Prophet final : public LateHero {
    bool ancient, invoked=false;
    int face=0;
    Ids pile, victims;
    void mix(Ids& cs){std::mt19937 rng(static_cast<unsigned>(std::rand()));std::shuffle(cs.begin(),cs.end(),rng);}
    int pop(){int c=pile.back();pile.pop_back();return c;}
    void disaster(int element,int sk){
        Ids available=handOf(id);
        auto ofElement=[&](int c){return getCardByID(c)->getElement()!=element;};
        available.erase(std::remove_if(available.begin(),available.end(),ofElement),available.end());
        auto payment=pickCards(id,sk,available,0,ancient?3:4);int n=payment.size();
        auto ts=targets(sk,players(1-color),1);if(ts.empty())return;
        int t=ts[0];notice(sk,t);
        later([=]{
            auto enemy=handOf(t);enemy.erase(std::remove_if(enemy.begin(),enemy.end(),[=](int c){return getCardByID(c)->getElement()!=element;}),enemy.end());
            auto response=pickCards(t,sk,enemy,0,enemy.size());damage(t,n+1,sk);toss(t,response,sk);
        });
        later([=]{draw(id,n,sk);});discard(payment,sk);
    }
    void unleash(){
        int sk=sid((ancient?6:5)+face-2);
        int e1=face==2?ELEMENT_THUNDER:ELEMENT_EARTH,e2=face==2?ELEMENT_FIRE:ELEMENT_WATER;
        static const char* names[]={"","风","水","火","地","雷","光","暗"};
        bool both=getEnergy()&&accept(sid(ancient?10:9));
        if(both){pay(1);notice(sid(ancient?10:9));}
        Options opts;for(int e:{e1,e2}){int n=0;for(int c:handCards)n+=getCardByID(c)->getElement()==e;
            opts.push_back({sk,{},{},{e},n,names[e]});}
        int which=std::max(0,ask(sk,opts,false));if(both)later([=]{disaster(opts[1-which].args[0],sk);});
        disaster(opts[which].args[0],sk);
    }
    void flip(){
        if(face!=1 || !pile.empty())return;
        const int sk=sid(ancient?5:4);
        Options opts{{sk,{},{},{2},15,ancient?"轰雷烈火":"天雷劫火"},{sk,{},{},{3},15,ancient?"地动怒涛":"地裂波涛"}};
        face=opts[std::max(0,ask(sk,opts,false))].args[0];notice(sk);
        if(!ancient)unleash();
    }
    void afterDamageExchange(int target){
        Ids allies;
        auto* p=at(id);
        do{if(p->getColor()==color)allies.push_back(p->getID());p=p->getPost();}while(p!=at(id));
        auto discarded=std::make_shared<Ids>();
        const int sk=sid(2);
        later([=]{
            Ids available;
            for(int c:*discarded)if(engine->discardPile().contains(c))available.push_back(c);
            auto donated=pickCards(id,sk,available,1,1,false);
            if(donated.empty())return;
            available.erase(std::find(available.begin(),available.end(),donated[0]));
            later([=]() mutable {
                if(face!=1)return;
                mix(available);
                for(int c:available)if(pile.size()<6 && engine->discardPile().deleteOne(c))pile.push_back(c);
            });
            HARM h{HARM_NONE,1,id,sk};
            engine->setStateMoveOneCardToHand(-1,DECK_DISCARD,target,DECK_HAND,donated[0],h,true);
        });
        for(auto i=allies.rbegin();i!=allies.rend();++i)later([=,a=*i]{draw(a,1,sk);});
        for(auto i=allies.rbegin();i!=allies.rend();++i)later([=,a=*i]{
            auto selected=pickCards(a,sk,handOf(a),1,1);
            if(selected.empty())return;
            int c=selected[0];if(c<CARDSUM)discarded->push_back(c);
            toss(a,selected,sk);
        });
    }
public:
    Prophet(GameGrail* g,int s,int r,int c):LateHero(g,s,r,c),ancient(r==222){crystal=1;}
    int handLimitModifier(int target)override{return target==id && face==1 && handCardsMax>3?-1:0;}
    std::vector<std::string> markersFor(int seat)const override{
        if(seat!=id || !face)return {};
        if(face==1)return {std::string(ancient?"梦兆 ":"预言 ")+std::to_string(pile.size())};
        return {face==2?(ancient?"轰雷烈火":"天雷劫火"):(ancient?"地动怒涛":"地裂波涛")};
    }
    int replaceHarmDraw(int,const HARM&)override{return !ancient && face==1 && !pile.empty()?pop():-1;}
    int p_before_turn_begin(int&,int)override{invoked=false;victims.clear();return GE_SUCCESS;}
    int p_turn_begin(int& step,int seat)override{
        if(seat==id && face>1){
            if(ancient){
                later([this]{face=0;notice(sid(8));});
                unleash();return done(step);
            }
            face=0;notice(sid(7));
        }return GE_SUCCESS;
    }
    int p_timeline_3(int&,CONTEXT_TIMELINE_3* c)override{
        if(c->harm.point>0 && engine->getCurrentPlayerID()==id && c->harm.srcID==id && at(c->dstID)->getColor()!=color
            && std::find(victims.begin(),victims.end(),c->dstID)==victims.end())victims.push_back(c->dstID);return GE_SUCCESS;
    }
    int p_turn_end(int& step,int seat)override{
        if(seat!=id || victims.empty())return GE_SUCCESS;
        auto ts=targets(sid(2),victims,1,false,true);if(ts.empty())return GE_SUCCESS;
        notice(sid(2),ts[0]);afterDamageExchange(ts[0]);return done(step);
    }
    int p_timeline_6_drawn(int& step,CONTEXT_TIMELINE_6_DRAWN* c)override{
        if(face!=1)return GE_SUCCESS;
        if(pile.empty()){flip();return done(step);}
        int t=c->dstID;
        if(ancient && c->harm.point>0 && accept(sid(4))){
            auto cs=pickCards(t,sid(4),handOf(t),1,1);notice(sid(4),t);
            later([=]{flip();});gain(t,{pop()},sid(4));toss(t,cs,sid(4));return done(step);
        }return GE_SUCCESS;
    }
    int p_boot(int& step,int seat)override{
        if(seat!=id||face!=1||pile.empty())return GE_SUCCESS;
        static const char* names[]={"","风","水","火","地","雷","光","暗"};
        Options opts;for(int e=1;e<=7;++e)opts.push_back({sid(3),{},{},{e},10,names[e]});
        int i=ask(sid(3),opts);if(i<0)return GE_SUCCESS;
        int c=pile.back();notice(sid(3));reveal({c});bool hit=opts[i].args[0]==getCardByID(c)->getElement();
        if(hit){
            if(ancient){
                if(teamEnergy()==0)return GE_SUCCESS;
                Options cost;if(teamArea->getCrystal(color))cost.push_back({sid(3),{},{},{0},20,"支付水晶"});
                if(teamArea->getGem(color))cost.push_back({sid(3),{},{},{1},10,"支付宝石"});
                spendTeam(1,cost[std::max(0,ask(sid(3),cost,false))].args[0]);
                trash({pop()});engine->gainPersonalStones(id,id,0,1);
            }else {trash({pop()});engine->gainTeamStones(id,1,0);}
        }else if(ancient){Ids cs=pile;pile.clear();later([=]{flip();});gain(id,cs,sid(3));return done(step);}
        else{pile.back()=top(1)[0];gain(id,{c},sid(3));return done(step);}
        flip();return done(step);
    }
    Options activeSkills()override{
        Options opts;if(!getEnergy()||(!ancient&&invoked)||(ancient&&face==1))return opts;
        int sk=sid(ancient?9:8);
        for(int n=6;n<=(ancient?6:7);++n)for(int q:{ACTION_ATTACK,ACTION_MAGIC})
            opts.push_back({sk,{},{},{n,q},27+(q==ACTION_ATTACK),"摸 "+std::to_string(n)+" 张，追加"+(q==ACTION_ATTACK?"攻击":"法术")});
        return opts;
    }
    int resolveSkill(int& step,const AnnivOption& o)override{
        invoked=true;pay(1);notice(o.skill);
        auto cs=top(o.args[0]);
        HARM h{HARM_NONE,int(cs.size()),id,o.skill};
        later([=] {
            trash(pile);pile.clear();face=1;
            auto selected=pickCards(id,o.skill,baseHand(id),6,6);mix(selected);
            pile=selected;
            later([=]{addAction(o.args[1],o.skill);});
            HARM place{HARM_NONE,int(selected.size()),id,o.skill};
            engine->pushGameState(new StateHandChange(id,CHANGE_REMOVE,selected.size(),selected,place,DECK_COVER));
        });
        engine->pushGameState(new StateHandChange(id,CHANGE_ADD,cs.size(),cs,h,DECK_PILE,true));
        return done(step);
    }
};

class GangLeader final : public LateHero {
    bool blade=false;
public:
    using LateHero::LateHero;
    int p_timeline_1(int&,CONTEXT_TIMELINE_1* c) override {
        if(c->attack.srcID!=id || !c->attack.isActive) return GE_SUCCESS;
        auto* card=getCardByID(c->attack.cardID);
        blade=card->checkSpeciality(XUE_YING_KUANG_DAO) && ask(sid(2),{{sid(2),{},{c->attack.dstID},{},18,"血影狂刀"}})>=0;
        if(blade){notice(sid(2),c->attack.dstID);notice(XUE_YING_KUANG_DAO,c->attack.dstID);}
        if(card->checkSpeciality(XUE_XING_PAO_XIAO)) {
            const bool healed=at(c->attack.dstID)->getCrossNum()>0;
            if(ask(sid(2),{{sid(2),{},{c->attack.dstID},{},healed?20:-1,"血腥咆哮"}})>=0) {
                notice(sid(2),c->attack.dstID);notice(XUE_XING_PAO_XIAO,c->attack.dstID);notice(sid(3),c->attack.dstID);
                if(healed){c->canLight=false;if(c->hitRate==RATE_NORMAL)c->hitRate=RATE_NO_DARK;}
            }
        }
        return GE_SUCCESS;
    }
    int p_timeline_2_hit(int&,CONTEXT_TIMELINE_2_HIT* c) override {
        if(c->attack.srcID!=id) return GE_SUCCESS;
        if(blade && c->attack.isActive && getCardByID(c->attack.cardID)->checkSpeciality(XUE_YING_KUANG_DAO)) {
            int n=at(c->attack.dstID)->getHandCardNum();c->harm.point+=n==2?2:n==3?1:0;
        }
        if(c->attack.isActive)blade=false;
        notice(sid(1),c->attack.dstID);
        Ids removed;
        for(int i=0;i<3;++i) {
            auto cards=top(1); if(cards.empty()) break;
            reveal(cards);removed.push_back(cards[0]);
            ++c->harm.point;
            auto* card=getCardByID(cards[0]);
            if(card->getProperty()!=PROPERTY_BLOOD && card->getType()!=TYPE_MAGIC) break;
        }
        trash(removed);
        Options options;
        if(gem) options.push_back({sid(4),{},{},{2},39,"支付宝石，伤害 +2"});
        if(getEnergy()) options.push_back({sid(4),{},{},{1},24,"支付水晶，伤害 +1"});
        int i=ask(sid(4),options);
        if(i>=0) {int n=options[i].args[0];pay(1,n==2);notice(sid(4),c->attack.dstID);c->harm.point+=n;}
        return GE_SUCCESS;
    }
};

class Producer final : public LateHero {
public:
    Producer(GameGrail* g,int s,int r,int c):LateHero(g,s,r,c){tokenMax[0]=3;}
    Options activeSkills() override {
        Options opts;
        if(getToken(0)>=2) {
            const auto h=handOf(id);
            Ids picked;
            std::function<void(size_t)> build=[&](size_t start){
                opts.push_back({sid(2),picked,{},{},19+int(picked.size()),"重塑"});
                if(picked.size()==3) return;
                for(size_t i=start;i<h.size();++i){picked.push_back(h[i]);build(i+1);picked.pop_back();}
            };build(0);
        }
        for(int target:players()) if(gem)
            opts.push_back({sid(5),{},{target},{},pressure(target)+getEnergy()*3,"月陨"});
        for(int c:handCards) for(int sk:{FENG_REN,BING_DONG,HUO_QIU,YUN_SHI,LEI_JI}) {
            if(!getCardByID(c)->checkSpeciality(sk)) continue;
            std::vector<Ids> costs{{c}};
            for(int aux:handCards) if(aux!=c && getCardByID(aux)->getElement()==getCardByID(c)->getElement()) costs.push_back({c,aux});
            for(const auto& cost:costs) for(int t:players()) {
                int score=pressure(t)+int(cost.size())*2;
                if(sk==BING_DONG) for(int h:players()) opts.push_back({sk,cost,{t,h},{},score+(at(h)->getColor()==color?3:-3),"冰冻"});
                else opts.push_back({sk,cost,{t},{},score,"元素学徒"});
            }
        }
        return opts;
    }
    int resolveSkill(int& step,const AnnivOption& o) override {
        step=STEP_DONE;const int s=o.skill;
        notice(s,o.targets.empty()?-1:o.targets[0]);
        if(s==sid(2)){
            changeToken(getToken(0)-2);
            later([=]{addAction(ACTION_MAGIC,s);});
            later([=]{draw(id,o.cards.size(),s);});discard(o.cards,s);
        }else if(s==sid(5)){
            pay(1,true);damage(o.targets[0],getEnergy()+1,s);
        }else{
            if(s==FENG_REN || s==YUN_SHI) addAction(s==FENG_REN?ACTION_ATTACK:ACTION_MAGIC,s);
            if(s==BING_DONG) later([=]{changeHeal(o.targets[1],1);});
            if(s==LEI_JI) later([=]{notice(sid(4));changeToken(getToken(0)+1);});
            damage(o.targets[0],int(o.cards.size())+(s==HUO_QIU),s);discard(o.cards,s);
        }
        return GE_URGENT;
    }
    int p_timeline_3(int&,CONTEXT_TIMELINE_3* c) override {
        if(c->harm.srcID==id && c->harm.type==HARM_MAGIC && getToken(0)<3 && accept(sid(1))) {
            notice(sid(1));changeToken(getToken(0)+1);
        }
        return GE_SUCCESS;
    }
};
}

PlayerEntity* createAnnivLate(GameGrail* game,int seat,int role,int color){
    switch(role){
    case 220:return new Arbiter(game,seat,role,color);
    case 221:case 222:return new Prophet(game,seat,role,color);
    case 223:return new GangLeader(game,seat,role,color);
    case 224:return new Producer(game,seat,role,color);
    case 225:return new Musician(game,seat,role,color);
    default:return nullptr;
    }
}
