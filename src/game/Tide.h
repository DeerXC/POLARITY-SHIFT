#pragma once

#include "game/GameTypes.h"

// Tide: two emitters at the right, one above and one below, push walls of bullets across the whole screen. A thread of light between them takes the colour of the next wall, charges, and
// leaves as the wall. A wall has no gap: the ship takes its colour and absorbs its way through, and a wall that did not hurt it is drawn into the ship whole (Take).
//   waves 3, 4   an event between the first and the second segment: a few walls, then the emitters fly off. If no wall hurts the ship they overload and burst (score and energy).
//                The walls of wave 3 have another colour above than below the middle (switch or move), wave 4 mixes both kinds
//   wave 2       the TIDE GATE (its picture: game/TideGate.h). The emitters stay for the whole wave and every wall has one colour:
//                  learn    two walls and nothing else
//                  between  ships and walls together; the emitters are open now (gold corners): shots wear them down, the beam breaks one at once. An emitter makes its half of
//                           the wall, so a broken one leaves that half of the screen free
//                  surge    the ships are gone and an emitter still stands: four fast walls, with the same end as in the other waves
// A wall leaves on a beat of the music when there is music.
namespace Tide
{
constexpr float SPEED = 0.0125f;   // of a wall, x units a step
constexpr float WALL_X = 0.81f;    // the emitters stand here, a wall starts here
constexpr float EMITTER_Y = 0.72f; // the upper one; the lower one is mirrored
constexpr float ROW_STEP = 0.085f; // between two bullets of a wall: the ship does not fit through
constexpr float ROW_TOP = 0.98f;   // the first and the last bullet
constexpr int ARRIVE = 50;         // steps in which the emitters fly in
constexpr int CHARGE = 40;         // the thread shows the colours of a wall for this long before the wall leaves
constexpr int GAP_LONG = 64;       // steps between the first two walls ...
constexpr int GAP_SHORT = 48;      // ... and between the last two: longer than Balance::PERFECT_HOLD, so every switch can be a perfect one
constexpr int LEAVE = 60;          // steps in which the emitters fly off after the last wall has passed the ship

constexpr int LEARN_WALLS = 2;     // wave 2: the walls before the ships ...
constexpr int SURGE_WALLS = 4;     // ... and after them
constexpr int BETWEEN_FIRST = 170; // steps until the first wall between the ships ...
constexpr int BETWEEN_GAP = 230;   // ... and from there to the next
constexpr int PAIR_GAP = 60;       // while the elite is there the walls come in pairs, this far apart

bool InWave(int wave);                                            // does this wave have a tide?
bool HasGate(int wave);                                           // ... and is it the gate, that stays for the whole wave?
int WallCount(int wave);                                          // of the event
void Reset();                                                     // no tide
void Begin(int wave);                                             // the emitters fly in
void Update(bool pairs);                                          // once per step of the world, as long as Present(). pairs: the walls between the ships come in twos
bool Present();                                                   // from the first emitter on the screen until they are gone
bool Active();                                                    // ... and the walls want the whole field: no ship comes meanwhile
bool Standing();                                                  // the gate: the ships may come, and an emitter is not broken yet
void Surge();                                                     // the gate: the last walls
void OnHurt(float x);                                             // a bullet of a wall, at x, has hurt the ship ...
void OnAbsorb(float x);                                           // ... or was absorbed
bool HitByShot(const Bullet& bullet);                             // the shot has hit an open emitter
void HitByBeam(float left, float right, float top, float bottom); // one damage tick of the piercing beam
bool NextEmitter(float& x, float& y);                             // an open emitter that stands, for the simulated players
void Draw();                                                      // the emitters, the thread between them, the light of a taken wall and the ring round a ship of the wrong colour
}
