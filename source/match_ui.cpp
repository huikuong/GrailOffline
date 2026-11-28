#include "match_ui.h"
#include "role/AnniversaryHero.h"
#include "GameGrail.h"
#include "card_catalog.h"

#include <algorithm>
#include <iostream>
#include <set>
#include <sstream>

namespace {

void quoted(const std::string& text, std::ostream& out = std::cout) {
    static const char* hex = "0123456789abcdef";
    out << '"';
    for (const unsigned char character : text) {
        if (character == '"' || character == '\\') out << '\\' << character;
        else if (character < 32) out << "\\u00" << hex[character >> 4] << hex[character & 15];
        else out << character;
    }
    out << '"';
}

void writeTeam(std::ostream& out, TeamArea& area, int color) {
    out << "{\"morale\":" << area.getMorale(color) << ",\"cup\":" << area.getCup(color)
              << ",\"gem\":" << area.getGem(color) << ",\"crystal\":" << area.getCrystal(color) << '}';
}

void writeCard(int id, std::ostream& out = std::cout) {
    auto* card = getCardByID(id);
    out << "{\"id\":" << id << ",\"name\":" << card->getName()
              << ",\"element\":" << card->getElement() << ",\"property\":" << card->getProperty() << '}';
}

void writeIds(const std::vector<int>& ids) {
    std::cout << '[';
    for (size_t i = 0; i < ids.size(); ++i) {
        if (i) std::cout << ',';
        std::cout << ids[i];
    }
    std::cout << ']';
}

void writeOptions(const std::vector<UiChoice>& choices) {
    std::cout << ",\"options\":[";
    for (size_t index = 0; index < choices.size(); ++index) {
        if (index) std::cout << ',';
        const auto& option = choices[index];
        std::cout << "{\"label\":";
        quoted(option.label);
        std::cout << ",\"card\":" << option.card << ",\"target\":" << option.target
                  << ",\"skill\":" << option.skill << ",\"category\":";
        quoted(option.category);
        std::cout << ",\"move\":";
        quoted(option.move);
        std::cout << ",\"variant\":";
        quoted(option.variant);
        std::cout << ",\"cards\":";
        writeIds(option.cards);
        std::cout << ",\"targets\":";
        writeIds(option.targets);
        if (!option.energy.empty()) { std::cout << ",\"energy\":"; writeIds(option.energy); }
        if (option.effect >= 0) std::cout << ",\"effect\":" << option.effect;
        if (option.orderedCards) std::cout << ",\"orderedCards\":true";
        if (option.orderedTargets) std::cout << ",\"orderedTargets\":true";
        if (option.continuation) std::cout << ",\"continuation\":true";
        std::cout << '}';
    }
    std::cout << ']';
}

void writeIncoming(const network::Command& command) {
    const int kind = command.respond_id();
    int source, target = 0, card = -1, name = 0;
    const char* type;
    switch (kind) {
    case RESPOND_REPLY_ATTACK:
        if (command.args_size() < 4) return;
        type = "attack"; source = command.args(3); target = command.args(2); card = command.args(1);
        break;
    case RESPOND_BULLET:
        if (command.args_size() < 2) return;
        type = "missile"; source = command.args(1); target = command.args(0); name = NAME_MISSILE;
        break;
    case RESPOND_HEAL:
        if (command.args_size() >= 2)
            std::cout << ",\"incoming\":{\"kind\":\"hurt\",\"target\":" << command.args(0)
                      << ",\"amount\":" << command.args(1) << '}';
        return;
    case YIN_YANG_ZHUAN_HUAN:
    case SHI_SHEN_ZHOU_SHU:
        if (command.args_size() < 2) return;
        type = kind == SHI_SHEN_ZHOU_SHU ? "intercept" : "attack";
        source = command.args(0); card = command.args(1);
        if (kind == SHI_SHEN_ZHOU_SHU) target = -1; // The request names the attacker, not the protected ally.
        break;
    default: return;
    }
    if (card >= 0 && card <= virtualAttack(ELEMENT_DARKNESS,PROPERTY_HOLY)) name = getCardByID(card)->getName();
    std::cout << ",\"incoming\":{\"kind\":\"" << type << "\",\"source\":" << source
              << ",\"target\":" << target << ",\"name\":" << name << '}';
}

size_t readChoice(size_t count) {
    for (std::string line; std::getline(std::cin, line);) {
        if (line == "q") break;
        std::istringstream data(line);
        size_t selection;
        char extra;
        if (data >> selection && !(data >> extra) && selection < count) return selection;
    }
    throw QuitMatch{};
}

} // namespace

void MatchUi::log(const std::string& text) {
    events.push_back(text);
    ++logSequence;
}

void MatchUi::animate(GameGrail& game, BattleEvent event) {
    if (!game.roleInited) return;
    if (event.kind == "skill" && !battleEvents.empty()) {
        const auto& previous = battleEvents.back();
        if (!previous.board.empty() && previous.kind == event.kind && previous.source == event.source &&
            previous.value == event.value && previous.targets == event.targets) return;
    }
    std::ostringstream out;
    writePosition(out, game);
    event.board = out.str();
    event.logSequence = logSequence;
    battleEvents.push_back(std::move(event));
    ++battleSequence;
}

void MatchUi::phase(GameGrail& game, const std::string& next) {
    const int owner = game.getCurrentPlayerID();
    if (next == turnPhase && owner == phaseOwner) return;
    phaseOwner = owner;
    turnPhase = next;
    const int phase = next == "start" ? 0 : next == "action" ? 1 : 2;
    animate(game, {"phase",owner,-1,phase});
}

int MatchUi::draft(const std::vector<int>& roles) {
    std::cout << "{\"type\":\"draft\",\"roles\":[";
    for (size_t index = 0; index < roles.size(); ++index) {
        if (index) std::cout << ',';
        std::cout << "{\"id\":" << roles[index] << ",\"title\":";
        quoted(roleTitle(roles[index]));
        std::cout << '}';
    }
    std::cout << "]}\n" << std::flush;
    return roles.at(readChoice(roles.size()));
}

void MatchUi::writePosition(std::ostream& out, GameGrail& game) const {
    auto& team = *game.getTeamArea();
    out << "\"round\":" << game.m_roundId << ",\"active\":" << game.getCurrentPlayerID()
              << ",\"tableStart\":" << game.room_info.player_infos().Get(0).id()
              << ",\"firstPlayer\":" << game.m_firstPlayerID
              << ",\"turnPhase\":";
    quoted(turnPhase, out);
    out << ",\"red\":";
    writeTeam(out, team, RED);
    out << ",\"blue\":";
    writeTeam(out, team, BLUE);
    out << ",\"seats\":[";
    for (int seat = 0; seat < game.getGameMaxPlayers(); ++seat) {
        if (seat) out << ',';
        auto& player = *game.getPlayerEntity(seat);
        out << "{\"seat\":" << seat << ",\"team\":" << player.getColor()
                  << ",\"next\":" << player.getPost()->getID()
                  << ",\"role\":" << player.getRoleID() << ",\"title\":";
        quoted(roleTitle(player.getRoleID()), out);
        out << ",\"playerName\":";
        quoted(game.getPlayerContext(seat)->getName(),out);
        const auto& last = game.lastPlayed[seat];
        if (last.id >= 0) {
            out << ",\"lastPlay\":{\"timing\":\"" << (last.timing == CardTiming::response ? "response" : "active") << "\",\"card\":";
            writeCard(last.id,out);
            out << '}';
        }
        out << ",\"handCount\":" << player.getHandCardNum() << ",\"heal\":" << player.getCrossNum()
                  << ",\"cover\":" << player.getCoverCardNum() << ",\"gem\":" << player.getGem()
                  << ",\"crystal\":" << player.getCrystal() << ",\"tapped\":" << (player.tapped() ? "true" : "false")
                  << ",\"tokens\":[";
        for (int token = 0; token < 3; ++token) {
            if (token) out << ',';
            out << "{\"count\":" << player.getToken(token) << ",\"limit\":" << player.getTokenMax(token) << '}';
        }
        out << "],\"exclusive\":[";
        bool first = true;
        for (int effect = 0; effect < EXCLUSIVE_NUM; ++effect) {
            if (!player.getExclusiveEffect()[effect]) continue;
            if (!first) out << ',';
            out << effect;
            first = false;
        }
        out << "],\"markers\":[";
        first = true;
        for (int i=0;i<game.getGameMaxPlayers();++i) {
            auto* owner=dynamic_cast<AnniversaryHero*>(game.getPlayerEntity(i));
            if (owner) for (const auto& label : owner->markersFor(seat)) {
                if (!first) out << ',';
                quoted(label,out);
                first=false;
            }
        }
        out << "],\"publicCover\":[";
        first=true;
        if(player.getRoleID()==203 || player.getRoleID()==213 || player.getRoleID()==216 ||
           player.getRoleID()==201 || player.getRoleID()==202)for(int c:player.getCoverCards()){
            if(!first)out<<',';writeCard(c,out);first=false;
        }
        out << "],\"effects\":[";
        first = true;
        for (const auto& effect : player.getBasicEffect()) {
            if (!first) out << ',';
            out << (effect.asName ? effect.asName : getCardByID(effect.card)->getName());
            first = false;
        }
        out << "],\"effectCards\":[";
        first = true;
        for (const auto& effect : player.getBasicEffect()) {
            if (!first) out << ',';
            if(effect.asName==EFFECT_TRICKY) out << "{\"id\":" << 1000+seat << ",\"name\":22603,\"element\":0,\"property\":0}";
            else writeCard(effect.card, out);
            first = false;
        }
        out << "]}";
    }
    out << "],\"hand\":[";
    bool first = true;
    for (const int card : game.getPlayerEntity(0)->getHandCards()) {
        if (!first) out << ',';
        writeCard(card, out);
        first = false;
    }
    out << "],\"coverCards\":[";
    first = true;
    for (const int card : game.getPlayerEntity(0)->getCoverCards()) {
        if (!first) out << ',';
        writeCard(card, out);
        first = false;
    }
    out << ']';
}

void MatchUi::writeBoard(GameGrail& game, bool fullLog) {
    std::cout << ',';
    writePosition(std::cout, game);
    std::cout << ",\"logSequence\":" << logSequence << ",\"log\":[";
    bool first = true;
    const size_t start = !fullLog && events.size() > 100 ? events.size()-100 : 0;
    for (size_t index = start; index < events.size(); ++index) {
        if (!first) std::cout << ',';
        quoted(events[index]);
        first = false;
    }
    std::cout << "],\"visuals\":[";
    while (battleEvents.size() > 128 && battleEvents.front().board.empty()) battleEvents.pop_front();
    unsigned sequence = battleSequence - static_cast<unsigned>(battleEvents.size());
    first = true;
    for (auto& event : battleEvents) {
        if (!first) std::cout << ',';
        std::cout << "{\"id\":" << ++sequence << ",\"kind\":";
        quoted(event.kind);
        std::cout << ",\"source\":" << event.source << ",\"target\":" << event.target;
        if (event.kind == "card") {
            std::cout << ",\"card\":";
            writeCard(event.value);
        } else {
            std::cout << ",\"amount\":" << event.value;
        }
        if (!event.targets.empty()) {
            std::cout << ",\"targets\":[";
            for (size_t i = 0; i < event.targets.size(); ++i) {
                if (i) std::cout << ',';
                std::cout << event.targets[i];
            }
            std::cout << ']';
        }
        if (!event.board.empty()) {
            std::cout << ",\"board\":{" << event.board << "},\"logSequence\":" << event.logSequence;
            event.board.clear();
        }
        std::cout << '}';
        first = false;
    }
    std::cout << ']';
    while (battleEvents.size() > 128) battleEvents.pop_front();
}

size_t MatchUi::choose(GameGrail& game, const std::string& phase, const std::vector<UiChoice>& choices,
                       const network::Command* response) {
    std::cout << "{\"type\":\"decision\",\"phase\":";
    quoted(phase);
    writeBoard(game);
    if (response) writeIncoming(*response);
    std::set<int> visible;
    for(const auto& c:choices)for(int id:c.cards)if(id>=0)visible.insert(id);
    std::cout << ",\"choiceCards\":[";
    bool first=true;
    for(int card:visible){if(!first)std::cout<<',';writeCard(card);first=false;}
    std::cout << ']';
    writeOptions(choices);
    std::cout << "}\n" << std::flush;
    return readChoice(choices.size());
}

std::vector<int> MatchUi::discard(GameGrail& game, std::vector<int> available, int count, bool mayDecline, bool cover) {
    std::vector<int> picked;
    // Numeric input still accepts one card at a time for existing bridge clients.
    while (static_cast<int>(picked.size()) < count) {
        const int remaining = count - static_cast<int>(picked.size());
        const bool optional = mayDecline && picked.empty();
        std::cout << "{\"type\":\"decision\",\"phase\":";
        quoted(cover ? "选择要弃的盖牌" : "选择弃牌");
        writeBoard(game);
        std::cout << ",\"discard\":{\"count\":" << remaining << ",\"optional\":" << (optional ? "true" : "false")
                  << ",\"cover\":" << (cover ? "true" : "false") << ",\"cards\":";
        writeIds(available);
        std::cout << '}';
        std::vector<UiChoice> choices;
        for (int card : available) {
            UiChoice item{"弃牌 #" + std::to_string(card), card};
            item.move = "弃牌";
            item.cards = {card};
            choices.push_back(std::move(item));
        }
        if (optional) {
            UiChoice skip{"不弃牌，结算技能效果"};
            skip.move = skip.label;
            choices.push_back(std::move(skip));
        }
        writeOptions(choices);
        std::cout << "}\n" << std::flush;
        for (std::string line;;) {
            if (!std::getline(std::cin, line) || line == "q") throw QuitMatch{};
            std::istringstream input(line);
            std::string verb;
            input >> verb;
            if (verb == "cards") {
                std::vector<int> batch;
                int id;
                bool valid = true;
                while (input >> id) {
                    if (std::find(available.begin(), available.end(), id) == available.end() ||
                        std::find(batch.begin(), batch.end(), id) != batch.end()) { valid = false; break; }
                    batch.push_back(id);
                }
                if (!valid || !input.eof()) continue;
                if (optional && batch.empty()) return {};
                if (static_cast<int>(batch.size()) != remaining) continue;
                picked.insert(picked.end(), batch.begin(), batch.end());
                return picked;
            }
            std::istringstream numeric(line);
            size_t index;
            char extra;
            if (!(numeric >> index) || numeric >> extra || index >= choices.size()) continue;
            if (index == available.size()) return {};
            picked.push_back(available[index]);
            available.erase(available.begin() + index);
            break;
        }
    }
    return picked;
}

void MatchUi::finish(GameGrail& game) {
    std::cout << "{\"type\":\"finished\",\"winner\":" << game.m_tableLog.winner;
    writeBoard(game,true);
    int best = 0;
    for (int seat = 0; seat < game.getGameMaxPlayers(); ++seat)
        best = std::max(best,game.performance[seat].score());
    std::cout << ",\"ratings\":[";
    for (int seat = 0; seat < game.getGameMaxPlayers(); ++seat) {
        const auto& row = game.performance[seat];
        if (seat) std::cout << ',';
        std::cout << "{\"seat\":" << seat << ",\"damage\":" << row.damage << ",\"created\":" << row.created
                  << ",\"refined\":" << row.refined << ",\"cups\":" << row.cups << ",\"score\":" << row.score()
                  << ",\"mvp\":" << (row.score() == best ? "true" : "false") << '}';
    }
    std::cout << ']';
    std::cout << "}\n" << std::flush;
}

void MatchUi::error(const std::string& text) {
    std::cout << "{\"type\":\"error\",\"message\":";
    quoted(text);
    std::cout << "}\n" << std::flush;
}
