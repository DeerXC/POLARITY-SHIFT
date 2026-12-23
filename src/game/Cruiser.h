#pragma once

#include "game/GameTypes.h"

// Cruiser: the enemy ship that wave 4 is fought over. Its deck lies along the lower edge of the screen; the ship of the player cannot go through it (that does not hurt), bullets end on
// it. Turrets stand on it, each red or blue: they fire bullets of their colour, and a shot of the other colour hurts them more, like every big ship.
//   rise     the hull comes up while the first ships fly
//   lesson   no ships: a red turret, a blue one, then both
//   deck     ships, and a turret now and then
//   bridge   the ships are gone: the bridge stops ahead with four turrets that fire in turn, red and blue. Their shield covers the reactor. All four down: the shield breaks and the
//            reactor can be shot (gold corners); it goes up, and the hull with it. A crew that is left alone for BRIDGE_TIME dives away
// The picture is in CruiserDraw.cpp.
namespace Cruiser
{
constexpr int BRIDGE_TURRETS = 4;
constexpr int BRIDGE_TIME = 60 * 24; // steps

bool InWave(int wave);
void Reset();  // no cruiser
void Begin();  // the wave starts: the hull rises
void Lesson(); // the first ships are gone
void Bridge(); // the last ships are gone
void Pass();   // the wave is over
void Update(); // once per step of the world

bool Active();   // the cruiser wants the whole field: no ship comes meanwhile
bool Standing(); // the ships may come, and the bridge has not come yet
float Floor();   // the lowest place of the middle of the ship

bool HitByShot(const Bullet& bullet);                             // the shot has hit a turret, the bridge or the deck
void HitByBeam(float left, float right, float top, float bottom); // one damage tick of the piercing beam
void StopBullets();                                               // bullets of the enemies end on the deck

bool NextTarget(float& x, float& y); // for the simulated players
int Turrets();                       // that stand

void DrawHull(); // behind the fight
void DrawGuns(); // the turrets and the reactor
}
