#include "ai_resources.h"
#include "GameGrail.h"

namespace {
enum class SkillCosts { anyEnergy, gemsOnly, both, gemWithEnergyDamage };

// Personal skill costs on the role cards. Team payments and stones gained as rewards are excluded.
SkillCosts skillCosts(int role) {
    switch (role) {
    case 5: case 11: case 224:
        return SkillCosts::gemWithEnergyDamage;
    case 2: case 8: case 9: case 10: case 13:
    case 17: case 22: case 23: case 31: case 36: case 108:
    case 206: case 214: case 215: case 217: case 229: case 231:
        return SkillCosts::gemsOnly;
    case 6: case 14: case 16: case 21: case 24: case 26:
    case 27: case 32: case 34: case 35: case 37:
    case 210: case 211: case 212: case 223:
        return SkillCosts::both;
    default:
        return SkillCosts::anyEnergy;
    }
}

bool canFinishWithCup(TeamArea& team, int color) {
    return team.getCup(color) >= 4 || team.getMorale(1-color) <= 1;
}

bool hasBloodRoseAlly(GameGrail& game, int color) {
    for (int seat = 0; seat < game.getGameMaxPlayers(); ++seat) {
        auto& player = *game.getPlayerEntity(seat);
        if (player.getColor() == color && player.getRoleID() == 34) return true;
    }
    return false;
}

bool teammateCanDrawForCup(GameGrail& game, PlayerEntity& actor) {
    for (int seat = 0; seat < game.getGameMaxPlayers(); ++seat) {
        auto& player = *game.getPlayerEntity(seat);
        if (seat != actor.getID() && player.getColor() == actor.getColor() &&
            player.getHandCardNum() + 3 <= player.getHandCardMax()) return true;
    }
    return false;
}
}

int synthesisPriority(TeamArea& team, PlayerEntity& actor, int gemsSpent) {
    const int color = actor.getColor();
    if (canFinishWithCup(team,color)) return 100 - gemsSpent;

    // Synthesis also draws three. At low morale, a full hand makes the next hit dangerous.
    int score = 43 + 2 * team.getCup(color) + (team.getEnergy(color) - 3);
    if (actor.getHandCardNum() <= 1) score += 10;
    if (team.getMorale(1-color) <= 3) score += 5;
    if (team.getMorale(color) <= 3 && actor.getHandCardMax() - actor.getHandCardNum() == 3) score -= 7;
    return score - gemsSpent;
}

int refinementPriority(GameGrail& game, PlayerEntity& actor, PlayerEntity& recipient, int gems, int crystals) {
    auto& team = *game.getTeamArea();
    const int color = actor.getColor();
    const int total = gems + crystals;
    const int role = recipient.getRoleID();
    const auto costs = skillCosts(role);
    const bool damageFromEnergy = costs == SkillCosts::gemWithEnergyDamage;
    const bool hasActivationGem = recipient.getGem() + gems > 0;
    const bool canConvertCrystal = crystals > 0 && (costs == SkillCosts::gemsOnly || damageFromEnergy) &&
        hasBloodRoseAlly(game,color);
    // Filling the last slot with crystals can prevent this role from ever getting another activation gem.
    if (damageFromEnergy && !hasActivationGem && recipient.getEnergy() + total == recipient.getEnergyMax() &&
        !canConvertCrystal) return -10;
    // Stealth remains active after its activation gem has been paid.
    const bool boostsDamage = damageFromEnergy && (hasActivationGem || (role == 5 && recipient.tapped()));
    const bool usesCrystal = costs == SkillCosts::anyEnergy || costs == SkillCosts::both || boostsDamage;
    const int held = usesCrystal ? recipient.getEnergy() : recipient.getGem();
    const int usable = usesCrystal ? total : gems;
    const bool gainsGemSkill = costs != SkillCosts::anyEnergy && recipient.getGem() == 0 && gems > 0;

    // Compare unlocking a skill with an ordinary attack. Further charges are reserves.
    int score = 0;
    if (usable > 0) {
        score = held == 1 ? 30 : 18;
        if (boostsDamage && held == 1) score = 46;
        if (held == 0 || gainsGemSkill) score = 48;
        if (usable > 1) score += 4;
        if (costs == SkillCosts::both && gainsGemSkill) score += 4;
    }
    score -= gems + (total - usable) * 2;
    if (!usesCrystal && crystals > 0) {
        // Keep space for the gem that will activate Stealth or Moonlight.
        if (damageFromEnergy && recipient.getEnergy() + total < recipient.getEnergyMax())
            score = 22 + 2 * crystals;
        // Blood Rose can turn one personal crystal on any ally into a gem.
        if (recipient.getCrystal() == 0 && canConvertCrystal)
            score = gems > 0 ? score + 4 : std::max(score,26 - crystals);
    }
    if (actor.getHandCardNum() <= 1) score -= actor.getHandCardNum() == 0 ? 18 : 7;
    if (canFinishWithCup(team,color) && team.getEnergy(color) >= 3 &&
        team.getEnergy(color) - total < 3 && teammateCanDrawForCup(game,actor)) score -= 30;
    return score;
}
