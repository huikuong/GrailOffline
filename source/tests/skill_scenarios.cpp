#include "GameGrail.h"
#include "ai_resources.h"
#include "local_skills.h"
#include "offline_bridge.h"
#include "role/AnnivVariants.h"
#include "role/JianSheng.h"
#include "role/MoGong.h"
#include "role/MoJian.h"
#include <fstream>
#include <functional>
#include <iostream>
#include <set>
#include <stdexcept>

namespace {
void require(bool condition, const std::string& reason) {
    if (!condition) throw std::runtime_error(reason);
}

struct ScenarioGame : GameGrail {
    using GameGrail::GameGrail;
    using GameGrail::resolveTopState;
};

struct Table : OfflineBridge {
    GameGrailConfig config;
    ScenarioGame game;
    std::function<Respond(int,const Command&)> answer;
    std::vector<SkillMsg> notices;

    Table(int role,int size,int actor=0,int nextRole=1,int allyRole=1) : config(size,ROLE_STRATEGY_ANY,false,false,false,SEAT_MODE_INTERLACE,true),game(&config) {
        game.setOfflineBridge(*this);
        for (int i=0;i<size;++i) {
            auto* entry=game.room_info.add_player_infos();
            entry->set_id(i);
            entry->set_team(i%2 == 0 ? RED : BLUE);
            int seatRole = 1;
            if (i == actor) seatRole = role;
            if (i == (actor+1)%size) seatRole = nextRole;
            if (i == (actor+2)%size) seatRole = allyRole;
            entry->set_role_id(seatRole);
        }
        game.initPlayerEntities();
    }
    PlayerEntity& player(int seat=0) { return *game.getPlayerEntity(seat); }
    std::unique_ptr<Message> respond(GameGrail&,int seat,uint16_t,const Message& msg) override {
        const auto& request=static_cast<const CommandRequest&>(msg);
        const auto& cmd=request.commands(request.commands_size()-1);
        Respond reply;
        if (cmd.respond_id()==RESPOND_DISCARD || cmd.respond_id()==RESPOND_DISCARD_COVER) {
            reply.set_respond_id(cmd.respond_id()); reply.set_src_id(seat); reply.add_args(1);
            const auto cards=cmd.respond_id()==RESPOND_DISCARD ? player(seat).getHandCards() : player(seat).getCoverCards();
            for (int c:cards) if (reply.card_ids_size()<static_cast<int>(cmd.args(1))) reply.add_card_ids(c);
        } else if (answer) reply=answer(seat,cmd);
        return reply.has_respond_id() ? std::make_unique<Respond>(std::move(reply)) : nullptr;
    }
    void publish(GameGrail&,int,uint16_t type,const Message& msg) override {
        if (type==MSG_SKILL) notices.push_back(static_cast<const SkillMsg&>(msg));
    }
    LocalSkillResponses choices(int kind,int arg=-1) {
        Command cmd;
        cmd.set_respond_id(kind);
        if (arg>=0) cmd.add_args(arg);
        return localSkillResponses(game,player(),cmd);
    }
    void prefer(int id,int value=-1) {
        answer=[this,id,value](int seat,const Command& cmd) {
            if (cmd.respond_id()==id) {
                const auto rows=localSkillResponses(game,player(seat),cmd);
                const Respond* chosen=nullptr;
                for (const auto& row:rows.choices) {
                    if (value>=0 && (row.reply.args_size()<2 || row.reply.args(1)!=value)) continue;
                    if (!chosen || row.reply.card_ids_size()>=chosen->card_ids_size()) chosen=&row.reply;
                }
                if (chosen) return *chosen;
            }
            return Respond{};
        };
    }
    void settle() {
        for (int events=0;game.topGameState()->state!=STATE_WAIT_FOR_ENTER;++events) {
            require(events<250,"resolution loop");
            const int code=game.resolveTopState();
            require(code==GE_SUCCESS || code==GE_URGENT || code==GE_TIMEOUT,"invalid state result "+std::to_string(code));
        }
    }
};

using Cards = std::vector<int>;
const Cards commonHand{0,1,5,22,129,130,34,35};
const Cards commonCover{2,3,6,131};

void exerciseResponses(int size) {
    const std::vector<std::pair<int,Cards>> cases{
        {3,{305}},{5,{502}},{7,{704,705,706}},{15,{1505}},{17,{1704}},{18,{1804}},
        {19,{1905,1906}},{20,{2006,2046}},{21,{2102}},{24,{2404,2405}},{25,{2504}},
        {26,{2606,2604,2605,26041,26051}},{27,{2701,2703,27051,2706}},
        {29,{2901,2902,2906}},{30,{3003,3007}},{31,{3101,3104,31051,31052,31062,31061}},
        {32,{3201,32011,3203}},{34,{3404,3405}},{35,{3503,3505,3506}},
        {36,{3604,3605,3606,3607}},{37,{37021,37031}}
    };
    int decisions=0;
    for (const auto& spec:cases) for (int id:spec.second) {
        Table t(spec.first,size);
        auto& p=t.player();
        Cards hand=id==MO_NV_ZHI_NU ? Cards{34,35} : commonHand;
        p.addHandCards(hand.size(),hand);
        p.addCoverCards(commonCover.size(),commonCover);
        p.setCrystal(0); p.setGem(1); p.setCrystal(id==TIAN_SHI_ZHI_HUN ? 0 : 1);
        p.addCrossNum(3);
        p.setToken(0,p.getTokenMax(0)); p.setToken(1,p.getTokenMax(1));
        p.setTap(id==HUAN_YING_XING_CHEN || id==ZHAN_WEN_SUI_JI || id==NU_HUO_MO_WEN);
        t.player(1).addBasicEffect(4,0);
        t.game.getTeamArea()->setGem(RED,2); t.game.getTeamArea()->setCrystal(RED,2);
        const int ctx=id==MEI_DU_SHA ? 129 : id==CHONG_NENG_GAI_PAI ? 3 : 1;
        auto r=t.choices(id,ctx);
        const auto label="decision "+std::to_string(id);
        require(r.handled && !r.choices.empty(),label+" has no native reply");
        for (auto& choice:r.choices) {
            const auto& a=choice.reply;
            require(a.respond_id()==id && a.src_id()==0,label+" address");
            require(std::set<int>(a.card_ids().begin(),a.card_ids().end()).size()==a.card_ids_size(),label+" repeated card");
            for (int c:a.card_ids()) require(p.checkOneHandCard(c)==GE_SUCCESS || p.checkOneCoverCard(c)==GE_SUCCESS,label+" ownership");
            for (int dst:a.dst_ids()) require(dst>=0 && dst<size,label+" target");
            if (id==JING_HUA_SHUI_YUE || id==CHEN_LUN_XIE_ZOU_QU)
                require(a.card_ids_size()==2 && getCardByID(a.card_ids(0))->getElement()==getCardByID(a.card_ids(1))->getElement(),label+" matching elements");
            if (id==SHEN_ZHI_BI_HU) require(a.args(0)+a.args(1)<=ctx,label+" excessive prevention");
            if (id==CHONG_NENG) require(a.card_ids_size()==4 && a.args(1)==4 && a.args(2)<=4,label+" charge cost");
            if (id==DOU_SHEN_TIAN_QU) require(a.card_ids_size()==5,label+" discarded to three");
            if (id==JIN_DUAN_ZHI_LI) require(a.card_ids_size()==hand.size(),label+" entire hand");
        }
        if (id==SHUI_YING) require(r.choices.size()==15,label+" four water cards");
        if (id==BAI_GUI_YE_XING) {
            require(!r.optional && r.choices.size()==size*(size-1)/2,label+" fire exemptions");
            require(t.choices(id,0).choices.size()==size,label+" single target");
        }
        if (id==CHONG_NENG) {
            std::set<int> draws;
            for (auto& row:r.choices) draws.insert(row.reply.args(2));
            require(draws==std::set<int>({0,1,2,3,4}),label+" draw range");
        }
        if (id==SHUANG_CHONG_HUI_XIANG)
            for (auto& row:r.choices) require(row.reply.dst_ids(0)!=ctx,label+" original target");
        if (id==FU_WEN_GAI_ZAO_TOKEN) require(!r.optional && r.choices.size()==4,label+" allocation");
        ++decisions;
    }
    std::cout<<size/2<<"v"<<size/2<<": "<<decisions<<" response steps verified\n";
}

Action findAction(Table& t,int skill,const std::function<bool(const Action&)>& matches) {
    for (auto& row:localSkillActions(t.game,t.player(),ACTION_ANY,false))
        if (row.action.action_id()==skill && matches(row.action)) return row.action;
    throw std::runtime_error("no legal action "+std::to_string(skill));
}

using TargetSets = std::set<Cards>;
enum class Seats { any, others, ally, teammate, opponent, otherThanHit };

TargetSets singles(Table& t, int actor, Seats rule, int hit=-1) {
    TargetSets expected;
    for (int seat=0;seat<t.game.getGameMaxPlayers();++seat) {
        const bool same=t.player(seat).getColor()==t.player(actor).getColor();
        if (rule==Seats::any || (rule==Seats::others && seat!=actor) || (rule==Seats::ally && same) ||
            (rule==Seats::teammate && same && seat!=actor) || (rule==Seats::opponent && !same) ||
            (rule==Seats::otherThanHit && seat!=hit)) expected.insert({seat});
    }
    return expected;
}

TargetSets actionTargets(const std::vector<LocalSkillAction>& actions,int skill,
                         std::function<bool(const Action&)> filter={}) {
    TargetSets result;
    for (const auto& row:actions) {
        const auto& a=row.action;
        if (a.action_id()==skill && (!filter || filter(a))) result.insert(Cards(a.dst_ids().begin(),a.dst_ids().end()));
    }
    return result;
}

void checkPrintedTargets(int size,int actor) {
    struct Rules {int role; Cards hand,any,teammates,opponents;};
    const std::vector<Rules> roles{
        {3,{92},{302,303},{},{}}, {4,{46},{},{},{407}}, {6,{11,13},{601},{},{}},
        {7,{54,32},{701},{},{}}, {8,{0,5},{},{},{}}, {108,{0,5},{},{},{805}},
        {9,{0,5},{905},{},{}}, {10,{5},{},{},{}},
        {11,{82,140,100,55,125},{1101,1103,1104,1105,1106,1107},{},{}},
        {12,{},{},{1202},{}}, {13,{0,1,2},{1304},{},{}}, {14,{},{1403},{},{}},
        {15,{32,5},{},{1503},{}}, {16,{62,55},{1605},{1601,1602,1604},{}},
        {17,{0,5,22,27,32},{1702},{},{}}, {18,{5,27},{},{},{}},
        {21,{},{},{},{2101}}, {22,{45,47,5},{2201,2202,2207},{},{}},
        {23,{57},{2301,2302,2351},{},{}}, {24,{5},{},{},{}},
        {28,{0,5},{2809},{},{}}, {30,{22,23},{3001,3002},{},{3006}},
        {31,{},{3102},{},{}}, {33,{0,5},{},{3304},{}}, {34,{},{},{},{}}
    };
    for (const auto& spec:roles) {
        Table t(spec.role,size,actor);
        auto& p=t.player(actor);
        p.addHandCards(spec.hand.size(),spec.hand);
        p.setGem(1); p.setCrystal(1);
        p.setToken(0,p.getTokenMax(0)); p.setToken(1,p.getTokenMax(1));
        p.setTap(spec.role==9 || spec.role==16 || spec.role==23 || spec.role==33);
        for (int s=0;s<size;++s) t.player(s).addCrossNum(2);
        t.game.getTeamArea()->setGem(p.getColor(),2);
        if (spec.role==34) for (int s=0;s<size;++s) t.player(s).setCrystal(1);
        const auto actions=localSkillActions(t.game,p,ACTION_ANY,false);
        const auto all=singles(t,actor,Seats::any), friends=singles(t,actor,Seats::teammate), foes=singles(t,actor,Seats::opponent);
        const auto check=[&](int skill,const TargetSets& expected,std::function<bool(const Action&)> filter={}) {
            require(actionTargets(actions,skill,filter)==expected,"target set for skill "+std::to_string(skill)+", actor "+std::to_string(actor));
        };
        for (int skill:spec.any) check(skill,all);
        for (int skill:spec.teammates) check(skill,friends);
        for (int skill:spec.opponents) check(skill,foes);
        const auto mode=[](int n) { return [n](const Action& a){return a.args_size() && a.args(0)==n;}; };
        if (spec.role==10) check(CHENG_JIE,singles(t,actor,Seats::others));
        if (spec.role==15) {
            check(SHEN_SHENG_LING_YU,friends,mode(0));
            check(SHEN_SHENG_LING_YU,all,mode(1));
        }
        if (spec.role==24) check(DAO_NI_ZHI_DIE,all,mode(1));
        if (spec.role==33) {
            check(SHENG_MING_JIE_JIE,friends,[](const Action& a){return a.card_ids_size()==0;});
            check(SHENG_MING_JIE_JIE,friends,[](const Action& a){return a.card_ids_size()==2;});
        }
        if (spec.role==6 || spec.role==7 || spec.role==8 || spec.role==108 || spec.role==11 ||
            spec.role==17 || spec.role==18 || spec.role==34) {
            TargetSets two,three,anyPair,distinct,enemyPairs,mixed;
            for (int a=0;a<size;++a) for (int b=0;b<size;++b) {
                anyPair.insert({a,b});
                if (a!=b) distinct.insert({a,b});
                if (t.player(b).getColor()==p.getColor()) mixed.insert({a,b});
                if (a>=b) continue;
                two.insert({a,b});
                if (foes.count({a}) && foes.count({b})) enemyPairs.insert({a,b});
                for (int c=b+1;c<size;++c) three.insert({a,b,c});
            }
            TargetSets upToTwo=all; upToTwo.insert(two.begin(),two.end());
            TargetSets upToThree=upToTwo; upToThree.insert(three.begin(),three.end());
            if (spec.role==6) {
                check(ZHI_YU_ZHI_GUANG,upToThree);
                check(SHENG_LIAO,distinct,[](const Action& a){return a.args_size()==2;});
            }
            if (spec.role==7) check(TIAN_SHI_ZHU_FU,upToTwo);
            if (spec.role==8 || spec.role==108) {
                check(HUI_MIE_FENG_BAO,enemyPairs);
                if (spec.role==8) check(MO_BAO_CHONG_JI,enemyPairs);
                check(MO_DAN_RONG_HE,{{p.getPre()->getID()},{p.getPost()->getID()}});
            }
            if (spec.role==11) check(BING_DONG,anyPair);
            if (spec.role==17) {
                upToThree.insert(Cards{});
                check(SHENG_JIE_FA_DIAN,upToThree,[](const Action& a){return a.card_ids_size()==5;});
            }
            if (spec.role==18) { check(FENG_XING,distinct); check(LEI_MING,distinct); }
            if (spec.role==34) check(XUE_RAN_QIANG_WEI,mixed);
        }
    }
    struct ResponseRule { int role,skill,context; Seats seats; };
    const ResponseRule responses[]={
        {6,BING_SHUANG_DAO_YAN,0,Seats::any},{7,TIAN_SHI_JI_BAN,0,Seats::any},
        {15,SHEN_SHENG_QI_YUE,0,Seats::teammate},{17,FA_SHU_FAN_TAN,0,Seats::any},
        {18,BAI_GUI_YE_XING,0,Seats::any},{19,JIAN_QI_ZHAN,(actor+1)%size,Seats::otherThanHit},
        {24,DIAO_LING,TYPE_MAGIC,Seats::any},{26,MO_YAN,0,Seats::any},
        {27,SHUANG_CHONG_HUI_XIANG,(actor+1)%size,Seats::otherThanHit},{29,HUAN_YING_XING_CHEN,0,Seats::any},
        {30,MO_NENG_FAN_ZHUAN,0,Seats::opponent},{31,CHEN_LUN_XIE_ZOU_QU,0,Seats::opponent},
        {32,YUAN_SU_SHE_JI_HIT,1,Seats::any},{32,YUAN_SU_SHE_JI_HIT,2,Seats::any},
        {32,JING_LING_MI_YI,0,Seats::any},{32,DONG_WU_HUO_BAN,0,Seats::any},
        {33,HEI_AN_JI_LI,0,Seats::any},{34,XUE_QI_PING_ZHANG,0,Seats::opponent},
        {36,SHOU_HUN_JING_JIE,-1,Seats::any},{37,SHENG_XIE_MISS,0,Seats::teammate}
    };
    for (const auto& rule:responses) {
        Table t(rule.role,size,actor);
        auto& p=t.player(actor);
        p.addHandCards(2,{0,1}); p.setGem(1); p.addCrossNum(2); p.setTap(true);
        p.setToken(0,p.getTokenMax(0)); p.setToken(1,p.getTokenMax(1));
        Command cmd; cmd.set_respond_id(rule.skill);
        if (rule.context>=0) cmd.add_args(rule.context);
        TargetSets found;
        for (const auto& row:localSkillResponses(t.game,p,cmd).choices) {
            const auto& reply=row.reply;
            if (reply.dst_ids_size()==0 || (rule.skill==DONG_WU_HUO_BAN && reply.args(0)!=2)) continue;
            found.insert(Cards(reply.dst_ids().begin(),reply.dst_ids().end()));
            if (rule.skill==JIAN_QI_ZHAN) require(reply.args(1)>=1 && reply.args(1)<=3,"sword qi cost");
        }
        require(found==singles(t,actor,rule.seats,rule.context),"response target set "+std::to_string(rule.skill));
    }
}

void resolveSpell(Table& t,int skill,Cards targets,Cards cost={}) {
    auto action=findAction(t,skill,[&](const Action& a) {
        return Cards(a.dst_ids().begin(),a.dst_ids().end())==targets &&
               Cards(a.card_ids().begin(),a.card_ids().end())==cost;
    });
    int step=STEP_INIT;
    for (int pass=0;step!=STEP_DONE;++pass) {
        require(pass<12,"unfinished spell "+std::to_string(skill));
        const int result=t.player().p_magic_skill(step,&action);
        require(result==GE_SUCCESS || result==GE_URGENT,"spell resolution "+std::to_string(skill));
        t.settle();
    }
    for (const auto& msg:t.notices) if (msg.skill_id()==skill && msg.src_id()==0 &&
        Cards(msg.dst_ids().begin(),msg.dst_ids().end())==targets) return;
    throw std::runtime_error("spell did not announce chosen targets for "+std::to_string(skill));
}

void resolveTargetEffects(int size) {
    for (int damage=0;damage<size;++damage) for (int heal=0;heal<size;++heal) {
        Table t(11,size);
        t.player().addHandCards(1,{140});
        resolveSpell(t,BING_DONG,{damage,heal},{140});
        for (int s=0;s<size;++s) {
            require(t.player(s).getHandCardNum()==(s==damage),"ice damage recipient");
            require(t.player(s).getCrossNum()==(s==heal),"ice heal recipient");
        }
    }
    for (bool bleeding:{false,true}) {
        Table t(23,size);
        t.player().setTap(bleeding);
        if (bleeding) t.player().addHandCards(3,{22,23,24});
        resolveSpell(t,TONG_SHENG_GONG_SI,{0});
        const int boundMax=bleeding ? 7 : 4;
        require(t.player().getHandCardMax()==boundMax && t.player().getHandCardNum()==(bleeding ? 5 : 2),
                "binding self pays first and changes hand limit once");
        require(t.player().checkExclusiveEffect(EX_TONG_SHENG_GONG_SI)==GE_SUCCESS,"self carries binding");
        t.answer=[&](int seat,const Command& cmd) {
            if (cmd.respond_id()!=XUE_ZHI_AI_SHANG) return Respond{};
            TargetSets offered;
            Respond chosen;
            for (const auto& row:t.choices(XUE_ZHI_AI_SHANG).choices) if (row.reply.dst_ids_size()) {
                offered.insert({row.reply.dst_ids(0)});
                if (row.reply.dst_ids(0)==1) chosen=row.reply;
            }
            require(seat==0 && offered==singles(t,0,Seats::others),"only current holder is excluded from transfer");
            return chosen;
        };
        int step=STEP_INIT;
        require(t.player().p_boot(step,0)==GE_URGENT,"blood sorrow pays damage");
        t.settle();
        require(t.player().p_boot(step,0)==GE_URGENT && step==STEP_DONE,"blood sorrow transfers binding");
        t.settle();
        require(t.player().getHandCardMax()==boundMax && t.player(1).getHandCardMax()==boundMax &&
                t.player().checkExclusiveEffect(EX_TONG_SHENG_GONG_SI)!=GE_SUCCESS &&
                t.player(1).checkExclusiveEffect(EX_TONG_SHENG_GONG_SI)==GE_SUCCESS,"enemy binding ownership and limits");
    }
    Table sage(17,size);
    sage.player().setGem(1); sage.player().addHandCards(2,{0,5});
    resolveSpell(sage,MO_DAO_FA_DIAN,{0},{0,5});
    require(sage.player().getHandCardNum()==2 && !sage.player().getGem(),"codex self takes both hits");

    Table fire(30,size);
    fire.game.getTeamArea()->setMorale(RED,10); fire.game.getTeamArea()->setMorale(BLUE,14);
    fire.player().setToken(0,1); fire.player().addHandCards(2,{22,23});
    resolveSpell(fire,TIAN_HUO_DUAN_KONG,{2},{22,23});
    require(fire.player().getHandCardNum()==4 && fire.player(2).getHandCardNum()==4 &&
            !fire.player().getToken(0),"inferior morale increases damage on ally and caster");

    for (int crystalOwner:{-1,0,2}) {
        Table t(34,size);
        t.player().setToken(0,2);
        const int victim=crystalOwner<0 ? 1 : crystalOwner;
        auto& target=t.player(victim);
        if (crystalOwner>=0) target.setCrystal(1);
        target.addCrossNum(2);
        resolveSpell(t,XUE_RAN_QIANG_WEI,crystalOwner<0 ? Cards{victim} : Cards{victim,crystalOwner});
        require(!target.getCrossNum() && !target.getCrystal() && target.getGem()==(crystalOwner>=0) &&
                !t.player().getToken(0),"rose heals and stone settled on selected seats");
    }
    Table barrier(33,size);
    auto& master=barrier.player();
    master.setTap(true); master.setCrystal(1); master.addHandCards(2,{0,5});
    barrier.player(2).addHandCards(1,{22});
    resolveSpell(barrier,SHENG_MING_JIE_JIE,{2},{0,5});
    require(!master.tapped() && master.getToken(0)==1 && !master.getEnergy() && !master.getHandCardNum() &&
            !barrier.player(2).getHandCardNum() && !barrier.player(2).getGem() && !barrier.player(2).getCrossNum(),
            "life barrier pays the cards, resets and makes the chosen teammate discard");

    Table red(28,size);
    red.player().addCrossNum(3);
    const Cards recipients=size==4 ? Cards{2} : Cards{4,2};
    const Cards amounts=size==4 ? Cards{3} : Cards{1,2};
    red.answer=[&](int,const Command& cmd) {
        if (cmd.respond_id()!=XUE_XING_DAO_YAN) return Respond{};
        for (const auto& row:red.choices(XUE_XING_DAO_YAN).choices) {
            const auto& r=row.reply;
            if (Cards(r.dst_ids().begin(),r.dst_ids().end())==recipients &&
                Cards(r.args().begin(),r.args().end())==amounts) return r;
        }
        throw std::runtime_error("missing red prayer distribution");
    };
    int step=STEP_INIT;
    require(red.player().p_boot(step,0)==GE_URGENT,"red prayer activation");
    require(!red.player(2).getCrossNum() && !red.player().getToken(0),"red prayer cost precedes distribution");
    red.settle();
    require(red.player().p_boot(step,0)==GE_SUCCESS && step==STEP_DONE,"red prayer completes after damage");
    require(!red.player().getCrossNum() && red.player().getHandCardNum()==3 && red.player().getToken(0)==1,
            "red prayer pays total distributed");
    for (size_t i=0;i<recipients.size();++i)
        require(red.player(recipients[i]).getCrossNum()==std::min(amounts[i],red.player(recipients[i]).getCrossMax()),
                "red prayer recipient order");

    Table sword(19,size);
    sword.player().setToken(0,5);
    step=STEP_INIT;
    sword.player().p_before_turn_begin(step,0);
    sword.answer=[&](int,const Command& cmd) {
        if (cmd.respond_id()==JIAN_QI_ZHAN)
            for (const auto& row:sword.choices(JIAN_QI_ZHAN,cmd.args(0)).choices)
                if (row.reply.dst_ids(0)==0 && row.reply.args(1)==3) return row.reply;
        return Respond{};
    };
    CONTEXT_TIMELINE_2_HIT hit{};
    hit.attack.srcID=0; hit.attack.dstID=1; hit.attack.isActive=true;
    step=STEP_INIT;
    sword.player().p_timeline_2_hit(step,&hit);
    sword.settle();
    require(sword.player().getHandCardNum()==3 && !sword.player(1).getHandCardNum() &&
            sword.player().getToken(0)==sword.player().getTokenMax(0)-3,"sword qi may hit self, excludes original target");
}

void vigilanceDuringBoot(int size) {
    for (int cards:{1,2}) {
        Table t(5,size,0,36);
        t.game.m_currentPlayerID=0;
        t.player().addHandCards(cards,cards==1 ? Cards{22} : Cards{22,23});
        t.player().setGem(1); t.player(1).setToken(1,1);
        t.player(2).addHandCards(1,{25});
        const int chosen=cards==1 ? 2 : 0;
        int prompts=0;
        t.answer=[&](int seat,const Command& cmd) {
            if (cmd.respond_id()==QIAN_XING) {
                Respond r; r.set_src_id(seat); r.set_respond_id(QIAN_XING); r.add_args(1);
                return r;
            }
            if (cmd.respond_id()!=SHOU_HUN_JING_JIE) return Respond{};
            ++prompts;
            TargetSets actual;
            Respond reply;
            for (const auto& row:localSkillResponses(t.game,t.player(seat),cmd).choices) {
                const int dst=row.reply.dst_ids(0);
                actual.insert({dst});
                if (dst==chosen) reply=row.reply;
            }
            auto expected=singles(t,1,Seats::any);
            if (cards==1) expected.erase({0});
            require(actual==expected,"only the hero tapping from a one-card boot is protected");
            return reply;
        };
        t.game.pushGameState(new StateBoot);
        for (int i=0;t.game.topGameState()->state!=STATE_ACTION_PHASE;++i) {
            require(i<100,"vigilance opening phase");
            const int r=t.game.resolveTopState();
            require(r==GE_SUCCESS || r==GE_URGENT || r==GE_TIMEOUT,"vigilance after boot response");
        }
        require(prompts==1 && t.player().tapped() && t.player(1).tapped() &&
                t.player().getHandCardNum()==1 && t.player(2).getHandCardNum()==(cards==2),
                "vigilance discards from the selected legal character");
    }
}

void swordmasterFollowUps(int size) {
    Table t(1,size);
    auto& sword = dynamic_cast<JianSheng&>(t.player());
    sword.setGem(2);
    sword.addHandCards(4,{0,1,2,3});
    int step = STEP_INIT;
    sword.p_after_attack(step,0);
    require(sword.v_additional_action(JIAN_YING)==GE_SUCCESS &&
        !sword.canFollowUpWithAttack(JIAN_YING) && !sword.canFollowUpWithAttack(LIAN_XU_JI) &&
        sword.getGem()==2,"four spells: optional shadow offered but AI keeps its gem");

    sword.addHandCards(1,{140});
    require(sword.canFollowUpWithAttack(JIAN_YING) && !sword.canFollowUpWithAttack(LIAN_XU_JI),
        "water attack qualifies for shadow alone");
    sword.addExclusiveEffect(EX_TIAO_XIN);
    require(!sword.canFollowUpWithAttack(JIAN_YING),"taunt leaves no legal target");
    sword.removeExclusiveEffect(EX_TIAO_XIN);
    sword.addHandCards(1,{67});
    require(sword.canFollowUpWithAttack(LIAN_XU_JI),"wind pursuit can use a real wind attack");
    t.game.pushGameState(new StateAdditionalAction(0));
    require(sword.p_additional_action(LIAN_XU_JI)==GE_SUCCESS && sword.v_attack(67,1)==GE_SUCCESS &&
        sword.v_attack(140,1)!=GE_SUCCESS && sword.getGem()==2,"free pursuit is wind-only");
    sword.removeHandCards(1,{67});
    require(sword.canFollowUpWithAttack(JIAN_YING),"shadow checks the new quota after wind pursuit");
    sword.setGem(0);
    require(!sword.canFollowUpWithAttack(JIAN_YING),"no shadow at zero energy");
    sword.setGem(2);
    sword.setCrystal(1);
    t.game.pushGameState(new StateAdditionalAction(0));
    require(sword.p_additional_action(JIAN_YING)==GE_SUCCESS && sword.getGem()==2 &&
        sword.getCrystal()==0 && sword.v_attack(140,1)==GE_SUCCESS &&
        !sword.canFollowUpWithAttack(JIAN_YING),"pay one crystal and play water after wind pursuit");
}

void angelDispelChoices(int size) {
    Table table(7,size);
    auto& angel=table.player();
    angel.setGem(1); angel.setCrystal(1);
    auto& ally=table.player(2);
    auto& enemy=table.player(1);
    angel.addBasicEffect(0,0);    // Saint Shield on the caster.
    ally.addBasicEffect(54,0);    // Angel Wall on a teammate.
    enemy.addBasicEffect(4,0);    // Poison on an opponent.
    auto choices=table.choices(TIAN_SHI_ZHI_GE);
    require(choices.optional && choices.choices.size()==6,"both payments remain available for each legal effect");
    for (const auto& option:choices.choices)
        require(option.priority<0,"skip angel song when removal would help the opposing team");
    for (int card:{3,4,45,66,87,110,133})
        require(basicEffectRemovalPriority(true,card)>0 && basicEffectRemovalPriority(false,card)<0,
            "weaken, poison and all five seals use the affected character's side");
    for (int card:{0,54,62,55})
        require(basicEffectRemovalPriority(true,card)<0 && basicEffectRemovalPriority(false,card)>0,
            "shields, angel wall and both blessings are beneficial to the bearer");

    table.answer=[&](int seat,const Command& cmd) {
        const auto options=localSkillResponses(table.game,table.player(seat),cmd);
        const LocalSkillReply* best=nullptr;
        for (const auto& row:options.choices)
            if ((!options.optional || row.priority>0) && (!best || row.priority>best->priority)) best=&row;
        return best ? best->reply : Respond{};
    };
    int step=STEP_INIT;
    angel.p_before_turn_begin(step,0);
    table.settle();
    require(angel.getEnergy()==2 && ally.checkBasicEffectByCard(54)==GE_SUCCESS && angel.getCrossNum()==0,
        "skip keeps energy and ally shield without triggering a heal");

    ally.addBasicEffect(3,1);
    step=STEP_INIT;
    angel.p_before_turn_begin(step,0);
    table.settle();
    require(ally.checkBasicEffectByCard(3)!=GE_SUCCESS && ally.checkBasicEffectByCard(54)==GE_SUCCESS &&
        enemy.checkBasicEffectByCard(4)==GE_SUCCESS && angel.getCrystal()==0 && angel.getGem()==1 &&
        angel.getCrossNum()==1,"cleanse the debuff among two effects on the same ally, pay crystal, resolve bond once");
    enemy.addBasicEffect(1,1);
    step=STEP_INIT;
    angel.p_before_turn_begin(step,0);
    table.settle();
    require(enemy.checkBasicEffectByCard(1)!=GE_SUCCESS && angel.getGem()==0 &&
        angel.checkBasicEffectByCard(0)==GE_SUCCESS && ally.checkBasicEffectByCard(54)==GE_SUCCESS,
        "with only a gem, remove the enemy shield while preserving both allied shields");
}

void defensiveTransfers(int size) {
    Table red(28,size);
    red.player().addCrossNum(3);
    for (int t=2;t<size;t+=2) red.player(t).addCrossNum(2);
    auto options=red.choices(XUE_XING_DAO_YAN);
    require(options.optional && !options.choices.empty(),"prayer remains a voluntary legal transfer");
    for (const auto& row:options.choices)
        require(row.priority<0,"prayer skips allocations to full teammates");
    red.player(size-2).subCrossNum(1);
    options=red.choices(XUE_XING_DAO_YAN);
    int fitting=0;
    for (const auto& row:options.choices) {
        if (row.priority<=0) continue;
        ++fitting;
        require(row.reply.dst_ids_size()==1 && row.reply.dst_ids(0)==size-2 && row.reply.args(0)==1,
            "prayer pays only for a share the recipient can gain");
    }
    require(fitting==1,"one usable prayer allocation");
    red.player().subCrossNum(2);
    red.player().addHandCards(6,{0,1,2,3,4,5});
    red.game.getTeamArea()->setMorale(red.player().getColor(),1);
    for (const auto& row:red.choices(XUE_XING_DAO_YAN).choices)
        require(row.priority<0,"skip prayer that would lose the team's last morale before delivery");

    Table archer(37,size);
    archer.player().addCrossNum(3); archer.player().setToken(0,2);
    for (int t=2;t<size;t+=2) archer.player(t).addCrossNum(2);
    options=archer.choices(SHENG_LIU_XING_ATK);
    require(options.optional && options.choices.size()==size_t(size),"meteor offers both payments and all friendly targets");
    for (const auto& row:options.choices) require(row.priority<0,"meteor keeps resources when nobody can gain healing");
    archer.player().subCrossNum(1);
    archer.player(size-2).subCrossNum(1);
    for (const auto& row:archer.choices(SHENG_LIU_XING_ATK).choices) {
        const bool useful=row.reply.dst_ids(0)==size-2 || (row.reply.dst_ids(0)==0 && row.reply.args(0)==2);
        require((row.priority>0)==useful,"meteor can heal self with faith or transfer healing to a teammate");
    }
}

void restrictedExtraAttacks(int size) {
    Table swordsman(9,size);
    auto& blade = dynamic_cast<MoJian&>(swordsman.player());
    int step = STEP_INIT;
    blade.p_before_turn_begin(step,0);
    blade.addHandCards(2,{91,140});
    require(blade.validateAttack(91,1,true,true)==GE_SUCCESS && blade.validateAttack(140,1,true,true)!=GE_SUCCESS,
        "Asura follow-up requires a fire attack");
    blade.addAction(ACTION_ATTACK,XIU_LUO_LIAN_ZHAN);
    swordsman.game.pushGameState(new StateAdditionalAction(0));
    require(blade.p_additional_action(XIU_LUO_LIAN_ZHAN)==GE_SUCCESS && blade.v_attack(140,1,true)!=GE_SUCCESS &&
        blade.validateAttack(140,1,true,false)==GE_SUCCESS,"blessing after Asura permits a water attack");

    Table archer(26,size,0,21);
    auto& bow = dynamic_cast<MoGong&>(archer.player());
    bow.p_before_turn_begin(step,0);
    bow.addAction(ACTION_ATTACK,DUO_CHONG_SHE_JI);
    bow.addCoverCards(1,{91});
    require(!bow.canStartMultiShot(),"fire cover cannot pay for multishot");
    bow.removeCoverCards(1,{91});
    bow.addCoverCards(1,{67});
    CONTEXT_TIMELINE_1 previous{};
    previous.attack.srcID=0; previous.attack.dstID=1; previous.attack.isActive=true;
    step=STEP_INIT;
    require(bow.p_timeline_1(step,&previous)==GE_SUCCESS,"record previous attack target");
    bow.addExclusiveEffect(EX_TIAO_XIN);
    require(!bow.canStartMultiShot(),"sole target is the previous target");
    bow.removeExclusiveEffect(EX_TIAO_XIN);
    require(bow.canStartMultiShot(),"legal wind cover and a different enemy");
    archer.game.pushGameState(new StateAdditionalAction(0));
    require(bow.p_additional_action(DUO_CHONG_SHE_JI)==GE_SUCCESS &&
        bow.v_attack(39,1,false)!=GE_SUCCESS && bow.v_attack(39,3,false)==GE_SUCCESS,
        "playing multishot enforces the same target restrictions");
}

void casts(int size) {
    Table thief(12,size);
    auto& rogue=thief.player();
    rogue.addHandCards(3,{129,130,131});
    std::set<int> elements;
    for (auto& row:localSkillActions(thief.game,rogue,ACTION_ANY,false)) if (row.action.action_id()==QI_ZHA) {
        const auto& a=row.action;
        const int element=getCardByID(a.args(0))->getElement();
        require(a.card_ids_size()==(element==ELEMENT_DARKNESS ? 3 : 2),"fraud cost");
        elements.insert(element);
    }
    require(elements.size()==7,"fraud declared elements");
    auto dark=findAction(thief,QI_ZHA,[](const Action& a){ return a.card_ids_size()==3; });
    int step=STEP_INIT;
    require(rogue.p_attack_skill(step,&dark)==GE_URGENT && step==STEP_DONE,"fraud engine cast");

    Table holy(37,size);
    auto& bow=holy.player();
    require(bow.getCrystal()==2 && bow.getToken(1)==1,"holy bow initial resources");
    bow.addHandCards(4,{129,130,131,132});
    auto tempest=findAction(holy,SHENG_XIE_JU_BAO,[](const Action&){return true;});
    require(tempest.card_ids_size()==2 && getCardByID(tempest.args(0))->getProperty()==PROPERTY_HOLY,"holy fate and physical cost");
    step=STEP_INIT;
    require(bow.p_magic_skill(step,&tempest)==GE_URGENT,"holy tempest cast");
    bow.setTap(true); bow.addCrossNum(3);
    auto burst=findAction(holy,SHENG_GUANG_BAO_LIE,[](const Action& a){return a.args(0)==2;});
    step=STEP_INIT;
    require(bow.p_magic_skill(step,&burst)==GE_URGENT && bow.getCrossNum()==2 &&
            holy.player(burst.dst_ids(0)).getCrossNum()==1 && bow.getToken(0)==1,"holy burst healing");
    auto strike=findAction(holy,SHENG_GUANG_BAO_LIE,[](const Action& a){return a.args(0)==1 && a.args(1)==2 && a.dst_ids_size()==2;});
    step=STEP_INIT;
    require(bow.p_magic_skill(step,&strike)==GE_URGENT && bow.getCrossNum()==0 && bow.getToken(0)==1,"holy burst attack cost");

    Table cannon(37,size);
    auto& archer=cannon.player();
    auto* teams=cannon.game.getTeamArea();
    teams->setMorale(RED,9); teams->setMorale(BLUE,11); teams->setCup(RED,4);
    archer.setTap(true); archer.setToken(0,5);
    for (auto& row:localSkillActions(cannon.game,archer,ACTION_ANY,false))
        require(row.action.action_id()!=HUI_GUANG_PAO,"cannon cannot underpay");
    archer.setToken(0,6);
    auto fire=findAction(cannon,HUI_GUANG_PAO,[](const Action& a){return a.args(0)==1;});
    // All seats at four, so the same native handler can finish without an intervening discard prompt.
    for (int i=0;i<size;++i) cannon.player(i).addHandCards(4,{4*i,4*i+1,4*i+2,4*i+3});
    step=STEP_INIT;
    require(archer.p_magic_skill(step,&fire)==GE_URGENT && archer.getToken(0)==0 && archer.getToken(1)==0,"cannon paid once");
    require(teams->getCup(RED)==5 && teams->getMorale(RED)==11 && cannon.game.topGameState()->state==STATE_GAME_OVER,"cannon fifth cup victory");

    Table witch(30,size);
    witch.player().setTap(true);
    witch.player().addHandCards(1,{125});
    auto fireAttack=findAction(witch,MO_NV_ZHI_NU_ATTACK,[](const Action&){return true;});
    step=STEP_INIT;
    require(witch.player().p_attack_skill(step,&fireAttack)==GE_URGENT,"flame form conversion");
}

void matchPerformance(int size) {
    Table table(12,size);
    auto& game = table.game;
    auto& actor = table.player();
    auto& ally = table.player(2);
    auto* team = game.getTeamArea();
    const int color = actor.getColor();
    team->setGem(color,4);
    game.gainTeamStones(0,1,1);
    require(game.performance[0].created==1 && team->getEnergy(color)==5,"credit only stones that fit");

    Action gift;
    gift.set_action_type(ACTION_SPECIAL_SKILL);
    gift.set_action_id(MAO_XIAN_ZHE_TIAN_TANG);
    gift.set_src_id(0); gift.add_dst_ids(2); gift.add_args(2); gift.add_args(0);
    int step = STEP_INIT;
    require(actor.v_special_skill(&gift)==GE_SUCCESS && actor.p_special_skill(step,&gift)==GE_SUCCESS,"resolve teammate refinement");
    require(ally.getGem()==2 && game.performance[0].refined==2 && game.performance[2].refined==0 &&
        game.performance[0].created==1,"gift counts once for its actor and does not create stones");
    game.gainPersonalStones(0,2,2,0);
    require(ally.getGem()==3 && game.performance[0].created==2,"capped personal grant credits its source");
    HARM hit{};
    hit.srcID=0; hit.point=3; hit.type=HARM_ATTACK;
    for (int target : {0,2,1}) game.observeDamage(target,hit);
    hit.type=HARM_NONE; game.observeDamage(1,hit);
    hit.type=HARM_MAGIC; hit.point=0; game.observeDamage(1,hit);
    game.gainCup(0);
    require(game.performance[0].damage==3 && game.performance[0].score()==10,"enemy damage and cup weighting");
    game.setStateUseCard(45,1,0,false,false);
    game.setStateResponseCard(46,1,0,false);
    require(game.lastPlayed[0].id==46 && game.lastPlayed[0].timing==CardTiming::response &&
        game.lastPlayed[1].id==-1,"response overwrites only the speaker's previous card");
}

void resourceDecisions(int size) {
    Table adventure(12,size);
    auto& actor = adventure.player();
    auto& ally = adventure.player(2);
    auto& team = *adventure.game.getTeamArea();
    const int side = actor.getColor();
    actor.addHandCards(3,{45,46,47});

    for (int gems=0; gems<=5; ++gems) {
        for (int crystals=0; gems+crystals<=5; ++crystals) {
            if (gems+crystals<3) continue;
            team.setGem(side,0);
            team.setCrystal(side,crystals);
            team.setGem(side,gems);
            const int leastGems = std::max(0,3-crystals);
            for (int spend=leastGems+1; spend<=std::min(gems,3); ++spend)
                require(synthesisPriority(team,actor,leastGems)>synthesisPriority(team,actor,spend),
                    "AI spends crystals first for every possible team inventory");
        }
    }
    team.setGem(side,2);
    team.setCrystal(side,2);
    const int basicCup = synthesisPriority(team,actor,1);
    const int unchargedAlly = refinementPriority(adventure.game,actor,ally,0,2);
    require(unchargedAlly>basicCup && unchargedAlly>refinementPriority(adventure.game,actor,ally,2,0),
        "charge a teammate with flexible costs and preserve gems");
    ally.setCrystal(1);
    require(refinementPriority(adventure.game,actor,ally,0,2)<basicCup,"existing energy reduces refinement value");
    ally.setCrystal(0);
    team.setCup(side,4);
    require(synthesisPriority(team,actor,1)>unchargedAlly,"take the fifth cup");
    require(refinementPriority(adventure.game,actor,ally,0,1)>refinementPriority(adventure.game,actor,ally,0,2),
        "leave three stones for a winning cup");
    team.setCup(side,0);
    team.setMorale(1-side,1);
    require(synthesisPriority(team,actor,1)>unchargedAlly,"try to take the opponent's last morale");
    for (int seat=0; seat<size; ++seat) {
        auto& player = adventure.player(seat);
        if (player.getColor()!=side) continue;
        const int toDraw = player.getHandCardMax() - 2 - player.getHandCardNum();
        player.addHandCards(toDraw,Cards(commonHand.begin(),commonHand.begin()+toDraw));
    }
    require(refinementPriority(adventure.game,actor,ally,0,2)>refinementPriority(adventure.game,actor,ally,0,1),
        "take the second crystal when no teammate has room for the winning cup draw");

    Table berserker(2,size);
    auto& fighter = berserker.player();
    auto& stock = *berserker.game.getTeamArea();
    stock.setGem(fighter.getColor(),2);
    stock.setCrystal(fighter.getColor(),2);
    fighter.addHandCards(3,{45,46,47});
    require(refinementPriority(berserker.game,fighter,fighter,2,0)>refinementPriority(berserker.game,fighter,fighter,1,1) &&
        refinementPriority(berserker.game,fighter,fighter,1,0)>refinementPriority(berserker.game,fighter,fighter,1,1),
        "a gem-only role takes usable gems without wasting a crystal");

    Table priest(6,size);
    auto& healer = priest.player();
    auto& pool = *priest.game.getTeamArea();
    pool.setGem(healer.getColor(),2);
    pool.setCrystal(healer.getColor(),2);
    require(synthesisPriority(pool,healer,1)>refinementPriority(priest.game,healer,healer,1,1),
        "an empty hand benefits from the three-card draw");
    healer.addHandCards(3,{45,46,47});
    require(refinementPriority(priest.game,healer,healer,1,1)>refinementPriority(priest.game,healer,healer,2,0) &&
        refinementPriority(priest.game,healer,healer,1,1)>refinementPriority(priest.game,healer,healer,0,2),
        "one gem and one crystal support the two different skill costs");
}

void crystalRefinement(int size) {
    // These role cards either spend general energy or count the energy left after a gem payment.
    for (int role : {1,3,4,5,6,7,11,12,14,15,16,18,19,20,21,24,25,26,27,28,29,30,32,33,34,35,37}) {
        Table table(12,size,0,1,role);
        auto& recipient = table.player(2);
        auto& stock = *table.game.getTeamArea();
        stock.setGem(recipient.getColor(),2);
        stock.setCrystal(recipient.getColor(),2);
        for (auto* actor : {&table.player(),&recipient}) {
            recipient.setGem(0);
            recipient.setCrystal(0);
            recipient.setTap(false);
            const auto score = [&](int gems, int crystals) {
                return refinementPriority(table.game,*actor,recipient,gems,crystals);
            };
            require(score(1,1)>score(1,0),"include a useful crystal for recipient "+std::to_string(role));
            if (role!=5 && role!=11) continue;
            require(score(1,1)>score(2,0) && score(1,1)>score(0,2),"keep damage and the activation gem");
            recipient.setGem(1);
            require(score(0,2)>score(2,0) && score(0,2)>score(0,1),"add damage with crystals once a gem is held");
            recipient.setGem(0);
            recipient.setCrystal(1);
            require(score(0,1)>score(0,2),"keep a personal slot for the activation gem");
            if (role==5) {
                recipient.setCrystal(0);
                recipient.setTap(true);
                require(score(0,2)>score(0,1),"crystals power active stealth even after the gem was spent");
                recipient.setCrystal(1);
                require(score(1,1)>score(0,2) && score(0,1)>score(0,2),"stealth still needs a gem for its next activation");
            }
        }
    }

    for (bool friendlyRose : {false,true}) {
        Table table(13,size,0,friendlyRose ? 1 : 34,friendlyRose ? 34 : 1);
        auto& mage = table.player();
        table.game.getTeamArea()->setGem(mage.getColor(),1);
        table.game.getTeamArea()->setCrystal(mage.getColor(),1);
        const auto mixed = refinementPriority(table.game,mage,mage,1,1);
        const auto gem = refinementPriority(table.game,mage,mage,1,0);
        require(friendlyRose ? mixed>gem : gem>mixed,"only an allied Blood Rose can convert this crystal");
    }
}

void score(int size) {
    Table t(31,size);
    auto& bard=t.player();
    require(bard.checkExclusiveEffect(EX_YONG_HENG_YUE_ZHANG)==GE_SUCCESS,"initial score owner");
    bard.setGem(1);
    t.answer=[&](int seat,const Command& cmd) {
        Respond reply;
        const int skill=cmd.respond_id();
        if (skill==XI_WANG_FU_GE_QU) {
            reply.set_respond_id(skill); reply.set_src_id(seat); reply.add_args(1); reply.add_dst_ids(2);
            return reply;
        }
        const auto rows=localSkillResponses(t.game,t.player(seat),cmd);
        for (auto& row:rows.choices) {
            const bool choice=skill==JI_ANG_KUANG_XIANG_QU_STONE ?
                row.reply.args(0)==1 && row.reply.args(1)==1 :
                skill==SHENG_LI_JIAO_XIANG_SHI_STONE ? row.reply.args(0)==0 :
                skill==SHENG_LI_JIAO_XIANG_SHI_2 ? row.reply.args(0)==2 : true;
            if (choice) return row.reply;
        }
        return reply;
    };
    int step=STEP_INIT;
    bard.p_boot(step,0);
    require(bard.getGem()==0 && t.player(2).checkExclusiveEffect(EX_YONG_HENG_YUE_ZHANG)==GE_SUCCESS,"score transferred");
    auto* team=t.game.getTeamArea(); team->setGem(RED,1); team->setCrystal(RED,1);
    step=STEP_INIT;
    require(bard.p_turn_begin_shiren(step,2)==GE_URGENT && bard.getToken(0)==1,"opening triggers talent");
    require(team->getGem(RED)==0 && team->getCrystal(RED)==0,"opening paid team stones");
    step=STEP_INIT;
    bard.p_turn_end(step,2);
    require(bard.checkExclusiveEffect(EX_YONG_HENG_YUE_ZHANG)==GE_SUCCESS && t.player(2).getCrossNum()==1 &&
            team->getGem(RED)==1 && bard.getToken(0)==2,"end score returns, holder gains heal and gem");
    step=STEP_INIT;
    bard.p_before_turn_begin(step,0);
    require(bard.getToken(0)==1,"storm prelude paid inspiration");
    team->setCrystal(RED,1);
    step=STEP_INIT;
    require(bard.p_turn_begin_shiren(step,0)==GE_URGENT && bard.getToken(0)==1,"bard triggers own score with talent disabled");
}

void moonCycle(int size) {
    const int coverCard=6;
    for (int target=0;target<size;++target) {
        Table t(35,size);
        auto& moon=t.player();
        moon.setTap(true);
        moon.addCoverCards(1,{coverCard});
        t.answer=[&](int seat,const Command& cmd) {
            if (cmd.respond_id()!=YUE_ZHI_LUN_HUI) return Respond{};
            require(seat==moon.getID(),"moon cycle decision belongs to the goddess");
            const auto options=t.choices(YUE_ZHI_LUN_HUI);
            std::set<int> targets;
            Respond chosen;
            for (const auto& row:options.choices) {
                const auto& r=row.reply;
                require(r.args(0)==1 && r.card_ids_size()==1 && r.card_ids(0)==coverCard &&
                        r.dst_ids_size()==1,"moon cycle spends one owned dark moon for one target");
                const int recipient=r.dst_ids(0);
                targets.insert(recipient);
                require((row.priority>0)==(t.player(recipient).getColor()==moon.getColor()),
                        "moon cycle AI prefers a friendly heal");
                if (recipient==target) chosen=r;
            }
            require(static_cast<int>(targets.size())==size && chosen.has_respond_id(),
                    "moon cycle must offer self, every ally and every opponent");
            return chosen;
        };
        int step=STEP_INIT;
        const int morale=t.game.getTeamArea()->getMorale(moon.getColor());
        require(moon.p_turn_end(step,moon.getID())==GE_URGENT,"moon cycle queued the cost");
        t.settle();
        for (int seat=0;seat<size;++seat)
            require(t.player(seat).getCrossNum()==(seat==target ? 1 : 0),"moon cycle healed wrong seat");
        require(moon.getCoverCardNum()==0 && !moon.tapped() &&
                t.game.getTeamArea()->getMorale(moon.getColor())==morale-1,"last dark moon settled");
        int activations=0;
        for (const auto& notice:t.notices) if (notice.skill_id()==YUE_ZHI_LUN_HUI) {
            ++activations;
            require(notice.src_id()==moon.getID() && notice.dst_ids_size()==1 && notice.dst_ids(0)==target,
                    "moon cycle animation must name the selected recipient");
        }
        require(activations==1,"moon cycle must announce the activation once");
    }

    Table t(35,size);
    auto& moon=t.player();
    moon.addCrossNum(1);
    const int newMoons=moon.getToken(0);
    t.answer=[&](int,const Command& cmd) {
        require(cmd.respond_id()==YUE_ZHI_LUN_HUI,"unexpected end-phase decision");
        const auto options=t.choices(YUE_ZHI_LUN_HUI);
        require(options.choices.size()==1,"only new moon is available without a dark moon");
        const auto& r=options.choices.front().reply;
        require(r.args(0)==2 && !r.dst_ids_size() && !r.card_ids_size(),"new moon has no target or card to select");
        return r;
    };
    int step=STEP_INIT;
    moon.p_turn_end(step,moon.getID());
    t.settle();
    require(moon.getCrossNum()==0 && moon.getToken(0)==newMoons+1,"moon cycle converts the goddess's own heal");
}

void reactions(int size) {
    int step=STEP_INIT;
    Table angel(7,size);
    angel.player().setGem(1); angel.player().setCrystal(1);
    angel.prefer(SHEN_ZHI_BI_HU,1);
    CONTEXT_LOSE_MORALE loss{};
    loss.dstID=2; loss.howMany=2; loss.harm.type=HARM_MAGIC; loss.harm.point=2;
    angel.player().p_lose_morale(step,&loss);
    require(loss.howMany==0 && angel.player().getEnergy()==0,"angel pays two stones for two morale");

    Table dancer(24,size);
    dancer.player().addCoverCards(2,{0,1});
    dancer.prefer(JING_HUA_SHUI_YUE);
    CONTEXT_TIMELINE_5 magic{};
    magic.dstID=1; magic.harm.srcID=2; magic.harm.type=HARM_MAGIC; magic.harm.point=2;
    step=STEP_INIT;
    require(dancer.player().p_timeline_5(step,&magic)==GE_URGENT && !magic.harm.point,"mirror cancels actual damage");
    dancer.settle();
    require(!dancer.player().getCoverCardNum() && dancer.player(1).getHandCardNum()==2,"mirror spends cocoons and deals two hits");

    Table spear(29,size);
    spear.player().p_before_turn_begin(step,0);
    spear.player().setTap(true); spear.player().setGem(1); spear.player().setCrystal(1);
    spear.player(1).addHandCards(1,{9});
    spear.prefer(QI_HEI_ZHI_QIANG,2);
    CONTEXT_TIMELINE_2_HIT hit{};
    hit.attack.srcID=0; hit.attack.dstID=1; hit.attack.isActive=true; hit.attack.cardID=129;
    hit.harm.type=HARM_ATTACK; hit.harm.point=2; hit.harm.srcID=0;
    step=STEP_INIT;
    require(spear.player().p_timeline_2_hit(step,&hit)==GE_SUCCESS && hit.harm.point==6 &&
        !spear.player().getEnergy(),"dark spear pays X and adds X+2");

    Table moon(35,size);
    moon.player().setCrystal(1); moon.player().addCoverCards(2,{6,7});
    moon.prefer(AN_YUE_ZHAN);
    step=STEP_INIT; hit.harm.point=2;
    require(moon.player().p_timeline_2_hit(step,&hit)==GE_URGENT && hit.harm.point==4,"dark moon adds two damage");
    moon.settle();
    require(!moon.player().getEnergy() && !moon.player().getCoverCardNum(),"dark moon pays energy and covers");

    Table witch(30,size);
    witch.player().setCrystal(1); witch.player().addHandCards(3,{5,22,34});
    witch.prefer(MO_NENG_FAN_ZHUAN);
    CONTEXT_TIMELINE_3 incoming{};
    incoming.dstID=0; incoming.harm.srcID=1; incoming.harm.type=HARM_MAGIC; incoming.harm.point=2;
    step=STEP_INIT;
    require(witch.player().p_timeline_3(step,&incoming)==GE_URGENT,"magic reversal selected");
    witch.settle();
    require(!witch.player().getHandCardNum() && !witch.player().getEnergy() &&
        witch.player(size-1).getHandCardNum()==2,"magic reversal discarded three and dealt two");

    Table beast(36,size);
    beast.player().setTap(true); beast.player().setToken(1,2);
    beast.player(1).addHandCards(2,{5,6});
    beast.prefer(NI_FAN_ZHAN,2);
    CONTEXT_TIMELINE_1 attack{};
    attack.attack=hit.attack; attack.harm=hit.harm;
    step=STEP_INIT;
    const int initial=beast.player().getToken(0);
    beast.player().p_timeline_1(step,&attack);
    require(!beast.player().getToken(1) && beast.player().getToken(0)==initial+2,"counter slash pays before hit");
    beast.game.setStateTimeline2Hit(129,1,0,attack.harm,true);
    beast.settle();
    require(!beast.player(1).getHandCardNum() && beast.game.getTeamArea()->getMorale(BLUE)==14,
        "counter slash replaces damage with discard and one morale loss");
}
}

#include "anniv_first_cases.h"

#include "anniv_variants.inc"

int main(int argc,char** argv) {
    try {
        require(argc==2,"supply cardDB.txt path");
        std::ifstream in(argv[1]);
        std::vector<std::unique_ptr<CardEntity>> cards;
        for (std::string line;std::getline(in,line);) {
            cards.emplace_back(new CardEntity(line));
            cardList[cards.back()->getID()]=cards.back().get();
        }
        require(cards.size()==CARDSUM,"load physical deck");
        for (int size:{4,6}) {
            exerciseAnnivVariants(size);
            anniversaryFirstScenarios(size);
            exerciseResponses(size); casts(size); score(size); matchPerformance(size); resourceDecisions(size); crystalRefinement(size); reactions(size); moonCycle(size);
            checkPrintedTargets(size,0); checkPrintedTargets(size,size-1);
            resolveTargetEffects(size);
            vigilanceDuringBoot(size);
            swordmasterFollowUps(size);
            restrictedExtraAttacks(size);
            angelDispelChoices(size);
            defensiveTransfers(size);
        }
        std::cout<<"PASS rules, costs, targets, score ownership and victory\n";
        return 0;
    } catch (const std::exception& error) { std::cerr<<error.what()<<'\n'; return 1; }
    catch (int error) { std::cerr<<"engine error "<<error<<'\n'; return 1; }
}
