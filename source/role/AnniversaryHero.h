#pragma once
#include "../GameGrail.h"
#include "../local_skills.h"

struct AnnivOption {
    int skill;
    std::vector<int> cards, targets, args;
    int score = 12;
    std::string label;
    int type = ACTION_MAGIC_SKILL;
};

class AnniversaryHero : public PlayerEntity {
public:
    AnniversaryHero(GameGrail* game, int seat, int role, int color);
    virtual std::vector<AnnivOption> activeSkills() { return {}; }
    virtual int resolveSkill(int& step, const AnnivOption& move) { return GE_INVALID_ACTION; }
    virtual void onHeal(int target, int requested, int gained) {}
    virtual void onHealSpent(int target,int before,int after) {}
    virtual bool blocksHeal(int target) { return false; }
    virtual int handLimitModifier(int target) { return 0; }
    virtual void onExtract(int seat, int gems, int crystals) {}
    virtual int replaceHarmDraw(int target, const HARM& harm) { return -1; }
    virtual bool suppressesBasicEffects(int seat) { return false; }
    virtual int followsSeat() const { return -1; }
    virtual std::vector<std::string> markersFor(int seat) const { return {}; }
    int ask(int skill, const std::vector<AnnivOption>& choices, bool optional = true);
    int askAs(int chooser, int skill, const std::vector<AnnivOption>& choices, bool optional = true);
    int sid(int index) const { return roleID * 100 + index; }
    void notice(int skill, int target = -1);
    void draw(int target, int n, int skill);
    void damage(int target, int n, int skill);
    void discard(const std::vector<int>& cards, int skill);
    void pay(int n, bool gemsOnly = false);
    std::vector<int> players(int team = -1);
    std::vector<LocalSkillAction> legalActions(int allowed, bool mayPass);
    bool isChoosing(int seat, int skill) const { return pending && pendingSeat == seat && pendingSkill == skill; }
    LocalSkillResponses pendingResponses();
    int v_magic_skill(Action*) override;
    int v_attack_skill(Action*) override;
    int v_special_skill(Action*) override;
    int p_magic_skill(int&, Action*) override;
    int p_attack_skill(int&, Action*) override;
    int p_special_skill(int&, Action*) override;
private:
    int perform(int&, Action*);
    int validate(Action*);
    const std::vector<AnnivOption>* pending = nullptr;
    int pendingSkill = 0;
    int pendingSeat = -1;
    bool pendingOptional = true;
};
