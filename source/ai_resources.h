#pragma once

class GameGrail;
class PlayerEntity;
class TeamArea;

int synthesisPriority(TeamArea& team, PlayerEntity& actor, int gemsSpent);
int refinementPriority(GameGrail& game, PlayerEntity& actor, PlayerEntity& recipient, int gems, int crystals);
