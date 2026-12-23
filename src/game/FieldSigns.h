#pragma once

#include "game/GameTypes.h"

// FieldSigns: the signs that tell the player what to do without a word. Every wave uses the same ones, so a sign is learned once.
namespace FieldSigns
{
// "take this colour": a ring in the colour closes in on the ship (near 0 far away .. 1 it touches the hull)
void Answer(Polarity colour, float near);
// what was absorbed runs into the ship as light, along a wall at x from both of its ends (t 0..1)
void Sweep(float x, float top, float bottom, Polarity colour, float t);
// "shoot this": four gold corners round a place (half width and half height; beat 0..1 is their pulse)
void Corners(float x, float y, float halfWidth, float halfHeight, float beat);
}
