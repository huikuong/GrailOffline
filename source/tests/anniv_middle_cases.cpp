// Standalone regression scenarios. Reuse the normal bridge and deterministic table fixture.
#define main legacy_scenario_entry
#include "skill_scenarios.cpp"
#undef main
#include "role/AnniversaryHero.h"
#include "role/AnnivMiddle.h"

namespace {
void chooseFirst(Table& t,std::set<int> skills) {
    t.answer=[&t,skills](int seat,const Command& cmd) {
        if(!skills.count(cmd.respond_id()))return Respond{};
        auto options=localSkillResponses(t.game,t.player(seat),cmd);
        return options.choices.empty()?Respond{}:options.choices.front().reply;
    };
}
AnniversaryHero& anniversary(Table& t) {return dynamic_cast<AnniversaryHero&>(t.player());}
void call(Table& t,int sid,AnnivOption move) {
    int step=STEP_INIT;
    for(int i=0;i<20;++i) {
        int ret=anniversary(t).resolveSkill(step,move);t.settle();
        require(ret==GE_SUCCESS || ret==GE_URGENT,"skill result "+std::to_string(sid));
        if(step==STEP_DONE || ret==GE_SUCCESS)return;
    }
    throw std::runtime_error("skill loop "+std::to_string(sid));
}
void testMiddle(int n) {
    {
        Table t(210,n);
        anniversary(t).onExtract(1,1,0);anniversary(t).onExtract(0,0,2);
        require(t.player().getCrystal()==0,"高岭之花 must see own gem extraction");
        anniversary(t).onExtract(0,1,1);
        require(t.player().getCrystal()==1,"高岭之花 creates one crystal");
    }
    {
        Table t(211,n);auto& a=anniversary(t);a.addCrossNum(2);
        call(t,21103,{21103,{},{},{0}});
        require(a.tapped() && a.getCrossNum()==0 && a.containsAction(21103),"圣煌降临 form, cost and extra action");
        chooseFirst(t,{21108});
        a.setCrystal(1);int step=0;a.p_turn_end(step,0);t.settle();
        require(!a.getEnergy() && a.getCrossNum()==1,"自动填充 resource and healing");
    }
    {
        Table t(212,n);auto& a=anniversary(t);chooseFirst(t,{21201,21202});
        int step=0;a.p_boot(step,0);t.settle();
        require(a.checkOneHandCard(200)==GE_SUCCESS,"御刃 summons 魔刃");
        a.removeHandCards(1,{200});
        const int attack=virtualAttack(ELEMENT_WATER,PROPERTY_BLOOD);
        annivBladeAttack(&t.game,0,1,attack,200);
        CONTEXT_TIMELINE_2_HIT hit{{attack,1,0,true},{HARM_ATTACK,2,0,CAUSE_ATTACK}};
        step=0;a.p_timeline_2_hit(step,&hit);t.settle();
        require(t.player(1).checkOneHandCard(200)==GE_SUCCESS && !t.game.discardPile().contains(200),"侵刻 transfers exclusive blade outside discard");
        a.setGem(1);t.player(3).addHandCards(1,{201});
        call(t,21210,{21210,{},{},{}});
        require(t.player(1).checkOneHandCard(200)!=GE_SUCCESS && t.player(3).checkOneHandCard(201)!=GE_SUCCESS,"诸神终焉 removes both blades");
        require(!t.game.discardPile().contains(201) && t.player(1).getHandCardNum()>=3,"诸神终焉 deals damage to original holder");
    }
    {
        Table t(213,n);auto& a=anniversary(t);a.addHandCards(2,{0,22});
        call(t,21301,{21301,{0},{},{}});
        require(a.checkOneCoverCard(0)==GE_SUCCESS && a.getHandCardNum()==2,"言灵术 places before draw");
        a.setToken(0,1);chooseFirst(t,{21302});int step=0;
        CONTEXT_TIMELINE_2_HIT hit{{29,0,1,true},{HARM_ATTACK,2,1,CAUSE_ATTACK}};
        a.p_timeline_2_hit(step,&hit);t.settle();
        require(a.getToken(0)==0 && a.getCoverCardNum()==1 && a.checkOneCoverCard(0)!=GE_SUCCESS,"守护灵 replaces only on active hit");
        const int attack=22;
        if(a.checkOneCoverCard(attack)!=GE_SUCCESS)a.addCoverCards(1,{attack});
        auto options=a.activeSkills();
        auto it=std::find_if(options.begin(),options.end(),[&](const AnnivOption& opt){return opt.skill==21303 && opt.cards==Cards{attack} && opt.targets==Cards{1};});
        require(it!=options.end(),"真言术 legal covered attack");chooseFirst(t,{});
        call(t,21303,*it);require(a.checkOneCoverCard(attack)!=GE_SUCCESS && t.player(1).getHandCardNum()>0,"真言术 resolves covered attack");
    }
    {
        Table t(214,n);auto& a=anniversary(t);a.setGem(1);a.addHandCards(2,{0,3});
        chooseFirst(t,{21401});int step=0;a.p_boot(step,0);t.settle();
        require(!a.getGem() && a.getCoverCardNum()==2 && !a.getHandCardNum(),"真摹影 places both shadows face down");
        chooseFirst(t,{21403});CONTEXT_TIMELINE_2_MISS miss{22,1,0,true};step=0;
        a.p_timeline_2_miss(step,&miss);t.settle();
        require(a.getCoverCardNum()==1 && a.containsAction(21403),"瞬影杀 grants extra attack");
        CONTEXT_TIMELINE_1 attack{{23,1,0,true},{HARM_ATTACK,2,0,CAUSE_ATTACK},RATE_NORMAL};
        step=0;a.p_timeline_1(step,&attack);require(attack.hitRate==RATE_NOREATTACK,"瞬影杀 disables reattack");
    }
    {
        Table t(215,n);auto& a=anniversary(t);int step=0;
        a.p_after_attack(step,0);step=0;a.p_after_attack(step,0);
        require(a.v_additional_action(21501)!=GE_SUCCESS,"技之剑意 cannot strand an AI without a martial attack");
        CONTEXT_TIMELINE_1 attack{{23,1,0,true},{HARM_ATTACK,2,0,CAUSE_ATTACK},RATE_NORMAL};
        step=0;a.p_timeline_1(step,&attack);
        require(!attack.checkShield && attack.hitRate==RATE_NOREATTACK,"梦想剑 second attack threshold");
        step=0;a.p_after_attack(step,0);step=0;a.p_after_attack(step,0);
        step=0;a.p_timeline_1(step,&attack);require(attack.hitRate==RATE_NOMISS,"梦想剑 fourth attack threshold");
    }
    {
        Table t(216,n);auto& a=anniversary(t);a.addHandCards(3,{0,3,22});
        call(t,21601,{21601,{0,3},{},{}});
        require(a.getCoverCardNum()==2 && a.getToken(0)==1,"结阵仪式 places two cards then gains 祭");
        call(t,21604,{21604,{},{1},{}});
        require(a.suppressesBasicEffects(1) && !a.suppressesBasicEffects(0),"绝界 only suppresses holder");
    }
    {
        Table t(217,n);auto& a=anniversary(t);a.addCrossNum(2);
        require(!a.getCrossNum() && a.getCrystal()==1,"染污者 cannot gain healing");
        chooseFirst(t,{21702});int step=0;a.p_after_attack(step,0);a.p_after_magic(step,0);
        require(a.getToken(0)==1 && a.getAdditionalAction().size()==1,"戾如泉涌 once per turn");
    }
    for(int role:{218,219}) {
        Table t(role,n);auto& a=anniversary(t);int step=0;
        a.p_turn_begin(step,0);t.settle();
        const int held=a.followsSeat();
        require(held==n-1 && !a.markersFor(held).empty(),"initial 路标 on left");
        if(role==218){step=0;a.p_turn_end(step,0);t.settle();}
        else {a.setCrystal(1);call(t,21908,{21908,{},{},{}});}
        require(a.followsSeat()==n-2 && t.game.nextTurnSeat(n-2)==0,"路标 transfer and actual next seat");
    }
}

void deal(Table& t,int seat,const Cards& cards) {
    for(int c:cards)t.game.drawPile().deleteOne(c);
    t.player(seat).addHandCards(cards.size(),cards);
}
void testLate(int n) {
    {
        Table t(220,n);auto& a=anniversary(t);
        deal(t,0,{0,1,2,3,4,5});chooseFirst(t,{22002});
        int baseline=t.game.getTeamArea()->getMorale(RED),step=0;
        CONTEXT_TIMELINE_6_DRAWN hit{{HARM_ATTACK,1,1,CAUSE_ATTACK},2};
        a.p_timeline_6_drawn(step,&hit);t.settle();
        require(t.player().getHandCardNum()==6 && t.game.getTeamArea()->getMorale(RED)==baseline,"善恶必计 places before drawing at hand limit");
        require(a.markersFor(0)[0]=="天平·左 1","仲裁者 added exactly one real card");
        step=0;a.p_timeline_6_drawn(step,&hit);t.settle();
        require(a.markersFor(0)[0]=="天平·左 1","善恶必计 once per turn");
    }
    for(int role:{221,222}) {
        Table t(role,n);auto& a=anniversary(t);t.game.m_currentPlayerID=0;
        int s=role*100;
        chooseFirst(t,{s+2});
        CONTEXT_TIMELINE_3 damage{{HARM_MAGIC,1,0,s+2},1};
        int step=0;a.p_timeline_3(step,&damage);step=0;a.p_turn_end(step,0);t.settle();
        for(int ally=0;ally<n;ally+=2)require(t.player(ally).getHandCardNum()==1,"empty allied hands still draw after 审判 / 扭曲连接");
        deal(t,0,{0});deal(t,2,{3});
        step=0;a.p_turn_end(step,0);t.settle();
        require(t.player(1).getHandCardNum()==1,"donated discarded card reaches damaged enemy");

        Table b(role,n);auto& p=anniversary(b);p.setCrystal(2);
        Cards fire;
        for(int c=0;c<CARDSUM && fire.size()<6;++c)if(getCardByID(c)->getElement()==ELEMENT_FIRE)fire.push_back(c);
        deal(b,0,fire);const int sk=s+(role==221?8:9);
        chooseFirst(b,{sk});
        call(b,sk,{sk,{},{},{6,ACTION_ATTACK}});
        auto marks=p.markersFor(0);require(marks.size()==1 && marks[0].find("6")!=std::string::npos,"six real cards in prophecy or dream");
        require(b.game.getTeamArea()->getMorale(RED)==14 && p.getHandCardNum()==5,"ignore cap on initial draw, overload only after six cards are set");
        b.game.getTeamArea()->setCrystal(RED,2);
        b.answer=[&b,s](int seat,const Command& cmd){
            if(cmd.respond_id()!=s+3)return Respond{};
            auto rows=localSkillResponses(b.game,b.player(seat),cmd);
            for(auto& row:rows.choices)if(row.detail=="火" || row.detail=="支付水晶")return row.reply;
            return Respond{};
        };
        step=0;p.p_boot(step,0);b.settle();
        require(p.markersFor(0)[0].find("5")!=std::string::npos,"correct prophecy removes exactly one card");
        if(role==222)require(p.getCrystal()==2 && b.game.getTeamArea()->getCrystal(RED)==1,"天启 spends team stone and creates personal crystal");
        else require(b.game.getTeamArea()->getGem(RED)==1,"献祭 creates team gem");
        if(role==222) {
            chooseFirst(b,{s+3});step=0;p.p_boot(step,0);b.settle();
            auto skills=p.activeSkills();
            require(std::any_of(skills.begin(),skills.end(),[&](const AnnivOption& option){return option.skill==sk;}),"入梦 can be used again after dream leaves play");
        }
    }
    {
        Table t(223,n);auto& a=anniversary(t);chooseFirst(t,{22302});
        int card=-1;
        for(int i=0;i<CARDSUM;++i)if(getCardByID(i)->checkSpeciality(XUE_XING_PAO_XIAO)){card=i;break;}
        require(card>=0,"real 血腥咆哮 found");
        for(int heal:{0,1,2}) {
            int step=0;
            if(heal)t.player(1).addCrossNum(1);
            CONTEXT_TIMELINE_1 c{{card,1,0,true},{HARM_ATTACK,2,0,CAUSE_ATTACK},RATE_NORMAL};
            a.p_timeline_1(step,&c);
            require(c.canLight==(heal==0) && c.hitRate==(heal?RATE_NO_DARK:RATE_NORMAL),"爱死天流 replaces forced hit at either healing amount");
        }
    }
    {
        Table t(224,n);auto& a=anniversary(t);deal(t,0,{0,1,2,3,4,5});a.setToken(0,2);
        call(t,22402,{22402,{0,1,2},{},{}});
        require(a.containsAction(22402) && a.getToken(0)==0 && a.getHandCardNum()==6 && t.game.getTeamArea()->getMorale(RED)==15,"元子重塑 discard then draw");
    }
    {
        Table t(225,n);auto& a=anniversary(t);
        for(int i=0;i<3;++i){int step=0;a.p_after_attack(step,0);t.settle();}
        require(a.markersFor(0).size()==3,"乐团首席 keeps 3 notes");
        t.game.getTeamArea()->setCrystal(RED,2);chooseFirst(t,{22505});
        int step=0;a.p_boot(step,0);t.settle();
        require(t.game.getTeamArea()->getCrystal(RED)==0 && a.markersFor(0).size()==2,"协奏曲 spends 2 team stones and replaces three notes with two");
    }
}
}

int main(int argc,char** argv) {
    try {
        require(argc==2,"supply cardDB.txt path");
        std::ifstream in(argv[1]);std::vector<std::unique_ptr<CardEntity>> cards;
        for(std::string line;std::getline(in,line);) {
            cards.emplace_back(new CardEntity(line));cardList[cards.back()->getID()]=cards.back().get();
        }
        require(cards.size()==CARDSUM,"load physical deck");
        for(int size:{4,6}){testMiddle(size);testLate(size);}
        std::cout<<"PASS anniversary 210-225, 2v2 and 3v3\n";return 0;
    } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';}
    catch(int e){std::cerr<<"engine error "<<e<<'\n';}
    return 1;
}
