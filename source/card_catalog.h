#pragma once

#include <string>

std::wstring executablePath();
std::string roleTitle(int engineId);
bool hasRoleCard(int engineId);
bool launchCardGallery();
int runCardGallery();
int verifyCardGallery();
