#pragma once

#include "game/GameTypes.h"

// TideGate: the scenery of wave 2. A gate of three frames, one behind the other, stands far away when the wave begins, comes closer while the first ships fly, and stops round the
// emitters of the tide (game/Tide.h). Its lamps carry the colour of the next wall and light up from the far frame to the near one while the wall charges. A half whose emitter is
// broken goes dark and drifts off. When the wave is over the camera flies through. Only a picture: it knows no rule and nothing collides with it.
namespace TideGate
{
void Reset();    // no gate
void Approach(); // the wave begins: far away
void Dock();     // it comes up to the emitters
void Pass();     // the ship flies through, then it is gone
void BreakHalf(bool top);
void SetNext(Polarity top, Polarity bottom, float charge); // the next wall: its colours, and how far it has charged (0..1)
void SetDark();                                            // no wall will come
bool Visible();
void Update(); // once per step of the world
void Draw();   // behind everything that fights
}
