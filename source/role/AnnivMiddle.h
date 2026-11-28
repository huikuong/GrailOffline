#pragma once
class PlayerEntity;
class GameGrail;
PlayerEntity* createAnnivMiddle(GameGrail* game, int seat, int role, int color);
void annivBladeAttack(GameGrail* game,int seat,int target,int effectiveCard,int blade);
void annivBladeLeaves(GameGrail* game,int holder,int blade,int sideSeat);
