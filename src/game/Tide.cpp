#include "game/Tide.h"

#include "core/GameAudio.h"
#include "core/Rng.h"
#include "game/GameEnemy.h"
#include "game/GameState.h"
#include "game/GameVfx.h"
#include "rogue/Balance.h"

namespace
{
constexpr int LEAVE = 170; // steps that a wall needs to cross the screen

struct Wall
{
    int at = 0; // the step at which it appears
    Polarity top = Polarity::Red;
    Polarity bottom = Polarity::Red;
};

Wall g_Walls[Tide::WALLS];
int g_Timer = -1; // -1: no tide
int g_Next = 0;   // the next wall

static_assert(Tide::GAP_SHORT > Balance::PERFECT_HOLD, "a switch at every wall must be able to be perfect");

Polarity Other(Polarity p)
{
    return p == Polarity::Red ? Polarity::Blue : Polarity::Red;
}

void SpawnWall(const Wall& wall)
{
    for (float y = Tide::ROW_TOP; y >= -Tide::ROW_TOP - 0.001f; y -= Tide::ROW_STEP)
        GameEnemy::SpawnTideBullet(GameState::enemyBullets, GameState::ENEMY_BULLET_MAX, Tide::WALL_X, y, Tide::SPEED, y > 0.0f ? wall.top : wall.bottom);
}
}

bool Tide::InWave(int wave)
{
    return wave >= 2 && wave <= 4;
}

void Tide::Reset()
{
    g_Timer = -1;
    g_Next = 0;
}

void Tide::Begin(int wave)
{
    g_Timer = 0;
    g_Next = 0;
    Polarity colour = Rng::Next() % 2 == 0 ? Polarity::Red : Polarity::Blue;
    int at = FIRST_WALL;
    for (int i = 0; i < WALLS; ++i)
    {
        const bool split = wave == 3 || (wave >= 4 && i % 2 != 0);
        g_Walls[i] = {at, colour, split ? Other(colour) : colour};
        colour = Other(colour);
        at += GAP_LONG + (GAP_SHORT - GAP_LONG) * i / (WALLS - 2);
    }
    GameAudio::Play(GameSound::ChargerWarning);
}

void Tide::Update()
{
    if (g_Timer < 0) return;
    ++g_Timer;
    if (g_Next < WALLS && g_Timer >= g_Walls[g_Next].at) SpawnWall(g_Walls[g_Next++]);
    if (g_Timer >= g_Walls[WALLS - 1].at + LEAVE) g_Timer = -1;
}

bool Tide::Active()
{
    return g_Timer >= 0;
}

void Tide::Draw()
{
    if (g_Timer < 0 || g_Next >= WALLS) return;
    const Wall& wall = g_Walls[g_Next];
    const int left = wall.at - g_Timer;
    if (left > CUE) return;
    const float rise = 1.0f - static_cast<float>(left) / static_cast<float>(CUE);
    for (int half = 0; half < 2; ++half)
    {
        const bool red = (half == 0 ? wall.top : wall.bottom) == Polarity::Red;
        const float r = red ? 1.0f : 0.20f, g = red ? 0.22f : 0.75f, b = red ? 0.24f : 1.0f;
        const float y0 = half == 0 ? 0.0f : -1.0f, y1 = half == 0 ? 1.0f : 0.0f;
        GameVfx::DrawBar(0.990f, y0, 0.990f, y1, 0.012f, r, g, b, 0.85f * rise);        // the hard edge
        GameVfx::DrawBar(0.965f, y0, 0.965f, y1, 0.050f * rise, r, g, b, 0.14f * rise); // its light, growing inwards
    }
}
