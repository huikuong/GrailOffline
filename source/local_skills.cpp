#include "local_skills.h"
#include "role/AnniversaryHero.h"
#include "GameGrail.h"
#include <functional>

namespace {
using Ids = std::vector<int>;
using Groups = std::vector<Ids>;

Groups choose(const Ids& values, int min, int max) {
    Groups groups;
    Ids selected;
    std::function<void(size_t)> visit = [&](size_t next) {
        const int size = static_cast<int>(selected.size());
        if (size >= min) groups.push_back(selected);
        if (size >= max) return;
        for (size_t index = next; index < values.size(); ++index) {
            selected.push_back(values[index]);
            visit(index + 1);
            selected.pop_back();
        }
    };
    visit(0);
    return groups;
}

Groups one(const Ids& values) { return choose(values,1,1); }

Groups matchingElements(const Ids& cards, int min, int max) {
    Groups result;
    for (int element = ELEMENT_WIND; element <= ELEMENT_DARKNESS; ++element) {
        Ids matching;
        for (int card : cards)
            if (getCardByID(card)->getElement() == element) matching.push_back(card);
        if (static_cast<int>(matching.size()) < min) continue;
        auto groups = choose(matching,min,max);
        result.insert(result.end(),groups.begin(),groups.end());
    }
    return result;
}

Groups pairs(const Ids& first, const Ids& second, bool allowSame = false) {
    Groups groups;
    for (int left : first)
        for (int right : second)
            if (allowSame || left != right) groups.push_back({left,right});
    return groups;
}
}

int basicEffectRemovalPriority(bool friendly, int effectCard) {
    auto* card = getCardByID(effectCard);
    if (card->getName() == NAME_SHIELD || card->checkSpeciality(TIAN_SHI_ZHI_QIANG))
        return friendly ? -60 : 42;
    if (card->checkSpeciality(XUN_JIE_CI_FU) || card->checkSpeciality(WEI_LI_CI_FU))
        return friendly ? -60 : 36;
    if (card->getName() == NAME_WEAKEN)
        return friendly ? 48 : -60;
    for (int seal : {FENG_ZHI_FENG_YIN,SHUI_ZHI_FENG_YIN,HUO_ZHI_FENG_YIN,DI_ZHI_FENG_YIN,LEI_ZHI_FENG_YIN})
        if (card->checkSpeciality(seal)) return friendly ? 46 : -60;
    if (card->getName() == NAME_POISON)
        return friendly ? 32 : -60;
    return -60;
}

std::vector<LocalSkillAction> localSkillActions(GameGrail& game, PlayerEntity& player, int allowed, bool mayPass) {
    if (auto* hero = dynamic_cast<AnniversaryHero*>(&player)) return hero->legalActions(allowed,mayPass);
    std::vector<LocalSkillAction> options;
    Ids all, allies, friends, enemies;
    const int seat = player.getID();
    for (int target = 0; target < game.getGameMaxPlayers(); ++target) {
        all.push_back(target);
        if (game.getPlayerEntity(target)->getColor() != player.getColor()) enemies.push_back(target);
        else {
            allies.push_back(target);
            if (target != seat) friends.push_back(target);
        }
    }
    const auto handList = player.getHandCards();
    const Ids hand(handList.begin(),handList.end());
    const auto coverList = player.getCoverCards();
    const Ids cover(coverList.begin(),coverList.end());
    const Groups empty{{}}, any = one(all), enemy = one(enemies);
    const auto filter = [&](const std::function<bool(int,CardEntity&)>& accepts) {
        Ids result;
        for (int id : hand) if (accepts(id,*getCardByID(id))) result.push_back(id);
        return result;
    };
    const auto element = [&](int type) {
        return filter([&](int,CardEntity& card) { return card.getElement() == type; });
    };
    const auto magic = [&] {
        return filter([](int,CardEntity& card) { return card.getType() == TYPE_MAGIC; });
    };
    const auto labelled = [&](int skill) {
        return one(filter([&](int,CardEntity& card) { return card.checkSpeciality(skill); }));
    };
    const auto add = [&](int skill, const Groups& cards, const Groups& targets, const Ids& args = {},
                         const std::string& detail = "", int type = ACTION_MAGIC_SKILL) {
        network::Action action;
        action.set_action_type(type);
        action.set_action_id(skill);
        action.set_src_id(seat);
        for (int arg : args) action.add_args(arg);
        for (const auto& cost : cards) {
            action.clear_card_ids();
            for (int id : cost) action.add_card_ids(id);
            for (const auto& target : targets) {
                action.clear_dst_ids();
                for (int id : target) action.add_dst_ids(id);
                if (player.v_allow_action(&action,allowed,mayPass) != GE_SUCCESS) continue;
                const int valid = type == ACTION_MAGIC_SKILL ? player.v_magic_skill(&action) :
                    type == ACTION_ATTACK_SKILL ? player.v_attack_skill(&action) : player.v_special_skill(&action);
                if (valid == GE_SUCCESS) options.push_back({action,detail});
            }
        }
    };
    switch (player.getRoleID()) {
    case 3:
        add(SHAN_GUANG_XIAN_JING,labelled(SHAN_GUANG_XIAN_JING),any);
        add(JU_JI,empty,any);
        break;
    case 4:
        for (int skill : {FENG_ZHI_FENG_YIN,SHUI_ZHI_FENG_YIN,HUO_ZHI_FENG_YIN,DI_ZHI_FENG_YIN,LEI_ZHI_FENG_YIN})
            add(skill,labelled(skill),enemy);
        add(WU_XI_SHU_FU,empty,enemy);
        for (int target : all)
            for (const auto& effect : game.getPlayerEntity(target)->getBasicEffect())
                add(FENG_YIN_PO_SUI,{{effect.card}},{{target}});
        break;
    case 6:
        add(ZHI_LIAO_SHU,labelled(ZHI_LIAO_SHU),any);
        add(ZHI_YU_ZHI_GUANG,labelled(ZHI_YU_ZHI_GUANG),choose(all,1,3));
        add(SHENG_LIAO,empty,any,{3},"分配 3 治疗");
        add(SHENG_LIAO,empty,pairs(all,all),{2,1},"依次分配 2 / 1 治疗");
        add(SHENG_LIAO,empty,choose(all,3,3),{1,1,1},"各分配 1 治疗");
        break;
    case 7:
        add(TIAN_SHI_ZHI_QIANG,labelled(TIAN_SHI_ZHI_QIANG),any);
        for (int target : all)
            for (const auto& effect : game.getPlayerEntity(target)->getBasicEffect())
                add(FENG_ZHI_JIE_JING,one(element(ELEMENT_WIND)),{{target}},{effect.card},
                    "解除效果牌 #" + std::to_string(effect.card));
        add(TIAN_SHI_ZHU_FU,one(element(ELEMENT_WATER)),choose(all,1,2));
        break;
    case 8:
    case 108:
        add(player.getRoleID() == 8 ? MO_BAO_CHONG_JI : SP_MO_BAO_CHONG_JI,one(magic()),
            player.getRoleID() == 8 ? choose(enemies,2,2) : enemy);
        add(MO_DAN_RONG_HE,one(filter([](int,CardEntity& card) {
            return card.getElement() == ELEMENT_FIRE || card.getElement() == ELEMENT_EARTH;
        })),enemy);
        add(HUI_MIE_FENG_BAO,empty,choose(enemies,2,2));
        break;
    case 9:
        add(AN_YING_LIU_XING,choose(magic(),2,2),any);
        break;
    case 10:
        add(HUI_YAO,one(element(ELEMENT_WATER)),empty);
        add(CHENG_JIE,one(magic()),any);
        add(SHENG_GUANG_QI_YU,empty,empty);
        break;
    case 11:
        for (int skill : {FENG_REN,BING_DONG,HUO_QIU,YUN_SHI,LEI_JI}) {
            const auto targets = skill == BING_DONG ? pairs(all,all,true) : any;
            for (const auto& first : labelled(skill)) {
                add(skill,{first},targets);
                for (int second : element(getCardByID(first.front())->getElement()))
                    if (second != first.front()) add(skill,{{first.front(),second}},targets);
            }
        }
        add(YUAN_SU_DIAN_RAN,empty,any);
        add(YUE_GUANG,empty,any);
        break;
    case 12:
        for (const auto& cards : matchingElements(hand,2,3)) {
            static const char* elements[] = {"","风","水","火","地","雷","光","暗"};
            const bool dark = cards.size() == 3;
            for (int e = dark ? ELEMENT_DARKNESS : ELEMENT_WIND; e <= (dark ? ELEMENT_DARKNESS : ELEMENT_LIGHT); ++e)
                add(QI_ZHA,{cards},enemy,{virtualAttack(e)},std::string("视为")+elements[e]+"系攻击",ACTION_ATTACK_SKILL);
        }
        add(TOU_TIAN_HUAN_RI,empty,empty);
        add(TE_SHU_JIA_GONG,empty,empty);
        for (int total : {1,2})
            for (int gem = total; gem >= 0; --gem)
                add(MAO_XIAN_ZHE_TIAN_TANG,empty,one(friends),{gem,total-gem},
                    std::to_string(gem) + " 宝石 / " + std::to_string(total-gem) + " 水晶",ACTION_SPECIAL_SKILL);
        break;
    case 13:
        add(WEN_YI,one(element(ELEMENT_EARTH)),empty);
        for (int type = ELEMENT_WIND; type <= ELEMENT_DARKNESS; ++type)
            for (int cross = 2; cross <= player.getCrossNum(); ++cross)
                add(SI_WANG_ZHI_CHU,choose(element(type),2,hand.size()),any,{cross},"消耗 " + std::to_string(cross) + " 治疗");
        add(MU_BEI_YUN_LUO,empty,empty);
        break;
    case 14:
        add(MO_RI_SHEN_PAN,empty,any);
        if (!hand.empty()) add(PAN_JUE_TIAN_PING,empty,empty,{0},"弃掉全部手牌");
        add(PAN_JUE_TIAN_PING,empty,empty,{1},"补满手牌");
        break;
    case 15:
        add(SHEN_SHENG_QI_FU,choose(magic(),2,2),empty);
        add(SHUI_ZHI_SHEN_LI,one(element(ELEMENT_WATER)),one(friends));
        for (int mode : {0,1}) {
            const int cost = std::min(2,static_cast<int>(hand.size()));
            add(SHEN_SHENG_LING_YU,choose(hand,cost,cost),mode ? any : one(friends),{mode},
                mode ? "移除 1 治疗，对目标角色造成 2 点法术伤害" : "自己获得 2 治疗，一名队友获得 1 治疗");
        }
        break;
    case 16:
        add(XUN_JIE_CI_FU,labelled(XUN_JIE_CI_FU),one(friends));
        add(WEI_LI_CI_FU,labelled(WEI_LI_CI_FU),one(friends));
        add(QI_HEI_XIN_YANG,empty,any);
        add(GUANG_HUI_XIN_YANG,choose(hand,std::min<int>(2,hand.size()),2),one(friends));
        break;
    case 17:
        if (player.getGem() > 0) {
            for (const auto& cards : choose(hand,2,7)) {
                int elements = 0;
                for (int id : cards) elements |= 1 << getCardByID(id)->getElement();
                int distinct = 0;
                for (; elements; elements &= elements - 1) ++distinct;
                if (distinct != static_cast<int>(cards.size())) continue;
                add(MO_DAO_FA_DIAN,{cards},any);
                if (cards.size() >= 3)
                    add(SHENG_JIE_FA_DIAN,{cards},choose(all,0,static_cast<int>(cards.size())-2));
            }
        }
        break;
    case 18:
        add(FENG_XING,one(element(ELEMENT_WIND)),pairs(all,all));
        add(LEI_MING,one(element(ELEMENT_THUNDER)),pairs(all,all));
        break;
    case 21:
        add(TIAO_XIN,empty,enemy);
        break;
    case 22:
        add(LING_HUN_CI_YU,labelled(LING_HUN_CI_YU),any);
        add(LING_HUN_ZHEN_BAO,labelled(LING_HUN_ZHEN_BAO),any);
        add(LING_HUN_JING_XIANG,choose(hand,std::min<int>(3,hand.size()),3),any);
        if (player.getToken(1) < player.getTokenMax(1))
            add(LING_HUN_ZHAO_HUAN,choose(hand,0,player.getTokenMax(1)-player.getToken(1)-1),empty);
        break;
    case 23:
        add(TONG_SHENG_GONG_SI,empty,any);
        add(NI_LIU,choose(hand,2,2),empty);
        for (int point : {1,2,3})
            add(XUE_ZHI_BEI_MING,labelled(XUE_ZHI_BEI_MING),any,{point},"各受 " + std::to_string(point) + " 点法术伤害");
        add(XUE_ZHI_ZU_ZHOU,empty,any);
        break;
    case 24:
        add(WU_DONG,empty,empty,{1},"摸 1 张牌");
        add(WU_DONG,one(hand),empty,{0},"弃 1 张牌");
        add(YONG_HUA,empty,empty);
        add(DAO_NI_ZHI_DIE,empty,any,{1},"造成 1 点法术伤害");
        for (const auto& cards : choose(cover,2,2))
            add(DAO_NI_ZHI_DIE,empty,empty,{2,cards[0],cards[1]},"弃置覆盖牌 #" +
                std::to_string(cards[0]) + " / #" + std::to_string(cards[1]));
        add(DAO_NI_ZHI_DIE,empty,empty,{3},"对自己造成 4 点法术伤害");
        break;
    case 25:
        add(ZHI_XU_ZHI_YIN,empty,empty);
        break;
    case 26:
        {
            Ids thunder;
            for (int card : cover)
                if (getCardByID(card)->getElement() == ELEMENT_THUNDER) thunder.push_back(card);
            add(LEI_GUANG_SAN_SHE,one(thunder),empty,{},"对所有敌方角色造成伤害");
            add(LEI_GUANG_SAN_SHE,choose(thunder,2,thunder.size()),enemy);
            Ids wind;
            for (int card : cover) if (getCardByID(card)->getElement()==ELEMENT_WIND) wind.push_back(card);
            add(DUO_CHONG_SHE_JI,one(wind),enemy,{},"",ACTION_ATTACK_SKILL);
        }
        break;
    case 28:
        add(XING_HONG_SHI_ZI,choose(magic(),2,2),any);
        break;
    case 29:
        add(CHONG_YING,one(filter([](int,CardEntity& card) {
            return card.getType() == TYPE_MAGIC || card.getElement() == ELEMENT_THUNDER;
        })),empty);
        break;
    case 30:
        {
            if (player.tapped()) for (int card : hand) {
                auto* printed = getCardByID(card);
                if (printed->getType() == TYPE_ATTACK && player.getCardElement(card) != printed->getElement())
                    add(MO_NV_ZHI_NU_ATTACK,{{card}},enemy,{},"视为火系攻击",ACTION_ATTACK_SKILL);
            }
            const auto fire = filter([&](int id,CardEntity&) { return player.getCardElement(id) == ELEMENT_FIRE; });
            add(CANG_YAN_FA_DIAN,one(fire),any);
            add(TIAN_HUO_DUAN_KONG,choose(fire,2,2),any);
            add(TONG_KU_LIAN_JIE,empty,enemy);
        }
        break;
    case 31:
        for (int num = 2; num <= player.getToken(0); ++num) {
            add(BU_XIE_HE_XIAN,empty,any,{num,1},"各摸 " + std::to_string(num-1) + " 张");
            add(BU_XIE_HE_XIAN,empty,any,{num,2},"各弃 " + std::to_string(num) + " 张");
        }
        break;
    case 33:
        if (player.getEnergy()) add(SHENG_MING_JIE_JIE,empty,one(friends),{},"队友获得宝石和治疗");
        for (const auto& cards : choose(hand,2,2)) {
            if (getCardByID(cards[0])->getProperty() != getCardByID(cards[1])->getProperty()) continue;
            if (!player.tapped()) add(SHI_SHEN_JIANG_LIN,{cards},empty);
            else if (player.getEnergy())
                add(SHENG_MING_JIE_JIE,{cards},one(friends),{},"弃两张同命格牌，重置并令队友弃一张牌");
        }
        break;
    case 34: {
        Ids crystals;
        for (int t : allies) if (game.getPlayerEntity(t)->getCrystal()) crystals.push_back(t);
        add(XUE_RAN_QIANG_WEI,empty,crystals.empty() ? any : pairs(all,crystals,true));
        break;
    }
    case 35:
        add(CANG_BAI_ZHI_YUE,empty,empty,{1},"移除 3 点石化");
        for (int count = 1; count <= player.getToken(0); ++count)
            add(CANG_BAI_ZHI_YUE,empty,enemy,{2,count},"使用 " + std::to_string(count) + " 点新月");
        break;
    case 37:
        for (const auto& cards : matchingElements(filter([](int,CardEntity& c) { return c.getType()==TYPE_ATTACK; }),2,2)) {
            const int e = getCardByID(cards.front())->getElement();
            add(SHENG_XIE_JU_BAO,{cards},enemy,{virtualAttack(e,PROPERTY_HOLY)},"视为圣类主动攻击");
        }
        if (!player.tapped()) {
            if (player.getCrossNum() >= 2)
                add(SHENG_HUANG_MO_SHI,empty,empty,{1},"消耗 2 治疗，获得额外法术行动");
            if (player.getToken(0) >= 2)
                add(SHENG_HUANG_MO_SHI,empty,empty,{2},"消耗 2 信仰，获得额外法术行动");
        } else {
            if (player.getCrossNum()) add(SHENG_GUANG_BAO_LIE,empty,one(friends),{2,1},"摸牌并给予队友治疗");
            for (int n = 1; n <= std::min<int>(hand.size(),player.getCrossNum()); ++n) {
                Ids eligible;
                for (int t : enemies) if (game.getPlayerEntity(t)->getHandCardNum() <= static_cast<int>(hand.size())-n)
                    eligible.push_back(t);
                add(SHENG_GUANG_BAO_LIE,choose(hand,n,n),choose(eligible,1,n),{1,n},"消耗 "+std::to_string(n)+" 治疗并弃牌");
            }
            auto* team = game.getTeamArea();
            const int cost = 4 + std::max(0,team->getMorale(1-player.getColor())-team->getMorale(player.getColor()));
            if (player.getToken(1) && player.getToken(0) >= cost) {
                add(HUI_GUANG_PAO,empty,empty,{1},"将我方士气调整为对方士气");
                add(HUI_GUANG_PAO,empty,empty,{2},"将对方士气调整为我方士气");
            }
        }
        break;
    }
    return options;
}

LocalSkillResponses localSkillResponses(GameGrail& game, PlayerEntity& p, const network::Command& cmd) {
    for (int seat=0; seat<game.getGameMaxPlayers(); ++seat) {
        auto* owner=dynamic_cast<AnniversaryHero*>(game.getPlayerEntity(seat));
        if (owner && owner->isChoosing(p.getID(),cmd.respond_id())) return owner->pendingResponses();
    }
    LocalSkillResponses result;
    const int kind = cmd.respond_id(), seat = p.getID(), color = p.getColor();
    const int context = cmd.args_size() ? static_cast<int>(cmd.args(0)) : -1;
    const auto hands = p.getHandCards(), covers = p.getCoverCards();
    const Ids hand(hands.begin(),hands.end()), cover(covers.begin(),covers.end());
    const int count = static_cast<int>(hand.size()), energy = p.getEnergy(), heal = p.getCrossNum();
    Ids all, friends, foes, magic;
    for (int i = 0; i < game.getGameMaxPlayers(); ++i) {
        all.push_back(i);
        if (game.getPlayerEntity(i)->getColor() != color) foes.push_back(i);
        else if (i != seat) friends.push_back(i);
    }
    for (int card : hand) if (getCardByID(card)->getType() == TYPE_MAGIC) magic.push_back(card);
    const auto add = [&](const Ids& args, const Ids& targets, const Ids& cards, std::string detail, int priority = 1) {
        network::Respond reply;
        reply.set_src_id(seat);
        reply.set_respond_id(kind);
        for (int n : args) reply.add_args(n);
        for (int target : targets) reply.add_dst_ids(target);
        for (int card : cards) reply.add_card_ids(card);
        result.choices.push_back({std::move(reply),std::move(detail),priority});
    };
    const auto team = game.getTeamArea();
    const auto twoStones = [&](int mode, const std::string& detail) {
        for (int g = 0; g <= 2; ++g)
            if (g <= team->getGem(color) && 2-g <= team->getCrystal(color))
                add({mode,g,2-g},{},{},detail,kind==JI_ANG_KUANG_XIANG_QU_STONE ? 2 : 1);
    };
    const auto friendly = [&](int target) { return game.getPlayerEntity(target)->getColor() == color; };
    switch (kind) {
    case GUAN_CHUAN_SHE_JI:
        for (int card : magic) add({1},{},{card},"弃法术牌，造成贯穿伤害");
        break;
    case SHUI_YING: {
        Ids water;
        for (int c : hand) if (getCardByID(c)->getElement() == ELEMENT_WATER) water.push_back(c);
        for (const auto& cards : choose(water,1,count)) add({1},{},cards,"展示并弃置水系牌");
        break;
    }
    case BING_SHUANG_DAO_YAN: case TIAN_SHI_JI_BAN:
        result.optional = false;
        for (int t : all) {
            auto* target = game.getPlayerEntity(t);
            const bool gainsHeal = target->getCrossNum() < target->getCrossMax();
            add({1},{t},{},"给予目标一治疗",friendly(t) ? (gainsHeal ? 2 : 1) : 0);
        }
        break;
    case TIAN_SHI_ZHI_GE:
        for (int t : all) {
            for (const auto& effect : game.getPlayerEntity(t)->getBasicEffect()) {
                const int priority = basicEffectRemovalPriority(friendly(t),effect.card);
                for (int gem : {0,1})
                    if (gem ? p.getGem() : p.getCrystal())
                        add({gem,effect.card},{t},{},"移除效果牌",priority - gem);
            }
        }
        break;
    case SHEN_ZHI_BI_HU:
        for (int g = 0; g <= p.getGem(); ++g)
            for (int c = 0; c <= p.getCrystal(); ++c)
                if (g+c > 0 && g+c <= context) add({g,c},{},{},"抵御士气下降",g+c);
        break;
    case SHEN_SHENG_QI_YUE:
        if (energy) for (int t : friends)
            for (int n = 1; n <= std::min(heal,4-game.getPlayerEntity(t)->getCrossNum()); ++n)
                add({n},{t},{},"转移 " + std::to_string(n) + " 治疗");
        break;
    case FA_SHU_FAN_TAN:
        for (const auto& cards : matchingElements(hand,2,count))
            for (int t : all) add({1},{t},cards,"弃同系牌，反弹法术",friendly(t) ? -1 : 1);
        break;
    case JIAN_QI_ZHAN:
        for (int n = 1; n <= std::min(3,p.getToken(0)); ++n)
            for (int t : all) if (t != context)
                add({1,n},{t},{},"移除 " + std::to_string(n) + " 剑气，造成等量法术伤害",friendly(t) ? -1 : n);
        break;
    case XUE_ZHI_AI_SHANG:
        for (int t : all) if (game.getPlayerEntity(t)->checkExclusiveEffect(EX_TONG_SHENG_GONG_SI) != GE_SUCCESS)
            add({1},{t},{},"转移同生共死",friendly(t) == p.tapped() ? 1 : -1);
        add({2},{},{},"移除同生共死",0);
        break;
    case DIAO_LING:
        if (context == TYPE_MAGIC)
            for (int t : all) add({1},{t},{},"对目标造成 1 点法术伤害，再对自己造成 2 点",friendly(t) ? -1 : 1+game.getPlayerEntity(t)->getHandCardNum());
        break;
    case BAI_GUI_YE_XING:
        result.optional = false;
        if (context == 1) {
            for (const auto& targets : choose(all,2,2))
                add({1},targets,{},"选两名免受伤害的角色",friendly(targets[0])+friendly(targets[1]));
        } else for (int t : all) add({0},{t},{},"造成法术伤害",friendly(t) ? 0 : 2);
        break;
    case TIAN_SHI_ZHI_HUN: case E_MO_ZHI_HUN:
        if (energy && ((energy%2 == 1) == (kind == TIAN_SHI_ZHI_HUN)))
            for (int card : cover) add({1},{},{card},"移除剑魂");
        break;
    case DOU_SHEN_TIAN_QU: case BAI_SHI_DOU_SHEN:
        if (kind == BAI_SHI_DOU_SHEN && p.getToken(0) >= 3) add({1},{},{},"百式幻龙拳");
        if (energy) {
            const int n = std::max(0,count-3);
            for (const auto& cards : choose(hand,n,n)) add({2},{},cards,"斗神天驱，弃到三张");
        }
        break;
    case JIN_DUAN_ZHI_LI:
        if (energy) add({1},{},hand,"展示并弃掉全部手牌",count > 0 ? 1 : -1);
        break;
    case CHAO_SHENG:
        for (int c : cover) add({1,c},{},{c},"移除一个茧，抵御伤害");
        break;
    case JING_HUA_SHUI_YUE:
        for (const auto& cards : matchingElements(cover,2,2)) add({1},{},cards,"移除两个同系茧");
        break;
    case JUN_SHEN_WEI_GUANG:
        result.optional = false;
        add({1},{},{},"获得一治疗");
        twoStones(2,"移除两颗团队星石，获得两治疗");
        break;
    case CHONG_NENG_MO_YAN:
        if (energy) add({1},{},{},"充能");
        if (p.getGem()) add({2},{},{},"魔眼");
        break;
    case CHONG_NENG: {
        result.optional = false;
        const int cost = std::max(0,count-4);
        if (energy) for (const auto& cards : choose(hand,cost,cost))
            for (int n = 0; n <= 4; ++n)
                add({1,cost,n},{},cards,"摸 " + std::to_string(n) + " 张牌",n);
        break;
    }
    case MO_YAN:
        result.optional = false;
        if (p.getGem()) {
            add({1,0},{},{},"自己摸三张牌");
            for (int t : all)
                add({1,1},{t},{},"目标弃一张牌",!friendly(t) && game.getPlayerEntity(t)->getHandCardNum() ? 2 : 0);
        }
        break;
    case CHONG_NENG_GAI_PAI: case MO_YAN_GAI_PAI: {
        result.optional = false;
        const int cap = std::max(0,std::min({kind == MO_YAN_GAI_PAI ? 1 : context,
            8-static_cast<int>(cover.size()),count}));
        if (kind == CHONG_NENG_GAI_PAI || !cap) add({0},{},{},"保留手牌");
        for (const auto& cards : choose(hand,1,cap))
            add({1},{},cards,"盖放充能牌",static_cast<int>(cards.size())+1);
        break;
    }
    case NU_HUO_MO_WEN: case ZHAN_WEN_SUI_JI: {
        const bool hit = kind == ZHAN_WEN_SUI_JI;
        const int tokens = p.getToken(hit ? 0 : 1);
        if (!hit && p.getToken(0)) add({1},{},{},"怒火压制，翻转一个战纹");
        if (tokens < 1) break;
        auto groups = hit ? matchingElements(hand,2,count) : choose(hand,2,std::min(7,count));
        for (const auto& cards : groups) {
            if (!hit) {
                int seen = 0;
                bool repeated = false;
                for (int c : cards) {
                    const int bit = 1 << getCardByID(c)->getElement();
                    if (seen & bit) { repeated = true; break; }
                    seen |= bit;
                }
                if (repeated) continue;
            }
            for (int n = 0; n <= (p.tapped() ? tokens-1 : 0); ++n)
                add({hit ? 1 : 2,n},{},cards,std::string(hit ? "战纹碎击" : "魔纹融合") +
                    "，翻转 " + std::to_string(n+1) + " 枚符文");
        }
        break;
    }
    case FU_WEN_GAI_ZAO_TOKEN:
        result.optional = false;
        for (int n = 0; n <= 3; ++n)
            add({1,n},{},{},std::to_string(n)+" 战纹 / "+std::to_string(3-n)+" 魔纹");
        break;
    case SHUANG_CHONG_HUI_XIANG:
        if (energy) for (int t : all) if (t != context)
            add({1},{t},{},"再对另一名角色造成伤害",friendly(t) ? -1 : 2);
        break;
    case XUE_XING_DAO_YAN: {
        const auto allocate = [&](const Ids& amounts,const Ids& targets,const std::string& detail) {
            int total = 0;
            bool fits = true;
            for (size_t i=0;i<targets.size();++i) {
                auto* recipient = game.getPlayerEntity(targets[i]);
                fits = fits && amounts[i] <= recipient->getCrossMax()-recipient->getCrossNum();
                total += amounts[i];
            }
            // The payment and self-damage happen before anyone receives healing.
            const int draws = std::max(0,total-(heal-total));
            const int overflow = std::max(0,count+draws-p.getHandCardMax());
            const bool safe = overflow < team->getMorale(color);
            add(amounts,targets,{},detail,fits && safe ? 1 : -1);
        };
        for (int total = 1; total <= heal; ++total) {
            for (int t : friends) allocate({total},{t},"给予一名队友 " + std::to_string(total) + " 治疗");
            for (int first = 1; first < total; ++first) {
                const int second = total-first;
                for (const auto& targets : pairs(friends,friends))
                    allocate({first,second},targets,"依次给予 " + std::to_string(first) + " / " + std::to_string(second) + " 治疗");
            }
        }
        break;
    }
    case AN_ZHI_JIE_FANG:
        if (!p.tapped()) add({1},{},{},"进入暗之形态");
        break;
    case HUAN_YING_XING_CHEN:
        if (p.tapped()) for (int t : all) add({2},{t},{},"选择幻影星尘的目标",friendly(t) ? -1 : 1);
        break;
    case QI_HEI_ZHI_QIANG:
        for (int n = 1; n <= energy; ++n) add({1,n},{},{},"消耗 " + std::to_string(n) + " 能量");
        break;
    case MO_NV_ZHI_NU:
        if (count < 4) for (int n = 0; n <= 2; ++n)
            add({1,n},{},{},"进入烈焰形态，摸 " + std::to_string(n) + " 张牌",n+1);
        break;
    case MO_NENG_FAN_ZHUAN:
        if (energy) for (const auto& cards : choose(magic,2,count))
            for (int t : foes) add({1},{t},cards,"展示并弃置法术牌");
        break;
    case CHEN_LUN_XIE_ZOU_QU:
        for (const auto& cards : matchingElements(hand,2,2))
            for (int t : foes) add({1},{t},cards,"弃两张同系牌，造成一点法术伤害");
        break;
    case BAO_FENG_QIAN_ZOU_QU:
        if (p.getToken(0)) add({1},{},{},"移除一个灵感，本回合忽略歌咏天赋",context == seat ? 1 : -1);
        break;
    case JI_ANG_KUANG_XIANG_QU_STONE:
        result.optional = false;
        if (seat != context) add({0},{},{},"将永恒乐章交还吟游诗人");
        twoStones(1,"支付两颗团队星石，保留乐章");
        break;
    case SHENG_LI_JIAO_XIANG_SHI_STONE:
        result.optional = false;
        if (seat != context) add({0},{},{},"将永恒乐章交还吟游诗人");
        add({1},{},{},"吟游诗人承受三点法术伤害，保留乐章");
        break;
    case JI_ANG_KUANG_XIANG_QU_2:
        result.optional = false;
        for (const auto& targets : choose(foes,2,2)) add({1},targets,{},"两名对手各受一点法术伤害",2);
        add({2},{},{},"自己弃两张牌");
        break;
    case SHENG_LI_JIAO_XIANG_SHI_2:
        result.optional = false;
        if (energy < p.getEnergyMax()) {
            if (team->getCrystal(color)) add({1,1},{},{},"提炼团队水晶");
            if (team->getGem(color)) add({1,2},{},{},"提炼团队宝石");
        }
        add({2},{},{},"团队获得一宝石，自己获得一治疗");
        break;
    case YUAN_SU_SHE_JI:
        for (int c : magic) add({1},{},{c},"展示并弃置法术牌");
        for (int c : cover) add({2},{},{c},"移除一个祝福");
        break;
    case YUAN_SU_SHE_JI_HIT: case JING_LING_MI_YI:
        result.optional = false;
        for (int t : all) {
            const bool healing = kind == YUAN_SU_SHE_JI_HIT && context == 1;
            add({1},{t},{},healing ? "给予治疗" : "造成法术伤害",healing == friendly(t) ? 2 : 0);
        }
        break;
    case DONG_WU_HUO_BAN:
        add({1},{seat},{},"动物伙伴，自己摸一弃一");
        if (energy) for (int t : all)
            add({2},{t},{},"宠物强化，目标角色摸一弃一",friendly(t) && t != seat ? 1 : 0);
        break;
    case XUE_QI_PING_ZHANG:
        if (p.getToken(0)) for (int t : foes) add({1},{t},{},"移除一鲜血，造成一点法术伤害");
        break;
    case HEI_AN_JI_LI:
        result.optional=false;
        for (int t : all) add({1},{t},{},"造成 2 点法术伤害",friendly(t) ? 0 : 2);
        break;
    case XUE_QIANG_WEI_BOOT: {
        const int cost = std::max(0,count-4);
        if (p.getGem()) for (const auto& cards : choose(hand,cost,cost))
            add({1},{},cards,"消耗宝石，弃到四张，鲜血最高为四");
        if (energy) add({2},{},{},"消耗一能量，增加两鲜血");
        break;
    }
    case MEI_DU_SHA:
        if (context >= 0) for (int c : cover) {
            if (getCardByID(c)->getElement() != getCardByID(context)->getElement()) continue;
            if (getCardByID(c)->getType() == TYPE_MAGIC)
                for (int t : foes) add({2},{t},{c},"移除闇月，结算法术效果");
            else add({1},{},{c},"移除闇月，获得治疗与石化");
        }
        break;
    case YUE_ZHI_LUN_HUI:
        for (int target : all) {
            auto* recipient = game.getPlayerEntity(target);
            const bool beneficial = recipient->getColor() == color && recipient->getCrossNum() < recipient->getCrossMax();
            for (int card : cover)
                add({1},{target},{card},"移除 1 个闇月，目标角色获得 1 治疗",beneficial ? 1 : -1);
        }
        if (heal > 0 && p.getToken(0) < p.getTokenMax(0))
            add({2},{},{},"移除自己的 1 治疗，获得 1 新月");
        break;
    case YUE_DU:
        if (heal) for (int t : foes) add({1},{t},{},"移除治疗发动月渎");
        break;
    case AN_YUE_ZHAN:
        if (energy) for (const auto& cards : choose(cover,1,2)) add({1},{},cards,"移除闇月");
        break;
    case SHOU_HUN_JING_JIE:
        if (p.getToken(1)) for (int t : all) if (t != context)
            add({1},{t},{},"令目标展示并弃牌",friendly(t) ? 0 : 2);
        break;
    case SHOU_FAN: case NI_FAN_ZHAN:
        for (int n = 1; n <= p.getToken(1); ++n) {
            const int cost = kind == SHOU_FAN ? std::min(n,count) : 0;
            for (const auto& cards : choose(hand,cost,cost))
                add({1,n},{},cards,"移除 " + std::to_string(n) + " 兽魂");
        }
        break;
    case YU_HUN_BOOT:
        if (p.getGem()) {
            add({2,0},{},{},"保留现有手牌");
            add({2,1},{},{},"摸一张牌",count < 4 ? 2 : 1);
            for (int c : hand) add({1,1},{},{c},"弃一张牌",count >= 5 ? 2 : 1);
        }
        break;
    case SHENG_HUANG_RESET:
        result.optional=false;
        add({1},{},{},"获得一治疗",heal<p.getCrossMax() ? 2 : 0);
        add({2},{},{},"获得一信仰");
        break;
    case SHENG_LIU_XING_ATK:
        for (int t : all) {
            if (!friendly(t)) continue;
            auto* recipient = game.getPlayerEntity(t);
            const bool room = recipient->getCrossNum() < recipient->getCrossMax();
            const int need = recipient->getCrossNum() == 0 ? 4 : 2;
            if (heal) add({1},{t},{},"消耗 1 治疗，为目标增加 1 治疗",
                room && t!=seat ? need + (heal>1 ? 1 : -1) : -1);
            if (p.getToken(0)) add({2},{t},{},"消耗 1 信仰，为目标增加 1 治疗",room ? need : -1);
        }
        break;
    case SHENG_XIE_MISS:
        for (int t : friends) for (int n = 1; n <= std::min(2,heal); ++n)
            add({1,n},{t},{},"移除 " + std::to_string(n) + " 治疗，队友弃牌");
        break;
    default:
        result.handled = false;
    }
    return result;
}
