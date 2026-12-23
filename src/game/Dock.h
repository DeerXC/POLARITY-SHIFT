#pragma once

#include "game/GameTypes.h"

// Dock: wave 1. The ship leaves its dock, and on the way it learns the one rule of the game without a word.
//   lesson   fields of light stand across the launch tunnel, hung with bullets of one colour. The first has the colour of the ship and runs into it as energy. The next one has the
//            other colour: it holds the ship, and everything waits. It never hurts. A switch, and it runs into the ship too
//   flight   the ships of the wave
//   door     the outer door has closed. It sends more fields, which fill the bar, and its lock can be shot (gold corners): plain shots wear it down, the beam breaks it at once
//   opening  the door opens and the ship flies out into space
// Nothing here can stop a run: a field that has held the ship for HOLD_MAX goes out, and the door opens by itself after DOOR_TIME. The picture is in DockDraw.cpp.
namespace Dock
{
constexpr int LESSON_FIELDS = 3;
constexpr int HOLD_MAX = 60 * 8;   // steps
constexpr int DOOR_TIME = 60 * 22; // steps

bool InWave(int wave);
void Reset(); // no dock
void Begin(); // the wave starts in the tunnel
void Door();  // the last ships are gone
void Update();

bool Active();   // the dock wants the whole field: no ship comes meanwhile
bool Standing(); // the ships may come, and the door has not come yet
float Wall();    // how far to the right the middle of the ship can go
int HeldSteps(); // for how long a field has held the ship (0: it does not)
bool AtDoor();   // the lock can be shot

bool HitByShot(const Bullet& bullet);
void HitByBeam(float left, float right, float top, float bottom); // one damage tick of the piercing beam

bool NextTarget(float& x, float& y); // for the simulated players: the lock ...
bool Answer(Polarity& colour);       // ... and the colour that the next field asks for

void DrawBack();  // the tunnel, behind the fight
void DrawFront(); // the door and the fields
}
