#pragma once

#include "game/GameTypes.h"

// Impact: how a blow FEELS. A hit stop, a shake, a cut of light, a sound and (for the last ship of a wave) a moment of slow motion belong together, so they are decided in one
// place, by the weight of what happened. Every way to kill an enemy (a shot, the piercing beam, a module) comes through Kill().
// Nothing here changes a rule of the game: the world only stands still or runs slower for a moment.
namespace Impact
{
void Reset();
void Update(); // once per step of the world

// the enemy is destroyed: explosion, debris, sound, shake and hit stop (the caller takes it off the field and pays the score)
void Kill(const Enemy& enemy);
// the piercing beam leaves the ship
void BeamFired();
// the last enemy of a wave is gone: slow motion, when the ship has just shot it down (an enemy that flew away is not a triumph)
void WaveWon();

int KillChain(); // kills in quick succession, 0 when the last one is long ago
}
