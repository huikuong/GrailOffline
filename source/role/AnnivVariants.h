#pragma once
#include "AnniversaryHero.h"

PlayerEntity* createAnnivVariants(GameGrail*, int seat, int role, int color);
std::vector<std::vector<int>> slothMissilePairs(PlayerEntity&);
bool playSlothMissilePair(GameGrail&, PlayerEntity&, const network::Respond&, int target);
void anniversaryPublicDiscard(GameGrail&, int source, const std::vector<int>& cards, int cause);
int anniversaryNextSeat(GameGrail&, int normal);
bool variantExtraPriority(PlayerEntity&,int cause,int& priority);
