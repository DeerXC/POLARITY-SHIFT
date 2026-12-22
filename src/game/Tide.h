#pragma once

// Tide: the event between the first and the second segment of waves 2, 3 and 4. Two emitters fly in at the right, one above and one below. A thread of light between them takes
// the colour of the next wall, charges, and is pushed to the left as a wall of bullets across the whole screen. A wall has no gap: the ship takes its colour and absorbs its way
// through. The walls of wave 2 have one colour (when to switch), those of wave 3 another colour above than below the middle (switch or move), wave 4 mixes both.
// If no wall hurts the ship, the emitters overload and burst (score and energy); otherwise they fly off.
namespace Tide
{
constexpr int WALLS_MAX = 5;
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

bool InWave(int wave); // does this wave have a tide?
int WallCount(int wave);
void Reset();
void Begin(int wave);
void Update();     // once per step of the world
bool Active();     // from the first emitter on the screen until they are gone
void OnHurt();     // a bullet of a wall has hurt the ship
int NoticeTimer(); // steps left of the line of text that says what to do (0: none), out of NOTICE
constexpr int NOTICE = 150;
void Draw(); // the emitters and the thread between them
}
