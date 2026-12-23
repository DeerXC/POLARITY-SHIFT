#pragma once

// What Rift.cpp (the behaviour) and RiftDraw.cpp (the picture) share.
#include "game/GameTypes.h"

namespace RiftInternal
{
inline constexpr float PIVOT_X = -0.080f; // the middle of the dial (y is 0)
inline constexpr int OPENING = 60;        // steps
inline constexpr int CLOSING = 70;
inline constexpr int OMEN = 90; // the dial lights up for so long before the crack turns
inline constexpr int SEEN = 42; // the ring round the ship shows so long before the crack passes over it
inline constexpr int TOUCH_LIFE = 16;

enum class Stage
{
    None,
    Waiting,
    Opening,
    Duel,
    Closing
};

struct Touch // a bullet has just gone through the crack
{
    int left = 0;
    float along = 0.0f; // where, from the pivot
};
inline constexpr int TOUCH_MAX = 24;

extern Stage g_Stage;
extern int g_Time; // steps of the stage
extern float g_Angle, g_PrevAngle;
extern int g_Rest;    // steps until it turns (0 while it does)
extern float g_Speed; // how it turns on its own, when one rival is left
extern Touch g_Touches[TOUCH_MAX];
extern int g_Flash; // a rival has fallen

// (x, y) in the frame of the crack: along it, and away from it (above 0: the red half)
void ToCrack(float angle, float x, float y, float& along, float& away);
}
