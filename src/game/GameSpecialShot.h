#pragma once

#include "game/GameTypes.h"

namespace GameSpecialShot
{
void Initialize();

bool TryActivate(const Player& player, int& energy, int maxEnergy);

bool Update(const Player& player);

void Draw(const Player& player);

void End(); // the beam goes out (there is nothing left to hit)

bool IsActive();
float Punch(); // 1 when the beam is fired, 0.35 while it burns, 0 at rest: the recoil of the ship, the dark of the background

float GetStartX();
float GetEndX();
float GetCenterY();
float GetHalfHeight();
}
