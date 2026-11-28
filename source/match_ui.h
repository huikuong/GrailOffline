#pragma once

#include <deque>
#include <iosfwd>
#include <string>
#include <vector>

class GameGrail;
namespace network { class Command; }

struct UiChoice {
    std::string label;
    int card = -1;
    int target = -1;
    int skill = 0;
    std::string category = "respond";
    std::string move;
    std::string variant;
    std::vector<int> cards, targets, energy;
    int effect = -1;
    bool orderedCards = false;
    bool orderedTargets = false;
    bool continuation = false;
};

struct QuitMatch {};

struct BattleEvent {
    std::string kind;
    int source;
    int target;
    int value;
    std::vector<int> targets;
    std::string board;
    unsigned logSequence = 0;
};

class MatchUi {
public:
    void log(const std::string& text);
    void animate(GameGrail& game, BattleEvent event);
    void phase(GameGrail& game, const std::string& next);
    int draft(const std::vector<int>& roles);
    size_t choose(GameGrail& game, const std::string& phase, const std::vector<UiChoice>& choices,
                  const network::Command* response);
    std::vector<int> discard(GameGrail& game, std::vector<int> available, int count, bool mayDecline, bool cover);
    void finish(GameGrail& game);
    static void error(const std::string& text);

private:
    void writeBoard(GameGrail& game, bool fullLog = false);
    void writePosition(std::ostream& out, GameGrail& game) const;
    std::deque<std::string> events;
    std::deque<BattleEvent> battleEvents;
    unsigned battleSequence = 0;
    unsigned logSequence = 0;
    std::string turnPhase = "start";
    int phaseOwner = -1;
};
