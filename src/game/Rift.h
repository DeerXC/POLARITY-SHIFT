#pragma once

#include "game/GameTypes.h"

// Rift: wave 5, the duel. A crack divides the whole space into a red half and a blue half, and it turns like the hand of a dial.
//   place    a bullet has the colour of the half it is in, and so have the two rivals. Whoever stands in the half of the own colour absorbs what comes, and a shot that is fired
//            across the crack meets a rival of the other colour, which hurts it more. Both are rules that the ship knows since wave 1; only the place is new
//   turns    while both rivals live the crack rests and turns over from time to time; when one of them is hurt it rests less; when one is alone it never rests
//   end      with the last rival the crack closes, and the bullets that are left break
// White bullets have no colour and keep none. The crack itself never hurts. The picture is in RiftDraw.cpp.
namespace Rift
{
bool InWave(int wave);
void Reset(); // no crack
void Begin(); // the wave starts: the sky cracks before the rivals come
void Update();
void Paint(); // after everything has moved: bullets and rivals take the colour of their half

bool Active(); // the halves have their colours

// the colour of the half at a place, `ahead` steps from now (only while it is Active)
Polarity ColourAt(float x, float y, int ahead = 0);
// steps until the crack passes over the ship, and the colour that comes with it; false when that is not soon
bool Crossing(int& steps, Polarity& colour);

float Look();     // 0..1: how much of the sky it has taken
void DrawBack();  // the halves, the dial and the crack, behind the fight
void DrawFront(); // the ring round the ship
}
