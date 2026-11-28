#include "GameGrail.h"
#include "ai_resources.h"
#include "card_catalog.h"
#include "local_skills.h"
#include "match_ui.h"
#include "offline_bridge.h"
#include "role/JianSheng.h"
#include "role/AnnivVariants.h"
#include "role/MoGong.h"
#include "role/MoJian.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <array>
#include <climits>
#include <cstdlib>
#include <iostream>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using google::protobuf::Message;
using Reply = std::unique_ptr<Message>;
constexpr int adventurerRole = 12;

const char* teamName(int color) { return color == RED ? "红队" : "蓝队"; }

const char* cardName(int card) {
    if(card==192)return "史书";
    if(card==200)return "魔刃";
    if(card==201)return "异刃";
    static const std::array<const char*, 13> names{{
        "未知", "中毒", "虚弱", "圣盾", "魔弹", "圣光",
        "风神斩", "水涟斩", "火焰斩", "地裂斩", "雷光斩", "暗灭", "光系攻击"
    }};
    return names.at(getCardByID(card)->getName());
}

std::string seatName(int seat) {
    return seat == 0 ? "你" : "AI " + std::to_string(seat);
}

std::string battleName(GameGrail& game, int seat) {
    return roleTitle(game.getPlayerEntity(seat)->getRoleID()) + "（" + game.getPlayerContext(seat)->getName() + "）";
}

std::string actionStones(const Action& action) {
    return std::to_string(action.args(0)) + " 宝石、" + std::to_string(action.args(1)) + " 水晶";
}

std::string singleGemContext(GameGrail& game, PlayerEntity& recipient, const Action& action) {
    if (action.src_id() == 0 || action.args(0) != 1 || action.args(1) != 0) return {};
    return "，提炼前战绩区水晶 " + std::to_string(game.getTeamArea()->getCrystal(recipient.getColor())) +
        "，个人能量区空位 " + std::to_string(recipient.getEnergyMax() - recipient.getEnergy());
}

std::string cardLabel(int card) {
    static const std::array<const char*, 8> elements{{"", "风", "水", "火", "地", "雷", "光", "暗"}};
    static const std::array<const char*, 6> properties{{"", "血", "技", "幻", "咏", "圣"}};
    const auto* outputName = cardName(card);
    auto* record = getCardByID(card);
    return std::string(outputName) + "（" + elements.at(record->getElement()) +
        "/" + properties.at(record->getProperty()) + "） #" + std::to_string(card);
}

int choose(const std::string& prompt, int first, int last) {
    for (std::string line;;) {
        std::cout << prompt << "（I 图鉴 / Q 退出）> " << std::flush;
        if (!std::getline(std::cin, line) || line == "Q" || line == "q") throw QuitMatch{};
        if (line == "I" || line == "i") {
            if (!launchCardGallery()) std::cout << "暂时无法打开图鉴。\n";
            continue;
        }
        std::istringstream input(line);
        int value;
        char extra;
        if (input >> value && !(input >> extra) && value >= first && value <= last) return value;
        std::cout << "输入 " << first << " 到 " << last << " 之间的编号。\n";
    }
}

using RolePool = std::vector<int>;
const RolePool allRoles(std::begin(SUMMON), std::end(SUMMON));

RolePool parseRolePool(const std::string& text, int seats) {
    std::set<int> chosen;
    std::istringstream items(text);
    std::string item;
    if (text.empty() || text.back() == ',') throw std::invalid_argument("卡池名单不完整");
    while (std::getline(items, item, ',')) {
        std::istringstream number(item);
        int id;
        char extra;
        if (!(number >> id) || number >> extra || std::find(allRoles.begin(), allRoles.end(), id) == allRoles.end())
            throw std::invalid_argument("卡池中有无效的角色编号");
        if (!chosen.insert(id).second) throw std::invalid_argument("卡池中有重复的角色编号");
    }
    if (static_cast<int>(chosen.size()) < seats)
        throw std::invalid_argument("本局卡池至少需要 " + std::to_string(seats) + " 位角色");
    RolePool pool;
    for (int id : allRoles) if (chosen.count(id)) pool.push_back(id);
    return pool;
}

RolePool chooseRolePool(int seats) {
    int preset = choose("选择英雄卡池：1. 全部角色  2. 原有角色  3. 十周年新增  4. 自定义", 1, 4);
    if (preset == 1) return allRoles;
    if (preset != 4) {
        RolePool pool;
        for (int id : allRoles) if ((id >= 201) == (preset == 3)) pool.push_back(id);
        return pool;
    }
    for (int id : allRoles) std::cout << id << ' ' << roleTitle(id) << '\n';
    for (;;) {
        std::cout << "输入至少 " << seats << " 个角色编号，用英文逗号分隔（Q 退出）> " << std::flush;
        std::string line;
        if (!std::getline(std::cin, line) || line == "Q" || line == "q") throw QuitMatch{};
        try { return parseRolePool(line, seats); }
        catch (const std::invalid_argument& error) { std::cout << error.what() << '\n'; }
    }
}

struct Option {
    std::string label;
    Reply reply;
    int priority;
    int skill = 0;
    std::string detail;
};
using Options = std::vector<Option>;

int skillTargetBias(GameGrail& game, PlayerEntity& caster, const Action& action) {
    if (!action.dst_ids_size()) return 0;
    const auto side = [&](int t) { return game.getPlayerEntity(t)->getColor()==caster.getColor() ? 1 : -1; };
    const int target = action.dst_ids(0);
    switch (action.action_id()) {
    case SHAN_GUANG_XIAN_JING: case AN_YING_LIU_XING: case FENG_REN:
    case HUO_QIU: case YUN_SHI: case LEI_JI: case YUAN_SU_DIAN_RAN: case YUE_GUANG:
    case SI_WANG_ZHI_CHU: case MO_RI_SHEN_PAN: case QI_HEI_XIN_YANG: case MO_DAO_FA_DIAN:
    case LING_HUN_ZHEN_BAO: case XUE_ZHI_BEI_MING: case XUE_ZHI_ZU_ZHOU: case DAO_NI_ZHI_DIE:
    case XING_HONG_SHI_ZI: case CANG_YAN_FA_DIAN: case TIAN_HUO_DUAN_KONG:
        return -3*side(target);
    case BING_DONG: return -3*side(target)+side(action.dst_ids(1));
    case XUE_RAN_QIANG_WEI: return -side(target)*game.getPlayerEntity(target)->getCrossNum();
    case BU_XIE_HE_XIAN: return (action.args(1)==1 ? 2 : -2)*side(target);
    case SHEN_SHENG_LING_YU: return (action.args(0)==1 ? -3 : 2)*side(target);
    case TONG_SHENG_GONG_SI: return (caster.tapped() ? 2 : -2)*side(target);
    case JU_JI: return side(target)*std::max(0,5-game.getPlayerEntity(target)->getHandCardNum());
    case TIAN_SHI_ZHI_QIANG: case LING_HUN_CI_YU: case LING_HUN_JING_XIANG:
        return 2*side(target);
    case ZHI_LIAO_SHU: case ZHI_YU_ZHI_GUANG: case SHENG_LIAO: case SHENG_JIE_FA_DIAN:
    case TIAN_SHI_ZHU_FU: {
        int score = 0;
        for (int t : action.dst_ids()) {
            auto* p = game.getPlayerEntity(t);
            if (action.action_id()==TIAN_SHI_ZHU_FU) {
                if (p->getHandCardNum()) score -= side(t);
            } else if (p->getCrossNum()<p->getCrossMax()) score += side(t);
        }
        return score;
    }
    default: return 0;
    }
}

UiChoice presentOption(GameGrail& game,const Option& option,int kind) {
    UiChoice choice{option.label};
    choice.move = option.label;
    choice.skill = option.skill;
    choice.variant = option.detail;
    if (const auto* action = dynamic_cast<const Action*>(option.reply.get())) {
        choice.cards.assign(action->card_ids().begin(), action->card_ids().end());
        choice.targets.assign(action->dst_ids().begin(), action->dst_ids().end());
        switch (action->action_type()) {
        case ACTION_ATTACK_SKILL: choice.skill = action->action_id(); // fall through
        case ACTION_ATTACK: choice.category = "attack"; choice.move = "攻击"; break;
        case ACTION_MAGIC_SKILL: choice.skill = action->action_id(); // fall through
        case ACTION_MAGIC: choice.category = "magic"; choice.move = "施放法术"; break;
        case ACTION_SPECIAL_SKILL: choice.skill = action->action_id(); // fall through
        case ACTION_SPECIAL:
            choice.category = "special";
            if (!choice.skill && action->action_id() != SPECIAL_BUY) {
                choice.move = action->action_id() == SPECIAL_SYNTHESIZE ? "合成圣杯" : "提炼";
                choice.energy.assign(action->args().begin(), action->args().end());
            }
            break;
        }
        if(action->action_type()==ACTION_ATTACK && choice.cards.size()==1 && isDualBlade(choice.cards[0]) && action->args_size())
            choice.move=std::string("攻击 · ")+cardName(bladeAttackCard(choice.cards[0],action->args(0)));
        if (choice.skill) {
            choice.move = "发动";
            choice.orderedCards = choice.skill >= FENG_REN && choice.skill <= LEI_JI;
            choice.orderedTargets = choice.skill == BING_DONG || choice.skill == XUE_RAN_QIANG_WEI ||
                choice.skill == FENG_XING || choice.skill == LEI_MING ||
                (choice.skill == SHENG_LIAO && action->args_size() == 2);
            if (choice.skill == FENG_YIN_PO_SUI) {
                choice.effect = choice.cards.at(0);
                choice.cards.clear();
            } else if (choice.skill == FENG_ZHI_JIE_JING) {
                choice.effect = action->args(0);
                choice.variant.clear();
            } else if(choice.skill==22602){
                choice.effect=action->args(0);
                choice.variant.clear();
            } else if (choice.skill == DAO_NI_ZHI_DIE && action->args(0) == 2) {
                choice.cards = {static_cast<int>(action->args(1)), static_cast<int>(action->args(2))};
                choice.variant = "移除两张茧";
            } else if (choice.skill == MAO_XIAN_ZHE_TIAN_TANG) {
                choice.energy.assign(action->args().begin(), action->args().end());
                choice.variant.clear();
            } else if (choice.skill == LEI_GUANG_SAN_SHE && choice.variant.empty()) {
                choice.variant = "追加单体伤害";
            }
        }
    } else if (const auto* reply = dynamic_cast<const Respond*>(option.reply.get())) {
        choice.cards.assign(reply->card_ids().begin(), reply->card_ids().end());
        choice.targets.assign(reply->dst_ids().begin(), reply->dst_ids().end());
        choice.orderedTargets = kind == XUE_XING_DAO_YAN && choice.targets.size() == 2;
        const int value = reply->args_size() ? reply->args(0) : 0;
        if (kind == TIAN_SHI_ZHI_GE && reply->args_size() == 2) {
            choice.effect = reply->args(1);
            choice.energy = {value,1-value};
        } else if (kind == SHEN_ZHI_BI_HU || ((kind == JUN_SHEN_WEI_GUANG ||
                    kind == JI_ANG_KUANG_XIANG_QU_STONE) && reply->args_size() == 3)) {
            choice.energy.assign(reply->args().end()-2,reply->args().end());
        }
        if (kind == RESPOND_ADDITIONAL_ACTION && value != ACTION_NONE) choice.skill = value;
        if (choice.skill) choice.move = "发动";
        else if (kind == RESPOND_HEAL) {
            choice.move = "使用治疗";
            choice.variant = option.label;
        } else if (!choice.cards.empty()) {
            choice.move = kind == RESPOND_BULLET && value == RA_ATTACK ? "转移魔弹" :
                choice.targets.empty() ? "抵挡" : "应战";
            if(kind==RESPOND_REPLY_ATTACK && value==RA_ATTACK && choice.cards.size()==1 &&
               isDualBlade(choice.cards[0]) && reply->args_size()>1)
                choice.move=std::string("应战 · ")+cardName(bladeAttackCard(choice.cards[0],reply->args(1)));
        }
    } else if (choice.skill) choice.continuation = true;
    // Anniversary effects can assign several portions to the same recipient,
    // or give the first and second targets different effects.
    if(choice.skill>=20101 && choice.skill<23500 && choice.targets.size()>1)
        choice.orderedTargets=true;
    if(choice.effect>=0 && choice.targets.size()==1) {
        int hidden=-1;
        int target=choice.targets.front();
        if(game.getPlayerEntity(target)->checkBasicEffectByName(EFFECT_TRICKY,&hidden)==GE_SUCCESS && hidden==choice.effect) {
            choice.effect=1000+target;
            choice.label="选择盖放的 Tricky";
        }
    }
    if (!choice.skill && !choice.cards.empty()) choice.card = choice.cards.front();
    if (!choice.skill && !choice.targets.empty()) choice.target = choice.targets.front();
    return choice;
}

class LocalController final : public OfflineBridge {
public:
    LocalController(bool automatic, MatchUi* ui, int requestedRole, const RolePool& rolePool)
        : automatic(automatic), ui(ui), requestedRole(requestedRole), rolePool(rolePool) {}

    Reply respond(GameGrail& game, int seat, uint16_t type, const Message& request) override {
        if (type == MSG_ROLE_REQ) return pickRole(seat);
        if (type != MSG_CMD_REQ || !game.roleInited) return {};
        const auto& command = static_cast<const CommandRequest&>(request);
        if (command.commands_size() == 0) return {};
        auto* player = game.getPlayerEntity(seat);
        auto choices = command.cmd_type() == CMD_ACTION
            ? actions(game, *player, seat, command, usedBoot)
            : responses(game, *player, seat, command.commands(command.commands_size() - 1));
        if (choices.empty()) {
            if (command.cmd_type() == CMD_ACTION) {
                throw std::runtime_error("No supported action, role " + std::to_string(player->getRoleID())
                    + ", hand " + std::to_string(player->getHandCardNum())
                    + ", allowed " + std::to_string(command.commands(0).respond_id()));
            }
            return {};
        }
        if (automatic || seat != 0) {
            auto selected = std::max_element(choices.begin(), choices.end(),
                [](const Option& left, const Option& right) { return left.priority < right.priority; });
            return std::move(selected->reply);
        }
        if (ui) {
            const auto phase = command.cmd_type() == CMD_ACTION ? "选择行动" : "选择响应";
            const int kind = command.commands(command.commands_size() - 1).respond_id();
            if (command.cmd_type() != CMD_ACTION && (kind == RESPOND_DISCARD || kind == RESPOND_DISCARD_COVER))
                return std::move(choices.front().reply);
            std::vector<UiChoice> presented;
            presented.reserve(choices.size());
            for (const auto& option : choices) presented.push_back(presentOption(game,option,kind));
            const auto* response = command.cmd_type() == CMD_ACTION ? nullptr : &command.commands(command.commands_size() - 1);
            const auto selected = ui->choose(game, phase, presented, response);
            return std::move(choices[selected].reply);
        }
        printBoard(game, *player);
        for (size_t i = 0; i < choices.size(); ++i) {
            std::cout << "  " << i + 1 << ". " << choices[i].label << '\n';
        }
        return std::move(choices[choose("选择操作", 1, static_cast<int>(choices.size())) - 1].reply);
    }

    void publish(GameGrail& game, int seat, uint16_t type, const Message& message) override {
        if (seat == -1 && type == MSG_SKILL && nativeState == STATE_BOOT) {
            const auto& skill = static_cast<const SkillMsg&>(message);
            if (skill.has_src_id() && static_cast<int>(skill.src_id()) == turnOwner) usedBoot = true;
        }
        if (automatic || (seat != -1 && seat != 0)) return;
        if (type == MSG_TURN_BEGIN) {
            const auto& turn = static_cast<const TurnBegin&>(message);
            logLine("第 " + std::to_string(turn.round()) + " 回合 · " + battleName(game,turn.id()) + " 行动");
        } else if (type == MSG_CARD) {
            const auto& cards = static_cast<const CardMsg&>(message);
            if (cards.type()==CM_SHOW && cards.card_ids_size()>1 && cards.src_id()<static_cast<unsigned>(game.getGameMaxPlayers())){
                std::string line=battleName(game,cards.src_id())+" 展示";
                for(int card:cards.card_ids())line+=" "+cardLabel(card);
                logLine(line);
            }
            if (cards.has_src_id() && cards.src_id() < static_cast<unsigned>(game.getGameMaxPlayers()) && cards.card_ids_size() == 1) {
                const int card = cards.card_ids(0);
                const bool used = cards.type() == CM_USE;
                const int target = cards.has_dst_id() && cards.dst_id() < static_cast<unsigned>(game.getGameMaxPlayers()) ? cards.dst_id() : -1;
                const char* verb = !used ? " 展示 " : game.lastPlayed[cards.src_id()].timing == CardTiming::response ? " 应战打出 " : " 主动打出 ";
                logLine(battleName(game,cards.src_id()) + verb + cardLabel(card) +
                    (target >= 0 ? " → " + battleName(game,target) : ""));
                if (ui && used) ui->animate(game, {"card", static_cast<int>(cards.src_id()), target, card});
            }
        } else if (type == MSG_SKILL && ui) {
            const auto& skill = static_cast<const SkillMsg&>(message);
            if (skill.has_src_id() && skill.src_id() < MAXPLAYER) {
                BattleEvent event{"skill",static_cast<int>(skill.src_id()),-1,static_cast<int>(skill.skill_id())};
                for (const auto target : skill.dst_ids()) {
                    if (target < MAXPLAYER) event.targets.push_back(target);
                }
                ui->animate(game, std::move(event));
            }
        } else if (type == MSG_ACTION && ui) {
            const auto& action = static_cast<const Action&>(message);
            if (action.action_type() == ACTION_SPECIAL) {
                const auto* verb = action.action_id() == SPECIAL_SYNTHESIZE ? "合成圣杯" :
                    action.action_id() == SPECIAL_BUY ? "购买资源" : "提炼资源";
                std::string line = battleName(game,action.src_id()) + " " + verb;
                if (action.action_id() == SPECIAL_BUY && game.getPlayerEntity(action.src_id())->getRoleID() == adventurerRole)
                    line += "（地下法则，战绩区 +" + std::to_string(action.args(0)) + " 宝石，摸 3 张牌）";
                if (action.action_id() == SPECIAL_SYNTHESIZE) line += "（支付 " + actionStones(action) + "）";
                if (action.action_id() == SPECIAL_EXTRACT) {
                    auto& recipient = *game.getPlayerEntity(action.src_id());
                    line += "（获得 " + actionStones(action) + "）" +
                        singleGemContext(game,recipient,action);
                }
                logLine(line);
                const char* kind = action.action_id() == SPECIAL_BUY ? "purchase" :
                    action.action_id() == SPECIAL_SYNTHESIZE ? "synthesize" : "refine";
                ui->animate(game,{kind,static_cast<int>(action.src_id()),-1,static_cast<int>(action.args(0)+action.args(1))});
            } else if (action.action_type() == ACTION_SPECIAL_SKILL && action.action_id() == MAO_XIAN_ZHE_TIAN_TANG) {
                const int target = action.dst_ids(0);
                auto& recipient = *game.getPlayerEntity(target);
                logLine(battleName(game,action.src_id()) + " 发动冒险者天堂，给" + battleName(game,target) +
                    "提炼 " + actionStones(action) + singleGemContext(game,recipient,action));
            } else if (action.action_type() == ACTION_UNACTIONAL) {
                auto* actor = game.getPlayerEntity(action.src_id());
                std::string line = battleName(game,action.src_id()) + " 宣告无法行动";
                if (actor->getHandCardNum() == 0) {
                    const int color = actor->getColor();
                    line += "，手牌为 0，" + std::string(teamName(color)) + "士气 " +
                        std::to_string(game.getTeamArea()->getMorale(color)) + " → 0";
                }
                logLine(line);
            }
        }
    }

    void observeState(GameGrail& game, int state) override {
        nativeState = state;
        turnOwner = game.getCurrentPlayerID();
        if (state == STATE_BEFORE_TURN_BEGIN) usedBoot = false;
        if (!ui) return;
        if (state == STATE_BEFORE_TURN_BEGIN || state == STATE_TURN_BEGIN) ui->phase(game, "start");
        else if (state == STATE_BOOT || state == STATE_ACTION_PHASE || state == STATE_ADDITIONAL_ACTION) ui->phase(game, "action");
        else if (state == STATE_TURN_END || state == STATE_AFTER_TURN_END) ui->phase(game, "end");
    }

    void observeCardChange(GameGrail& game, int seat, int area, int direction, int otherArea, int amount, int cause) override {
        if (!ui) return;
        if (area == DECK_HAND && direction == CHANGE_ADD && otherArea == DECK_PILE)
            ui->animate(game, {"draw",-1,seat,amount});
        else if (direction == CHANGE_REMOVE && otherArea == DECK_DISCARD && cause != CAUSE_USE)
            ui->animate(game, {"discard",seat,-1,amount});
    }

    void observeDamage(GameGrail& game, int source, int target, int type, int amount) override {
        if (ui && amount > 0 && (type == HARM_ATTACK || type == HARM_MAGIC))
            ui->animate(game, {type == HARM_ATTACK ? "attack" : "magic", source, target, amount});
    }

private:
    bool automatic;
    MatchUi* ui;
    int requestedRole;
    const RolePool& rolePool;
    int nativeState = -1;
    int turnOwner = -1;
    bool usedBoot = false;
    std::vector<int> availableRoles;

    Reply pickRole(int seat) {
        if (availableRoles.empty()) {
            availableRoles = rolePool;
            std::mt19937 shuffle(static_cast<unsigned>(std::rand()));
            std::shuffle(availableRoles.begin(), availableRoles.end(), shuffle);
        }
        int selected = availableRoles.front();
        if (seat == 0 && !automatic) {
            std::vector<int> candidates;
            if (requestedRole) candidates.push_back(requestedRole);
            for (int role : availableRoles) {
                if (role != requestedRole) candidates.push_back(role);
                if (candidates.size() == 3) break;
            }
            if (ui) selected = ui->draft(candidates);
            else {
                for (size_t i=0; i<candidates.size(); ++i)
                    std::cout << i+1 << ". " << roleTitle(candidates[i]) << '\n';
                selected = candidates.at(choose("选择出战角色",1,candidates.size())-1);
            }
        } else if (seat == 0 && requestedRole) {
            selected = requestedRole;
        }
        availableRoles.erase(std::find(availableRoles.begin(), availableRoles.end(), selected));
        auto reply = std::make_unique<PickBan>();
        reply->set_is_pick(true);
        reply->add_role_ids(selected);
        return reply;
    }

    void logLine(const std::string& line) const {
        if (ui) ui->log(line);
        else std::cout << "\n" << line << '\n';
    }

    static void printBoard(GameGrail& game, PlayerEntity& player) {
        auto* teams = game.getTeamArea();
        std::cout << "\n  红队 士气 " << teams->getMorale(RED) << " / 圣杯 " << teams->getCup(RED)
                  << "    蓝队 士气 " << teams->getMorale(BLUE) << " / 圣杯 " << teams->getCup(BLUE) << '\n';
        for (int seat = 0; seat < game.getGameMaxPlayers(); ++seat) {
            static const std::array<const char*, EXCLUSIVE_NUM> exclusiveNames{{
                "五系束缚", "挑衅", "灵魂链接", "同生共死", "永恒乐章",
            }};
            auto* other = game.getPlayerEntity(seat);
            std::cout << "  " << seatName(seat) << " · " << teamName(other->getColor())
                      << " · " << roleTitle(other->getRoleID()) << " · 手牌 " << other->getHandCardNum();
            const auto* effects = other->getExclusiveEffect();
            for (size_t index = 0; index < exclusiveNames.size(); ++index) {
                if (effects[index]) std::cout << " · " << exclusiveNames[index];
            }
            std::cout << '\n';
        }
        std::cout << "  你的手牌 ";
        for (const int card : player.getHandCards()) std::cout << ' ' << cardLabel(card);
        std::cout << "\n\n";
    }

    static Options actions(GameGrail& game, PlayerEntity& player, int seat, const CommandRequest& request, bool usedBoot,
                           int pendingCause = 0) {
        Options choices;
        int allowed = ACTION_NONE;
        bool mayPass = false;
        for (const auto& command : request.commands()) {
            if (command.respond_id() == ACTION_NONE) mayPass = true;
            else allowed = command.respond_id();
        }
        const auto addAction = [&](std::unique_ptr<Action> action, const std::string& label, int priority) {
            if ((!usedBoot || action->action_type() != ACTION_SPECIAL) &&
                player.v_allow_action(action.get(), allowed, mayPass) == GE_SUCCESS)
                choices.push_back({label, std::move(action), priority});
        };
        const auto newAction = [seat](int type) {
            auto action = std::make_unique<Action>();
            action->set_action_type(type);
            action->set_src_id(seat);
            return action;
        };

        // A new quota replaces the previous fire-only restriction before the player attacks.
        auto* magicSwordsman = pendingCause ? dynamic_cast<MoJian*>(&player) : nullptr;
        for (const int card : player.playableCards()) {
            for (int target = 0; target < game.getGameMaxPlayers(); ++target) {
                auto* other = game.getPlayerEntity(target);
                const bool enemy = other->getColor() != player.getColor();
                const auto label = cardLabel(card) + " → " + seatName(target);
                const int priority = other->getHandCardNum() * 2;
                if(isDualBlade(card)){
                    for(int element:bladeElements(card)){
                        int effective=bladeAttackCard(card,element);
                        if(player.v_attack(effective,target,false)!=GE_SUCCESS)continue;
                        auto action=newAction(ACTION_ATTACK);action->add_card_ids(card);action->add_dst_ids(target);action->add_args(element);
                        addAction(std::move(action),label+" · "+cardName(effective),36+priority);
                    }
                    continue;
                }
                if (getCardByID(card)->getType() == TYPE_ATTACK &&
                    player.getCardElement(card) == getCardByID(card)->getElement() &&
                    (magicSwordsman ? magicSwordsman->validateAttack(card,target,true,pendingCause==XIU_LUO_LIAN_ZHAN)
                                    : player.v_attack(card,target)) == GE_SUCCESS) {
                    auto action = newAction(ACTION_ATTACK);
                    action->add_card_ids(card);
                    action->add_dst_ids(target);
                    addAction(std::move(action), label, 40 + priority);
                    continue;
                }
                bool valid = false;
                int magicPriority = 0;
                switch (getCardByID(card)->getName()) {
                case NAME_POISON:
                    valid = other->getRoleID()!=227;
                    magicPriority = enemy ? 35 : -30;
                    break;
                case NAME_WEAKEN:
                    valid = player.v_weaken(card, other) == GE_SUCCESS;
                    magicPriority = enemy ? 36 : -30;
                    break;
                case NAME_SHIELD:
                    valid = player.v_shield(card, other) == GE_SUCCESS;
                    magicPriority = enemy ? -30 : 24;
                    break;
                case NAME_MISSILE:
                    valid = enemy && player.v_missile(card, target) == GE_SUCCESS;
                    magicPriority = 44;
                    break;
                }
                if (valid) {
                    auto action = newAction(ACTION_MAGIC);
                    action->add_card_ids(card);
                    action->add_dst_ids(target);
                    addAction(std::move(action), label, magicPriority + priority);
                }
            }
        }
        for (auto& skill : localSkillActions(game, player, allowed, mayPass)) {
            if (usedBoot && skill.action.action_type() == ACTION_SPECIAL_SKILL) continue;
            if (pendingCause == JIE_JIAO_JIE_ZAO && player.getEnergy() == 1 && skill.action.action_id() == XING_HONG_SHI_ZI)
                continue; // The last stone is spent on the extra action itself.
            std::string label = skill.detail.empty() ? "发动" : skill.detail;
            for (const int card : skill.action.card_ids()) label += " · " + cardLabel(card);
            bool first = true;
            for (const int target : skill.action.dst_ids()) {
                label += first ? " → " : "、";
                label += roleTitle(game.getPlayerEntity(target)->getRoleID());
                first = false;
            }
            int priority = skill.priority;
            switch (skill.action.action_id()) {
            case FENG_ZHI_JIE_JING:
                priority = basicEffectRemovalPriority(game.getPlayerEntity(skill.action.dst_ids(0))->getColor()==player.getColor(),
                    skill.action.args(0));
                break;
            case FENG_YIN_PO_SUI: {
                const bool ally = game.getPlayerEntity(skill.action.dst_ids(0))->getColor()==player.getColor();
                priority = basicEffectRemovalPriority(ally,skill.action.card_ids(0));
                const int overflow = std::max(0,player.getHandCardNum()+1-player.getHandCardMax());
                if (overflow >= game.getTeamArea()->getMorale(player.getColor())) priority = -80;
                else if (overflow) priority -= 30;
                break;
            }
            case WU_XI_SHU_FU:
                if (game.getPlayerEntity(skill.action.dst_ids(0))->checkExclusiveEffect(EX_WU_XI_SHU_FU)==GE_SUCCESS)
                    priority = -60;
                break;
            case CHENG_JIE: {
                auto* donor = game.getPlayerEntity(skill.action.dst_ids(0));
                if (donor->getColor()!=player.getColor()) priority = 15;
                else if (player.getCrossNum()>=player.getCrossMax() || donor->getCrossNum()<=1) priority = -60;
                else priority = 9;
                break;
            }
            case MAO_XIAN_ZHE_TIAN_TANG:
                priority = refinementPriority(game,player,*game.getPlayerEntity(skill.action.dst_ids(0)),
                    skill.action.args(0),skill.action.args(1));
                break;
            case MO_RI_SHEN_PAN: priority=55; break;
            case SHENG_XIE_JU_BAO: case MO_NV_ZHI_NU_ATTACK: case DUO_CHONG_SHE_JI:
                priority=48+game.getPlayerEntity(skill.action.dst_ids(0))->getHandCardNum(); break;
            case QI_ZHA:
                priority=(skill.action.card_ids_size()==3 ? 45 : 33)+game.getPlayerEntity(skill.action.dst_ids(0))->getHandCardNum(); break;
            case SHENG_GUANG_BAO_LIE:
                priority=skill.action.args(0)==1 ? 47+3*skill.action.dst_ids_size() : 40; break;
            case SHENG_HUANG_MO_SHI: {
                const bool payHeal = skill.action.args(0) == 1;
                const int healLeft = player.getCrossNum() - (payHeal ? 2 : 0);
                const int faithLeft = player.getToken(0) - (payHeal ? 0 : 2);
                auto* team = game.getTeamArea();
                const int cannonCost = 4 + std::max(0,team->getMorale(1-player.getColor())-team->getMorale(player.getColor()));
                // Holy Light Burst needs one remaining heal; existing spells and Holy Hurricane still work in this form.
                const bool otherSpell = std::any_of(choices.begin(),choices.end(),[](const Option& option) {
                    const auto& action = static_cast<const Action&>(*option.reply);
                    return option.priority > 0 && (action.action_type() == ACTION_MAGIC || action.action_id() == SHENG_XIE_JU_BAO);
                });
                priority = (healLeft > 0 || (player.getToken(1) && faithLeft >= cannonCost) || otherSpell) ? 53 : 5;
                break;
            }
            case HUI_GUANG_PAO: {
                auto* team=game.getTeamArea();
                const bool behind=team->getMorale(player.getColor())<team->getMorale(1-player.getColor());
                priority=60+((skill.action.args(0)==1)==behind);
                break;
            }
            }
            priority += skillTargetBias(game,player,skill.action);
            choices.push_back({label,std::make_unique<Action>(std::move(skill.action)),priority,0,skill.detail});
        }

        auto* team = game.getTeamArea();
        const int color = player.getColor();
        const bool undergroundRules = player.getRoleID() == adventurerRole;
        auto buy = newAction(ACTION_SPECIAL);
        buy->set_action_id(SPECIAL_BUY);
        buy->add_args(undergroundRules ? std::min(2, 5 - team->getEnergy(color)) : 1);
        buy->add_args(undergroundRules ? 0 : 1);
        if (player.v_buy(buy.get()) == GE_SUCCESS)
            addAction(std::move(buy), "购买资源并摸牌", team->getEnergy(color) <= 3 ? 34 : 8);
        for (int gem = std::min(3, team->getGem(color)); gem >= 0; --gem) {
            const int crystal = 3 - gem;
            auto craft = newAction(ACTION_SPECIAL);
            craft->set_action_id(SPECIAL_SYNTHESIZE);
            craft->add_args(gem);
            craft->add_args(crystal);
            if (player.v_synthesize(craft.get(), team) == GE_SUCCESS)
                addAction(std::move(craft), "合成圣杯 · " + std::to_string(gem) + " 宝石 / " +
                    std::to_string(crystal) + " 水晶", synthesisPriority(*team,player,gem));
        }
        const int remainingEnergy = std::min(2, player.getEnergyMax() - player.getEnergy());
        for (int total = remainingEnergy; total >= 1; --total) {
            for (int gem = std::min(total,team->getGem(color)); gem >= 0; --gem) {
                const int crystal = total - gem;
                auto extract = newAction(ACTION_SPECIAL);
                extract->set_action_id(SPECIAL_EXTRACT);
                extract->add_args(gem);
                extract->add_args(crystal);
                if (player.v_extract(extract.get(), team) == GE_SUCCESS)
                    addAction(std::move(extract), "提炼 · " + std::to_string(gem) + " 宝石 / " +
                        std::to_string(crystal) + " 水晶", refinementPriority(game,player,player,gem,crystal));
            }
        }
        if (mayPass) addAction(newAction(ACTION_NONE), "放弃这次额外行动", 0);
        if (choices.empty()) addAction(newAction(ACTION_UNACTIONAL), "宣告无法行动", 0);
        return choices;
    }

    int extraActionPriority(GameGrail& game, PlayerEntity& player, const ACTION_QUOTA& quota) const {
        const int cause = quota.cause;
        if (cause == XUN_JIE_CI_FU && player.checkBasicEffectByName(cause) != GE_SUCCESS) return -1;
        if ((cause == SHEN_SHENG_ZHUI_JI && player.getCrossNum() < 1) ||
            (cause == YI_JI_WU_NIAN && player.getToken(0) < 4) ||
            (cause == CHI_SE_YI_SHAN && player.getToken(0) < 1) ||
            (cause == BU_QU_YI_ZHI && !player.getEnergy()) ||
            (cause == JIE_JIAO_JIE_ZAO && (!player.getEnergy() || !player.tapped()))) return -1;
        if (cause == BU_QU_YI_ZHI && player.getHandCardNum() + 1 - player.getHandCardMax() >=
            game.getTeamArea()->getMorale(player.getColor())) return -1;

        if (auto* sword = dynamic_cast<JianSheng*>(&player)) {
            if (!sword->canFollowUpWithAttack(cause)) return -1;
            if (cause == LIAN_XU_JI) return 4;
            return cause == JIAN_YING ? 1 : 3;
        }
        if (cause == DUO_CHONG_SHE_JI)
            return static_cast<MoGong&>(player).canStartMultiShot() ? 4 : -1;
        int variantPriority=0;
        if(variantExtraPriority(player,cause,variantPriority))return variantPriority;

        // Validate the exact attack, spell or hero skill the normal AI would actually choose.
        CommandRequest next;
        const int allowed = player.checkExclusiveEffect(EX_TIAO_XIN) == GE_SUCCESS ? ACTION_ATTACK : quota.allowAction;
        Coder::askForAction(player.getID(),allowed,true,next);
        const auto options = actions(game,player,player.getID(),next,usedBoot,cause);
        const bool canAct = std::any_of(options.begin(),options.end(),[](const Option& option) {
            return option.priority > 0;
        });
        if (cause == BU_QU_YI_ZHI && !canAct) {
            // Drawing safely and gaining sword aura both resolve before the extra attack.
            return player.getHandCardNum() < player.getHandCardMax() && player.getToken(0) < player.getTokenMax(0) ? 1 : -1;
        }
        if (!canAct) return -1;
        if (cause == CHI_SE_YI_SHAN) {
            const int overflow = std::max(0,player.getHandCardNum() + std::max(0,2-player.getCrossNum()) - player.getHandCardMax());
            if (overflow >= game.getTeamArea()->getMorale(player.getColor())) return -1;
        }
        switch (cause) {
        case XIU_LUO_LIAN_ZHAN: return 4;
        case XUN_JIE_CI_FU: return 2; // Uses the blessing card.
        case FA_LI_CHAO_XI: case BU_QU_YI_ZHI: case JIE_JIAO_JIE_ZAO:
        case SHEN_SHENG_ZHUI_JI: case YI_JI_WU_NIAN: case CHI_SE_YI_SHAN: return 1;
        default: return 3;
        }
    }

    Options responses(GameGrail& game, PlayerEntity& player, int seat, const Command& command) const {
        Options choices;
        const int kind = command.respond_id();
        auto skillRows=[&](LocalSkillResponses extra){
            Options options;
            if(extra.optional && !extra.choices.empty())options.push_back({"跳过本次技能",nullptr,0});
            for(auto& entry:extra.choices){
                std::string label=entry.detail;
                for(int c:entry.reply.card_ids())label+=" · "+cardLabel(c);
                for(int t:entry.reply.dst_ids())label+=" → "+roleTitle(game.getPlayerEntity(t)->getRoleID());
                options.push_back({label,std::make_unique<Respond>(std::move(entry.reply)),entry.priority,kind,entry.detail});
            }
            return options;
        };
        for(int i=0;i<game.getGameMaxPlayers();++i){
            auto* owner=dynamic_cast<AnniversaryHero*>(game.getPlayerEntity(i));
            if(owner && owner->isChoosing(seat,kind))return skillRows(owner->pendingResponses());
        }
        const auto addReply = [&](int value, const std::string& text, int priority, int card = -1, int target = -1) {
            auto reply = std::make_unique<Respond>();
            reply->set_respond_id(kind);
            reply->set_src_id(seat);
            reply->add_args(value);
            if (card >= 0) reply->add_card_ids(card);
            if (target >= 0) reply->add_dst_ids(target);
            choices.push_back({text, std::move(reply), priority});
        };
        switch (kind) {
        case RESPOND_REPLY_ATTACK:
        case RESPOND_BULLET: {
            const bool missile = kind == RESPOND_BULLET;
            addReply(RA_GIVEUP, "不应战，承受效果", 0);
            if(missile) for(const auto& pair:slothMissilePairs(player)){
                auto reply=std::make_unique<Respond>();
                reply->set_respond_id(kind);reply->set_src_id(seat);reply->add_args(RA_ATTACK);
                for(int card:pair)reply->add_card_ids(card);
                choices.push_back({"用两张同系牌转移魔弹",std::move(reply),32});
            }
            for (const int card : player.playableCards()) {
                if(!missile && isDualBlade(card)){
                    for(int element:bladeElements(card))for(int target=0;target<game.getGameMaxPlayers();++target){
                        int effective=bladeAttackCard(card,element);
                        if(player.v_reattack(effective,command.args(1),target,command.args(3),command.args(0),false)!=GE_SUCCESS)continue;
                        auto reply=std::make_unique<Respond>();reply->set_src_id(seat);reply->set_respond_id(kind);
                        reply->add_args(RA_ATTACK);reply->add_args(element);reply->add_card_ids(card);reply->add_dst_ids(target);
                        choices.push_back({cardLabel(card)+" · "+cardName(effective)+" → "+seatName(target),std::move(reply),26});
                    }
                    continue;
                }
                if ((missile || command.args(4)) && player.v_block(card) == GE_SUCCESS)
                    addReply(RA_BLOCK, "用 " + cardLabel(card) + " 抵挡", 30, card);
                if (missile && player.v_remissile(card) == GE_SUCCESS)
                    addReply(RA_ATTACK, "用 " + cardLabel(card) + " 转移魔弹", 40, card);
                if (!missile) {
                    for (int target = 0; target < game.getGameMaxPlayers(); ++target) {
                        if (player.v_reattack(card, command.args(1), target, command.args(3),
                                             command.args(0)) == GE_SUCCESS)
                            addReply(RA_ATTACK, "用 " + cardLabel(card) + " 应战 → " + seatName(target),
                                     30 + game.getPlayerEntity(target)->getHandCardNum(), card, target);
                    }
                }
            }
            break;
        }
        case RESPOND_HEAL: {
            const int cap = std::min(command.args(1), command.args(3));
            for (int used = 0; used <= cap; ++used)
                addReply(used, "消耗治疗 " + std::to_string(used), used);
            break;
        }
        case RESPOND_WEAKEN:
            addReply(0, "结束回合", 0);
            addReply(1, "承受摸牌，继续行动", player.getHandCardNum() < 4 ? 1 : -1);
            break;
        case RESPOND_ADDITIONAL_ACTION: {
            addReply(ACTION_NONE, "结束回合", 0);
            const auto quotas = player.getAdditionalAction();
            for (const int cause : command.args()) {
                if (player.v_additional_action(cause) != GE_SUCCESS) continue;
                int priority = 1;
                if (automatic || seat != 0) {
                    const auto quota = std::find_if(quotas.begin(),quotas.end(),[cause](const ACTION_QUOTA& q) {
                        return q.cause == cause;
                    });
                    priority = quota == quotas.end() ? -1 : extraActionPriority(game,player,*quota);
                }
                addReply(cause, "执行额外行动 #" + std::to_string(cause), priority);
            }
            break;
        }
        case RESPOND_DISCARD:
        case RESPOND_DISCARD_COVER: {
            auto selected = kind == RESPOND_DISCARD ? player.getHandCards() : player.getCoverCards();
            const int amount = command.args(1);
            const bool mayDecline = command.args_size() > 3 && command.args(3);
            if ((automatic || seat != 0) && mayDecline && command.args(0) == CHONG_YING_DISCARD &&
                game.getCurrentPlayerID() == seat) {
                // The caster's own optional discard cannot increase the next attack's damage.
                addReply(0,"保留手牌",0);
                break;
            }
            if (command.args(0) == MO_BAO_CHONG_JI || command.args(0) == SP_MO_BAO_CHONG_JI)
                selected.remove_if([](int card) { return getCardByID(card)->getType() != TYPE_MAGIC; });
            if (mayDecline && (amount < 1 || amount > static_cast<int>(selected.size()))) {
                addReply(0, "不弃牌，结算技能效果", 0);
                break;
            }
            if (amount < 1 || amount > static_cast<int>(selected.size())) break;
            auto reply = std::make_unique<Respond>();
            reply->set_respond_id(kind);
            reply->set_src_id(seat);
            reply->add_args(1);
            if (ui && seat == 0 && !automatic) {
                const auto picked = ui->discard(game, {selected.begin(), selected.end()}, amount, mayDecline,
                    kind == RESPOND_DISCARD_COVER);
                if (picked.empty()) { addReply(0, "不弃牌，结算技能效果", 0); break; }
                for (int card : picked) reply->add_card_ids(card);
            } else for (int i = 0; i < amount; ++i) {
                auto card = selected.begin();
                if (!automatic && seat == 0) {
                    std::cout << "\n选第 " << i + 1 << " 张牌，共 " << amount << " 张。\n";
                    int number = 1;
                    for (const int id : selected) std::cout << "  " << number++ << ". " << cardLabel(id) << '\n';
                    std::advance(card, choose("选择弃牌", 1, static_cast<int>(selected.size())) - 1);
                }
                reply->add_card_ids(*card);
                selected.erase(card);
            }
            choices.push_back({"确认弃牌", std::move(reply), 0});
            break;
        }
        default: {
            if (kind < 100) break;
            const auto use = [&](const std::vector<int>& args, int target = -1, int card = -1,
                                 const std::string& detail = "") {
                auto reply = std::make_unique<Respond>();
                reply->set_respond_id(kind);
                reply->set_src_id(seat);
                for (int arg : args) reply->add_args(arg);
                if (target >= 0) reply->add_dst_ids(target);
                if (card >= 0) reply->add_card_ids(card);
                std::string label = detail.empty() ? "发动" : detail;
                if (card >= 0) label += " · " + cardLabel(card);
                if (target >= 0) label += " → " + roleTitle(game.getPlayerEntity(target)->getRoleID());
                int priority=1;
                if (target>=0 && kind==NIAN_DAN)
                    priority += game.getPlayerEntity(target)->getHandCardNum();
                choices.push_back({label,std::move(reply),priority,kind,detail});
            };
            switch (kind) {
            case LIE_FENG_JI: case SI_LIE: case XUE_XING_PAO_XIAO: case XUE_YING_KUANG_DAO:
            case JING_ZHUN_SHE_JI: case QIAN_XING: case LIAN_MIN: case TIAN_QIANG:
            case AN_YING_NING_JU: case HEI_AN_ZHEN_CHAN: case BU_XIU: case SHEN_SHENG_QI_SHI:
            case QI_DAO: case WEI_LI_CI_FU: case LING_LI_BENG_JIE: case LING_HUN_ZENG_FU:
            case MING_JING_ZHI_SHUI: case NU_HOU: case SI_DOU:
            case XING_HONG_SHENG_YUE: case SHA_LU_SHENG_YAN: case JING_LING_MI_YI_BOOT:
            case XIN_YUE_BI_HU: case WU_ZHE_CAN_XIN: case FU_WEN_GAI_ZAO:
            case YI_SHI_ZHONG_DUAN: case ZHONG_CAI_YI_SHI:
            case XU_LI_YI_JI: case BAI_SHI_HUAN_LONG_QUAN:
                use({1});
                break;
            case XU_LI_CANG_YAN: case CANG_YAN_ZHI_HUN:
                if (kind == XU_LI_CANG_YAN) use({1},-1,-1,"蓄力一击 · 增加 1 斗气");
                use({2},-1,-1,"苍炎之魂 · 消耗 1 斗气");
                break;
            case NIAN_DAN:
                for (int target = 0; target < game.getGameMaxPlayers(); ++target)
                    if (game.getPlayerEntity(target)->getColor() != player.getColor())
                        use({1},target,-1,"增加 1 斗气，造成 1 点法术伤害");
                break;
            case YING_LING_ZHAO_HUAN:
                use({1,0},-1,-1,"消耗 1 能量，增加 1 点伤害");
                for (int card : player.getHandCards())
                    if (getCardByID(card)->getType() == TYPE_MAGIC)
                        use({1,1},-1,card,"消耗 1 能量并弃置法术牌，增加 2 点伤害");
                break;
            case FA_LI_HU_DUN:
                for (int card : player.getHandCards())
                    if (getCardByID(card)->getType() == TYPE_MAGIC)
                        use({1},-1,card,"展示并弃置法术牌");
                if (choices.empty()) addReply(0,"继续结算",0);
                break;
            case AN_ZHI_ZHANG_BI:
                for (int card : player.getHandCards())
                    if (getCardByID(card)->getType() == TYPE_MAGIC || getCardByID(card)->getElement() == ELEMENT_THUNDER)
                        use({1},-1,card,"展示并弃置");
                if (choices.empty()) addReply(0,"继续结算",0);
                break;
            case TI_SHEN_WAN_OU:
                for (int target = 0; target < game.getGameMaxPlayers(); ++target) {
                    if (target == seat || game.getPlayerEntity(target)->getColor() != player.getColor()) continue;
                    for (int card : player.getHandCards())
                        if (getCardByID(card)->getType() == TYPE_MAGIC)
                            use({1},target,card,"弃法术牌，令目标摸 1 张牌");
                }
                break;
            case LING_HUN_LIAN_JIE_REACT:
                addReply(0,"不转移伤害",0);
                for (int soul = 1; soul <= std::min(player.getToken(1),static_cast<int>(command.args(0))); ++soul)
                    use({soul},-1,-1,"消耗 " + std::to_string(soul) + " 蓝魂，转移等量伤害");
                return choices;
            case DI_QIANG:
                for (int heal = 1; heal <= std::min(4,player.getCrossNum()); ++heal)
                    use({heal},-1,-1,"消耗 " + std::to_string(heal) + " 治疗，增加等量伤害");
                break;
            case ZI_DONG_TIAN_CHONG:
                if (player.getGem()) {
                    use({1},-1,-1,"将宝石转为水晶，增加 2 信仰");
                    use({2},-1,-1,"将宝石转为水晶，增加 2 治疗");
                }
                if (player.getEnergy()) {
                    use({3},-1,-1,"消耗 1 能量，增加 1 信仰");
                    use({4},-1,-1,"消耗 1 能量，增加 1 治疗");
                }
                return choices;
            case MO_GUAN_CHONG_JI: case MO_GUAN_CHONG_JI_HIT:
                for (int card : player.getCoverCards())
                    if (getCardByID(card)->getElement() == ELEMENT_FIRE)
                        use({1},-1,card,"移除此火系盖牌");
                if (choices.empty()) addReply(0,"跳过本次技能",0);
                break;
            case YIN_YANG_ZHUAN_HUAN:
            case SHI_SHEN_ZHOU_SHU: {
                const bool protect = kind == SHI_SHEN_ZHOU_SHU;
                addReply(0,protect ? "不发动式神咒束" : "不发动阴阳转换，承受攻击",0);
                const int source = command.args(0);
                const int incomingCard = command.args(1);
                for (const int card : player.getHandCards()) {
                    if (!protect && player.v_block(card) == GE_SUCCESS) {
                        addReply(1,"用 " + cardLabel(card) + " 抵挡",30,card);
                        continue;
                    }
                    for (int target = 0; target < game.getGameMaxPlayers(); ++target) {
                        if (player.v_reattack(card,incomingCard,target,source,RATE_NORMAL) != GE_SUCCESS) continue;
                        use(protect ? std::vector<int>{1} : std::vector<int>{1,1},target,card,"应战");
                        if (player.tapped()) {
                            use(protect ? std::vector<int>{2} : std::vector<int>{1,2},target,card,"应战并转换");
                            if (player.getToken(0) < player.getTokenMax(0))
                                use(protect ? std::vector<int>{3} : std::vector<int>{1,3},target,card,"应战并转换，增加鬼火");
                        }
                    }
                }
                return choices;
            }
                break;
            case LING_HUN_ZHUAN_HUAN:
                if (player.getToken(0) > 0 && player.getToken(1) < player.getTokenMax(1))
                    use({0},-1,-1,"黄魂转为蓝魂");
                if (player.getToken(1) > 0 && player.getToken(0) < player.getTokenMax(0))
                    use({1},-1,-1,"蓝魂转为黄魂");
                break;
            case LING_HUN_LIAN_JIE: case XI_WANG_FU_GE_QU:
                for (int target = 0; target < game.getGameMaxPlayers(); ++target) {
                    if (kind == XI_WANG_FU_GE_QU ? target == (int)command.args(0) : target == seat) continue;
                    if (game.getPlayerEntity(target)->getColor() == player.getColor()) use({1},target);
                }
                break;
            case DU_FEN:
                for (const int card : player.getCoverCards()) use({1},-1,card);
                break;
            default: {
                auto extra = localSkillResponses(game,player,command);
                if (!extra.handled) throw std::runtime_error("未知技能响应 #" + std::to_string(kind));
                return skillRows(std::move(extra));
            }
            }
            if (!choices.empty()) choices.insert(choices.begin(), {"跳过本次技能",nullptr,0});
            break;
        }
        }
        return choices;
    }
};

using CardStorage = std::array<std::unique_ptr<CardEntity>, CARDSUM>;

void loadCards(CardStorage& records) {
    std::wstring path = executablePath();
    path = path.substr(0, path.find_last_of(L"/\\") + 1) + L"cardDB.txt";
    std::unique_ptr<FILE, decltype(&std::fclose)> file(_wfopen(path.c_str(), L"rb"), &std::fclose);
    if (!file) throw std::runtime_error("Missing cardDB.txt beside GrailOffline.exe");
    for (int index = 0; index < CARDSUM; ++index) {
        std::array<char, 512> line{};
        if (!std::fgets(line.data(), static_cast<int>(line.size()), file.get()))
            throw std::runtime_error("Card data is incomplete");
        records[index] = std::make_unique<CardEntity>(line.data());
        if (records[index]->getID() != index) throw std::runtime_error("Unexpected card ID");
        cardList[index] = records[index].get();
    }
}

void play(int perTeam, bool automatic, unsigned seed, MatchUi* ui, int requestedRole, const RolePool& pool) {
    std::srand(seed);
    LocalController controller(automatic, ui, requestedRole, pool);
    GameGrailConfig config(2 * perTeam, ROLE_STRATEGY_ANY,
        false, false, false, SEAT_MODE_RANDOM, true);
    GameGrail game(&config);
    game.setOfflineBridge(controller);
    for (int seat = 0; seat < 2 * perTeam; ++seat) {
        int assigned = -1;
        if (game.playerEnterIntoTable(std::to_string(seat), seatName(seat), assigned) != GE_SUCCESS)
            throw std::runtime_error("Cannot seat player");
        game.getPlayerContext(assigned)->setReady(true);
    }
    game.exec();
    const int winner = game.m_tableLog.winner;
    if (ui) {
        ui->finish(game);
    } else if (automatic) {
        std::cout << "PASS mode=" << perTeam << "v" << perTeam << " seed=" << seed
                  << " rounds=" << game.m_roundId << " winner=" << winner << '\n';
    } else {
        std::cout << "\n" << teamName(winner) << " 获胜 | "
                  << (winner == game.getPlayerEntity(0)->getColor() ? "你赢了" : "你输了") << "\n\n";
    }
}

} // namespace

int main(int argc, char** argv) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    const bool bridge = argc > 1 && std::string(argv[1]) == "--bridge";
    try {
        if (argc == 2 && std::string(argv[1]) == "--cards") return runCardGallery();
        if (argc == 2 && std::string(argv[1]) == "--verify-assets") return verifyCardGallery();
        CardStorage cards;
        loadCards(cards);
        if (bridge || (argc > 1 && std::string(argv[1]) == "--simulate")) {
            if (argc < 4 || argc > 6) throw std::runtime_error("Expected mode, seed, optional role and role pool");
            const int size = std::stoi(argv[2]);
            const auto seed = static_cast<unsigned>(std::stoul(argv[3]));
            if (size != 2 && size != 3) throw std::runtime_error("Match size must be 2 or 3");
            MatchUi ui;
            const int role = argc >= 5 ? std::stoi(argv[4]) : 0;
            const RolePool pool = argc == 6 ? parseRolePool(argv[5], size * 2) : allRoles;
            if (role && std::find(pool.begin(), pool.end(), role) == pool.end())
                throw std::runtime_error("指定角色不在本局卡池中");
            play(size, !bridge, seed, bridge ? &ui : nullptr, role, pool);
            return 0;
        }
        std::cout << "星杯单机对战\n";
        while (true) {
            const int mode = choose("1. 2v2    2. 3v3", 1, 2) + 1;
            const RolePool pool = chooseRolePool(mode * 2);
            play(mode, false, static_cast<unsigned>(std::time(nullptr)), nullptr, 0, pool);
        }
    } catch (const QuitMatch&) {
        return 0;
    } catch (const std::exception& error) {
        if (bridge) MatchUi::error(error.what());
        else std::cerr << error.what() << '\n';
        return 1;
    } catch (const GrailError& error) {
        if (bridge) MatchUi::error("Rules engine stopped (" + std::to_string(error) + ")");
        else std::cerr << "Rules engine stopped (" << error << ")\n";
        return 1;
    }
}
