#pragma once

// Tide: the event between the first and the second segment of waves 2, 3 and 4. A few walls of bullets cross the whole screen from the right. A wall cannot be dodged: the ship takes
// its colour and absorbs its way through. The walls of wave 2 have one colour each (when to switch), those of wave 3 have a colour above and another below the middle (switch or
// move), wave 4 mixes both. A ship that reads it leaves with a nearly full energy bar, right before the big ships come.
namespace Tide
{
constexpr int WALLS = 5;
constexpr float SPEED = 0.0125f;   // of a wall, x units a step
constexpr float WALL_X = 1.14f;    // a wall appears here, outside the screen
constexpr float ROW_STEP = 0.085f; // between two bullets of a wall: the ship does not fit through
constexpr float ROW_TOP = 0.98f;   // the first and the last bullet
constexpr int FIRST_WALL = 60;     // steps from the cue to the first wall
constexpr int GAP_LONG = 62;       // steps between the first two walls ...
constexpr int GAP_SHORT = 47;      // ... and between the last two: longer than Balance::PERFECT_HOLD, so every switch can be a perfect one
constexpr int CUE = 40;            // the edge of the screen shows the colours of a wall for this long before it appears

bool InWave(int wave); // does this wave have a tide?
void Reset();
void Begin(int wave);
void Update(); // once per step of the world
bool Active(); // from the cue until the last wall has passed the ship's side of the screen
void Draw();   // the light at the right edge
}
