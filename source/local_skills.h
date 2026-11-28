#pragma once
#include "action_respond.pb.h"
#include <string>
#include <vector>

class GameGrail;
class PlayerEntity;

struct LocalSkillAction {
    network::Action action;
    std::string detail;
    int priority = 12;
};

std::vector<LocalSkillAction> localSkillActions(GameGrail&, PlayerEntity&, int allowed, bool mayPass);
int basicEffectRemovalPriority(bool friendly, int effectCard);

struct LocalSkillReply {
    network::Respond reply;
    std::string detail;
    int priority;
};
struct LocalSkillResponses {
    bool handled = true;
    bool optional = true;
    std::vector<LocalSkillReply> choices;
};
LocalSkillResponses localSkillResponses(GameGrail&, PlayerEntity&, const network::Command&);
