#include "game/TimeFlow.h"
#include "core/GameTimer.h"

#include <algorithm>

namespace
{
constexpr int SLOW_IN = 4;             // frames until a slow motion has reached its speed
constexpr float RECOVER_SPEED = 0.15f; // the speed right after a hit stop ...
constexpr int RECOVER = 6;             // ... and the frames until it is full again: the same for every blow
constexpr int BLOW_WAIT = 12;          // frames after a hit stop in which only a clearly heavier one stops the world again
constexpr int BLOW_HEAVIER = 3;        // ... by so many frames
constexpr float CATCH_UP = 0.05f;      // back at full speed the rest of a step is worked off this slowly: nobody sees it

int g_Freeze = 0;
int g_FreezeSize = 0;
int g_BlowWait = 0;
int g_RecoverLeft = 0;

int g_SlowTime = -1; // frames since the slow motion began, -1: none
int g_SlowHold = 0;
int g_SlowOut = 1;
float g_SlowSpeed = 1.0f;

float g_At = 1.0f;    // the time of the world, in steps after the position before the last step (1: at the last step)
float g_Speed = 0.0f; // what the current frame adds to it

float Smooth(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// 0 = no slow motion, 1 = its full depth
float SlowDepth()
{
    if (g_SlowTime < 0) return 0.0f;
    if (g_SlowTime < SLOW_IN) return Smooth(static_cast<float>(g_SlowTime + 1) / static_cast<float>(SLOW_IN));
    const int out = g_SlowTime - SLOW_IN - g_SlowHold;
    return out <= 0 ? 1.0f : 1.0f - Smooth(static_cast<float>(out) / static_cast<float>(g_SlowOut));
}

float BlowSpeed()
{
    if (g_Freeze > 0) return 0.0f;
    if (g_RecoverLeft <= 0) return 1.0f;
    return RECOVER_SPEED + (1.0f - RECOVER_SPEED) * Smooth(1.0f - static_cast<float>(g_RecoverLeft) / static_cast<float>(RECOVER));
}

void Count()
{
    if (g_Freeze > 0)
    {
        --g_Freeze; // (a slow motion waits for the end of the hit stop)
        return;
    }
    if (g_RecoverLeft > 0) --g_RecoverLeft;
    if (g_BlowWait > 0) --g_BlowWait;
    if (g_SlowTime >= 0 && ++g_SlowTime >= SLOW_IN + g_SlowHold + g_SlowOut) g_SlowTime = -1;
}
}

void TimeFlow::Reset()
{
    g_Freeze = g_FreezeSize = g_BlowWait = g_RecoverLeft = 0;
    g_SlowTime = -1;
    g_At = 1.0f;
    g_Speed = 0.0f;
}

void TimeFlow::Blow(int freezeFrames)
{
    if (freezeFrames <= 0) return;
    if (g_BlowWait > 0 && freezeFrames < g_FreezeSize + BLOW_HEAVIER) return;
    g_Freeze = (std::max)(g_Freeze, freezeFrames);
    g_FreezeSize = freezeFrames;
    g_BlowWait = BLOW_WAIT;
    g_RecoverLeft = RECOVER;
}

void TimeFlow::Slow(float speed, int holdFrames, int recoverFrames)
{
    g_SlowTime = 0;
    g_SlowSpeed = speed;
    g_SlowHold = holdFrames;
    g_SlowOut = (std::max)(1, recoverFrames);
}

bool TimeFlow::Step(float menuSpeed)
{
    const float slow = 1.0f - (1.0f - g_SlowSpeed) * SlowDepth();
    const float speed = (std::min)({slow, BlowSpeed(), menuSpeed});
    Count();

    g_At += g_Speed;
    bool step = false;
    if (speed > 0.0f && g_At >= 0.999f)
    {
        g_At = (std::max)(0.0f, g_At - 1.0f);
        step = true;
    }
    // At full speed the world steps in every frame. What is left of the slow motion (g_At) is worked off, or the drawing would run ahead of the last step for ever.
    g_Speed = speed >= 0.999f && g_At > 0.0f ? 1.0f - (std::min)(g_At, CATCH_UP) : speed;
    GameTimer::SetWorldTime(g_At, g_Speed, step);
    return step;
}

float TimeFlow::Slowness()
{
    return SlowDepth();
}
