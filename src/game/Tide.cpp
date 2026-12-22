#include "game/Tide.h"

#include "core/GameAudio.h"
#include "core/GameTimer.h"
#include "core/Rng.h"
#include "game/GameEffect.h"
#include "game/GameEnemy.h"
#include "game/GameState.h"
#include "game/GameVfx.h"
#include "game/ScreenShake.h"
#include "game/TimeFlow.h"
#include "rogue/Balance.h"
#include "rogue/Modules.h"

#include <algorithm>
#include <cmath>

namespace
{
using GameVfx::ASPECT;
constexpr float PASSED = 0.14f;  // a wall is over when it is this far behind the ship
constexpr int KICK = 10;         // steps of the recoil of an emitter
constexpr float OUTSIDE = 0.34f; // how far to the right the emitters start

struct Wall
{
    int at = 0; // the step at which it leaves the emitters
    Polarity top = Polarity::Red;
    Polarity bottom = Polarity::Red;
};

Wall g_Walls[Tide::WALLS_MAX];
int g_Count = 0;
int g_Timer = -1; // -1: no tide
int g_Next = 0;   // the next wall
int g_Kick = 0;
int g_Leaving = -1; // steps since the emitters began to fly off, -1: they stand
bool g_Hurt = false;
bool g_Burst = false;

static_assert(Tide::GAP_SHORT > Balance::PERFECT_HOLD, "a switch at every wall must be able to be perfect");
static_assert(Tide::GAP_SHORT > Tide::CHARGE, "the thread charges for one wall at a time");

Polarity Other(Polarity p)
{
    return p == Polarity::Red ? Polarity::Blue : Polarity::Red;
}

float Smooth(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

void FireWall(const Wall& wall)
{
    for (float y = Tide::ROW_TOP; y >= -Tide::ROW_TOP - 0.001f; y -= Tide::ROW_STEP)
        GameEnemy::SpawnTideBullet(GameState::enemyBullets, GameState::ENEMY_BULLET_MAX, Tide::WALL_X, y, Tide::SPEED, y > 0.0f ? wall.top : wall.bottom);
    g_Kick = KICK;
    GameAudio::PlayAt(GameSound::ChargerDash, Tide::WALL_X);
    ScreenShake::Start(6, 0.0045f);
}

// every wall was absorbed: the emitters burst
void Burst()
{
    g_Burst = true;
    for (int side = -1; side <= 1; side += 2)
    {
        const float y = Tide::EMITTER_Y * static_cast<float>(side);
        const Polarity colour = side > 0 ? Polarity::Red : Polarity::Blue;
        GameEffect::SpawnExplosion(Tide::WALL_X, y, 0.17f);
        GameEffect::SpawnCut(Tide::WALL_X, y, 0.60f, side > 0 ? 0.62f : -0.62f, colour);
        GameEffect::SpawnCrystals(Tide::WALL_X, y, 8, 0.022f, GameEffect::TintOf(colour), 0.0f, 3.1416f, 0.008f, 0.022f);
    }
    GameAudio::PlayAt(GameSound::EliteExplosion, Tide::WALL_X);
    ScreenShake::Start(14, 0.0110f);
    TimeFlow::Blow(5, 14);
    GameState::score += Balance::TIDE_SCORE * GameState::GetScoreMultiplier();
    Mod::OnAbsorbBonus(Balance::TIDE_ENERGY);
}
}

bool Tide::InWave(int wave)
{
    return wave >= 2 && wave <= 4;
}

int Tide::WallCount(int wave)
{
    return InWave(wave) ? wave + 1 : 0;
}

void Tide::Reset()
{
    g_Timer = -1;
    g_Next = 0;
    g_Count = 0;
    g_Kick = 0;
    g_Leaving = -1;
    g_Hurt = g_Burst = false;
}

void Tide::Begin(int wave)
{
    Reset();
    g_Timer = 0;
    g_Count = WallCount(wave);
    Polarity colour = Rng::Next() % 2 == 0 ? Polarity::Red : Polarity::Blue;
    int at = ARRIVE + CHARGE;
    for (int i = 0; i < g_Count; ++i)
    {
        const bool split = wave == 3 || (wave >= 4 && i % 2 != 0);
        g_Walls[i] = {at, colour, split ? Other(colour) : colour};
        colour = Other(colour);
        at += GAP_LONG + (GAP_SHORT - GAP_LONG) * i / (std::max)(1, g_Count - 2);
    }
    GameAudio::Play(GameSound::ChargerWarning);
}

void Tide::Update()
{
    if (g_Timer < 0) return;
    ++g_Timer;
    if (g_Kick > 0) --g_Kick;
    if (g_Next < g_Count)
    {
        if (g_Timer == g_Walls[g_Next].at - CHARGE) GameAudio::PlayAt(GameSound::SniperLock, WALL_X);
        if (g_Timer >= g_Walls[g_Next].at) FireWall(g_Walls[g_Next++]);
        return;
    }
    if (g_Leaving >= 0)
    {
        if (g_Burst || ++g_Leaving >= LEAVE) Reset();
        return;
    }
    // the answer comes at once: the last wall has passed the ship
    if (WALL_X - SPEED * static_cast<float>(g_Timer - g_Walls[g_Count - 1].at) > GameState::player.x - PASSED) return;
    g_Leaving = 0;
    if (!g_Hurt && GameState::playerHp > 0) Burst();
}

bool Tide::Active()
{
    return g_Timer >= 0;
}

void Tide::OnHurt()
{
    g_Hurt = true;
}

namespace
{
// one emitter: a dark wedge that points to the middle of the screen, a hard edge and a core in the colour of the coming wall
void DrawEmitter(float x, float y, float side, float r, float g, float b, float charge)
{
    const float w = 0.052f, h = 0.060f / ASPECT; // half width, height
    const float tipY = y - side * h * 0.55f, backY = y + side * h * 0.65f, midY = y + side * h * 0.10f;
    constexpr float DARK = 0.075f;
    // hull
    GameVfx::DrawTri(x - w, midY, x + w, midY, x, tipY, DARK, DARK, DARK * 1.4f, 1.0f, false);
    GameVfx::DrawTri(x - w, midY, x + w, midY, x + w * 0.6f, backY, DARK * 1.7f, DARK * 1.7f, DARK * 2.2f, 1.0f, false);
    GameVfx::DrawTri(x - w, midY, x + w * 0.6f, backY, x - w * 0.6f, backY, DARK * 1.7f, DARK * 1.7f, DARK * 2.2f, 1.0f, false);
    // edges
    const float edge = 0.55f + 0.45f * charge;
    GameVfx::DrawBar(x - w, midY, x, tipY, 0.005f, r, g, b, edge);
    GameVfx::DrawBar(x + w, midY, x, tipY, 0.005f, r, g, b, edge);
    GameVfx::DrawBar(x - w, midY, x - w * 0.6f, backY, 0.003f, 0.75f, 0.80f, 0.90f, 0.55f);
    GameVfx::DrawBar(x + w, midY, x + w * 0.6f, backY, 0.003f, 0.75f, 0.80f, 0.90f, 0.55f);
    // core
    GameVfx::DrawDiamond(x, midY, 0.014f + 0.010f * charge, 0.0f, r, g, b, 1.0f);
    GameVfx::DrawDiamond(x, midY, 0.008f + 0.006f * charge, 0.0f, 1.0f, 1.0f, 1.0f, 0.4f + 0.6f * charge);
    GameVfx::DrawRound(GameVfx::Sprite::Glow, x, tipY, 0.10f + 0.10f * charge, r, g, b, 0.20f + 0.45f * charge);
}

// What to do, without words: while the next wall has another colour than the ship at its height, a ring in the colour of the wall closes in on the ship. It is gone as soon as
// the colour is right, and it touches the hull when the wall does.
void DrawAnswer()
{
    constexpr float SEEN = 0.80f; // the distance from which the ring shows
    const Player& ship = GameState::player;
    if (GameState::playerHp <= 0) return;
    for (int i = 0; i < g_Next; ++i)
    {
        const float x = Tide::WALL_X - Tide::SPEED * static_cast<float>(g_Timer - g_Walls[i].at);
        const float away = GameTimer::Blend(x + Tide::SPEED, x) - ship.x;
        if (away < 0.0f) continue; // it has passed
        const Polarity colour = ship.y > 0.0f ? g_Walls[i].top : g_Walls[i].bottom;
        if (away > SEEN || colour == ship.polarity) return;
        const float near = 1.0f - away / SEEN;
        const float radius = 0.085f + 0.20f * (1.0f - near);
        float r, g, b;
        GameVfx::GetPolarityColor(colour == Polarity::Red, r, g, b);
        constexpr int PARTS = 4, STEPS = 9; // four arcs with a gap between them
        for (int k = 0; k < PARTS * STEPS; ++k)
        {
            const float a0 = 6.2831853f * (static_cast<float>(k / STEPS) + 0.10f + 0.80f * static_cast<float>(k % STEPS) / STEPS) / PARTS;
            const float a1 = a0 + 6.2831853f * 0.80f / (PARTS * STEPS);
            GameVfx::DrawBar(ship.x + std::cos(a0) * radius, ship.y + std::sin(a0) * radius / ASPECT, ship.x + std::cos(a1) * radius, ship.y + std::sin(a1) * radius / ASPECT,
                             0.0035f + 0.0045f * near, r, g, b, 0.25f + 0.70f * near);
        }
        return;
    }
}
}

void Tide::Draw()
{
    if (g_Timer < 0 || g_Burst) return;
    DrawAnswer();
    const float in = Smooth(static_cast<float>(g_Timer) / static_cast<float>(ARRIVE));
    const float out = g_Leaving < 0 ? 0.0f : Smooth(static_cast<float>(g_Leaving) / static_cast<float>(LEAVE));
    const float kick = static_cast<float>(g_Kick) / static_cast<float>(KICK);
    const float x = WALL_X + OUTSIDE * (1.0f - in + out) + 0.030f * kick * kick;
    const Wall& wall = g_Walls[(std::min)(g_Next, g_Count - 1)];
    const float charge = g_Next >= g_Count ? 0.0f : std::clamp(1.0f - static_cast<float>(wall.at - g_Timer) / static_cast<float>(CHARGE), 0.0f, 1.0f);

    for (int half = 0; half < 2; ++half)
    {
        const float side = half == 0 ? 1.0f : -1.0f;
        float r, g, b;
        GameVfx::GetPolarityColor((half == 0 ? wall.top : wall.bottom) == Polarity::Red, r, g, b);
        if (charge > 0.0f)
        {
            // the thread grows from the emitters to the middle, then thickens until it leaves as the wall
            const float reach = Smooth(charge * 2.2f);
            const float thick = 0.003f + 0.010f * charge * charge;
            const float y0 = 0.98f * side, y1 = EMITTER_Y * side * (1.0f - reach);
            GameVfx::DrawBar(x, y0, x, y1, thick * 3.2f, r, g, b, 0.22f * charge);
            GameVfx::DrawBar(x, y0, x, y1, thick, r, g, b, 0.45f + 0.55f * charge);
            if (charge > 0.6f) GameVfx::DrawBar(x, y0, x, y1, thick * 0.35f, 1.0f, 1.0f, 1.0f, (charge - 0.6f) * 2.2f);
        }
        DrawEmitter(x, EMITTER_Y * side, side, r, g, b, charge);
    }
}
