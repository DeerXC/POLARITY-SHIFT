#pragma once

// What Dock.cpp (the behaviour) and DockDraw.cpp (the picture) share.
#include "game/GameTypes.h"

namespace DockInternal
{
inline constexpr float DOOR_X = 0.740f; // the front of the door, when it has stopped
inline constexpr float LOCK_W = 0.050f, LOCK_H = 0.090f;
inline constexpr float ROW_STEP = 0.110f, ROW_TOP = 0.825f; // the bullets of a field
inline constexpr int CHARGE = 36;                           // steps in which the door glows before a field leaves it
inline constexpr int SWEEP = 14;

enum class Stage
{
    None,
    Lesson,
    Flight,
    Door,
    Opening,
    Leaving // the ship is out
};

struct Field
{
    bool active = false;
    float x = 0.0f, prevX = 0.0f;
    Polarity colour = Polarity::Red;
};
inline constexpr int FIELD_MAX = 3;

struct Taken // a field that runs into the ship
{
    int left = 0;
    float x = 0.0f;
    Polarity colour = Polarity::Red;
};

extern Stage g_Stage;
extern Field g_Fields[FIELD_MAX];
extern Taken g_Taken;
extern int g_Time;                   // steps of the stage
extern float g_In;                   // the dock appears, 0..1
extern float g_Scroll, g_PrevScroll; // how far the tunnel has moved to the left
extern float g_DoorX, g_PrevDoorX;
extern float g_Gap;     // how far the door is open, 0..1
extern int g_ToField;   // steps until the door sends a field
extern Polarity g_Next; // ... of this colour
extern int g_LockHp, g_LockFlash;
extern int g_Held; // steps for which a field has held the ship

const Field* NextField(); // the nearest one in front of the ship
}
