#include "game/Tide.h"

#include "core/Collision.h"
#include "core/GameAudio.h"
#include "core/GameTimer.h"
#include "core/Rng.h"
#include "core/GameColor.h"
#include "game/GameEffect.h"
#include "game/GameEnemy.h"
#include "game/GamePlayer.h"
#include "game/GameState.h"
#include "game/GameVfx.h"
#include "game/ScreenShake.h"
#include "game/TideGate.h"
#include "game/TimeFlow.h"
#include "rogue/Balance.h"
#include "rogue/Modules.h"

#include <algorithm>
#include <cmath>

namespace
{
using GameVfx::ASPECT;
constexpr float PASSED = 0.14f;                   // a wall is over when it is this far behind the ship
constexpr float TAKEN = 0.06f;                    // ... and it is drawn into the ship here: every bullet that touches the ship has been absorbed by then
constexpr int KICK = 10;                          // steps of the recoil of an emitter
constexpr float OUTSIDE = 0.34f;                  // how far to the right the emitters start
constexpr int SWEEP = 14;                         // steps of the light that runs along a taken wall into the ship
constexpr float HALF_W = 0.056f, HALF_H = 0.046f; // of an emitter, for the shots
constexpr int LIFE = Balance::TIDE_EMITTER_HP * Balance::HP_UNIT;
constexpr int BEAM_TICKS = 3; // of the beam that break an emitter
constexpr int TOP = 0, BOTTOM = 1;

enum class Stage
{
    None,
    Series,  // walls and nothing else
    Between, // the gate: walls between the ships
    Leaving  // the emitters fly off
};

struct Wall
{
    int age = -1; // steps since it left the emitters, -1: free
    Polarity colour[2] = {Polarity::Red, Polarity::Red};
    bool half[2] = {}; // was there an emitter for it?
    bool absorbed = false;
    bool hurt = false;
    Polarity taken = Polarity::Red; // the colour in which the ship absorbed it
};
constexpr int FLYING_MAX = 6;

struct Emitter
{
    int hp = 0; // 0: broken
    int flash = 0;
};

struct Sweep
{
    int left = 0; // steps
    float x = 0.0f, top = 0.0f, bottom = 0.0f;
    Polarity colour = Polarity::Red;
};

Stage g_Stage = Stage::None;
int g_Wave = 0;
bool g_Open = false; // the emitters can be hit
Wall g_Flying[FLYING_MAX];
Emitter g_Emitters[2];
Sweep g_Sweep;
Polarity g_Next[2] = {Polarity::Red, Polarity::Red}; // the colours of the next wall
int g_ToWall = 0;                                    // steps until it leaves
bool g_OnBeat = false;                               // ... and that step has been put on a beat
int g_Series = 0, g_Fired = 0;                       // the walls of the series, and how many have left
int g_Age = 0;                                       // steps since the emitters came
int g_Kick = 0;
int g_Leaving = 0;
bool g_Hurt = false;

static_assert(Tide::GAP_SHORT > Balance::PERFECT_HOLD, "a switch at every wall must be able to be perfect");
static_assert(Tide::GAP_SHORT > Tide::CHARGE && Tide::PAIR_GAP > Tide::CHARGE, "the thread charges for one wall at a time");

Polarity Other(Polarity p)
{
    return p == Polarity::Red ? Polarity::Blue : Polarity::Red;
}

float Smooth(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

bool Alive(int half)
{
    return g_Emitters[half].hp > 0;
}

float EmitterY(int half)
{
    return half == TOP ? Tide::EMITTER_Y : -Tide::EMITTER_Y;
}

float WallX(const Wall& wall)
{
    return Tide::WALL_X - Tide::SPEED * static_cast<float>(wall.age);
}

// the wall that a bullet at x belongs to
Wall* WallAt(float x)
{
    Wall* best = nullptr;
    for (Wall& wall : g_Flying)
        if (wall.age >= 0 && (best == nullptr || std::fabs(WallX(wall) - x) < std::fabs(WallX(*best) - x))) best = &wall;
    return best;
}

// the colours of the next wall and the steps until it leaves
void Plan(int steps)
{
    const Polarity colour = Other(g_Next[TOP]);
    const bool split = g_Wave == 3 || (g_Wave >= 4 && g_Fired % 2 != 0);
    g_Next[TOP] = colour;
    g_Next[BOTTOM] = split ? Other(colour) : colour;
    g_ToWall = steps;
    g_OnBeat = false;
}

void FireWall()
{
    for (float y = Tide::ROW_TOP; y >= -Tide::ROW_TOP - 0.001f; y -= Tide::ROW_STEP)
    {
        const int half = y > 0.0f ? TOP : BOTTOM;
        if (Alive(half)) GameEnemy::SpawnTideBullet(GameState::enemyBullets, GameState::ENEMY_BULLET_MAX, Tide::WALL_X, y, Tide::SPEED, g_Next[half]);
    }
    for (Wall& wall : g_Flying)
    {
        if (wall.age >= 0) continue;
        wall = {};
        wall.age = 0;
        for (int half = 0; half < 2; ++half)
            wall.colour[half] = g_Next[half], wall.half[half] = Alive(half);
        break;
    }
    ++g_Fired;
    g_Kick = KICK;
    GameAudio::PlayAt(GameSound::TideWall, Tide::WALL_X);
    ScreenShake::Start(Shake::Tick);
}

// the wall counts down and leaves: true in the step in which it does
bool StepWall()
{
    --g_ToWall;
    if (g_ToWall == Tide::CHARGE && !g_OnBeat)
    {
        g_OnBeat = true;
        g_ToWall = GameAudio::StepsToBeat(Tide::CHARGE);
    }
    if (g_ToWall == Tide::CHARGE) GameAudio::PlayAt(GameSound::TideCharge, Tide::WALL_X);
    if (g_ToWall > 0) return false;
    FireWall();
    return true;
}

// The ship has absorbed its way through a wall: what is left of the wall runs into it.
void Take(Wall& wall)
{
    wall.absorbed = false; // (once)
    const float x = WallX(wall);
    g_Sweep = {SWEEP, x, GameState::player.y, GameState::player.y, wall.taken};
    for (EnemyBullet& bullet : GameState::enemyBullets)
    {
        if (!bullet.active || bullet.owner != GameEnemy::OWNER_TIDE || bullet.polarity != wall.taken || std::fabs(bullet.x - x) > 0.08f) continue;
        g_Sweep.top = (std::max)(g_Sweep.top, bullet.y);
        g_Sweep.bottom = (std::min)(g_Sweep.bottom, bullet.y);
        bullet.active = false;
    }
    GameAudio::PlayAt(GameSound::TideTake, GameState::player.x);
    Mod::OnAbsorbBonus(Balance::TIDE_WALL_ENERGY);
}

void StepFlying()
{
    for (Wall& wall : g_Flying)
    {
        if (wall.age < 0) continue;
        ++wall.age;
        const float x = WallX(wall);
        if (wall.absorbed && !wall.hurt && GameState::playerHp > 0 && x < GameState::player.x - TAKEN) Take(wall);
        if (x < -1.2f) wall.age = -1;
    }
}

// an emitter bursts, and the half of the wall that it has made falls apart
void Break(int half)
{
    g_Emitters[half].hp = 0;
    const float y = EmitterY(half);
    const Polarity colour = g_Next[half];
    GameEffect::SpawnExplosion(Tide::WALL_X, y, 0.17f);
    GameEffect::SpawnCut(Tide::WALL_X, y, 0.60f, half == TOP ? 0.62f : -0.62f, colour);
    GameEffect::SpawnCrystals(Tide::WALL_X, y, 8, 0.022f, GameEffect::TintOf(colour), 0.0f, 3.1416f, 0.008f, 0.022f);
    int n = 0;
    for (EnemyBullet& bullet : GameState::enemyBullets)
    {
        if (!bullet.active || bullet.owner != GameEnemy::OWNER_TIDE || (bullet.y > 0.0f) != (half == TOP)) continue;
        if (n++ % 3 == 0) GameEffect::SpawnCrystals(bullet.x, bullet.y, 1, 0.014f, GameEffect::TintOf(bullet.polarity), 0.0f, 3.1416f, 0.002f, 0.006f);
        bullet.active = false;
    }
    for (Wall& wall : g_Flying)
        wall.half[half] = false;
    GameAudio::PlayAt(GameSound::EmitterBreak, Tide::WALL_X);
    ScreenShake::Start(Shake::Blow);
    TimeFlow::Blow(5);
    GameState::score += Balance::TIDE_SCORE / 2 * GameState::GetScoreMultiplier();
    Mod::OnAbsorbBonus(Balance::TIDE_ENERGY * 0.5f);
    TideGate::BreakHalf(half == TOP);
    if (Alive(TOP) || Alive(BOTTOM)) return;
    g_Stage = Stage::None;
    TideGate::SetDark();
}

void Damage(int half, int points, bool beam)
{
    Emitter& emitter = g_Emitters[half];
    const float dealt = static_cast<float>((std::min)(points, emitter.hp)) / static_cast<float>(Balance::HP_UNIT);
    Mod::NoteDamage(static_cast<float>(points) / static_cast<float>(Balance::HP_UNIT));
    Mod::NoteDealt(dealt, 0.0f, beam);
    emitter.hp -= points;
    emitter.flash = 4;
    if (emitter.hp <= 0) Break(half);
}

void StepSeries()
{
    if (g_Fired < g_Series)
    {
        const int i = g_Fired;
        if (StepWall() && g_Fired < g_Series) Plan(Tide::GAP_LONG + (Tide::GAP_SHORT - Tide::GAP_LONG) * i / (std::max)(1, g_Series - 2));
        return;
    }
    // the answer comes at once: the last wall has passed the ship
    for (const Wall& wall : g_Flying)
        if (wall.age >= 0 && WallX(wall) > GameState::player.x - PASSED) return;
    if (Tide::HasGate(g_Wave) && !g_Open)
    {
        g_Stage = Stage::Between;
        g_Open = true;
        Plan(Tide::BETWEEN_FIRST);
        return;
    }
    if (!g_Hurt && GameState::playerHp > 0)
    {
        for (int half = 0; half < 2; ++half)
            if (Alive(half)) Break(half);
        return;
    }
    g_Stage = Stage::Leaving;
    g_Leaving = 0;
    g_Open = false;
    TideGate::Pass();
}
}

bool Tide::InWave(int wave)
{
    return wave >= 2 && wave <= 4;
}

bool Tide::HasGate(int wave)
{
    return wave == 2;
}

int Tide::WallCount(int wave)
{
    return HasGate(wave) ? LEARN_WALLS : (InWave(wave) ? wave + 1 : 0);
}

void Tide::Reset()
{
    g_Stage = Stage::None;
    g_Open = g_Hurt = false;
    for (Wall& wall : g_Flying)
        wall.age = -1;
    g_Emitters[TOP] = g_Emitters[BOTTOM] = {};
    g_Sweep.left = 0;
    g_Series = g_Fired = g_Age = g_Kick = g_Leaving = 0;
}

void Tide::Begin(int wave)
{
    Reset();
    g_Wave = wave;
    g_Stage = Stage::Series;
    g_Series = WallCount(wave);
    g_Emitters[TOP].hp = g_Emitters[BOTTOM].hp = LIFE;
    g_Next[TOP] = Rng::Next() % 2 == 0 ? Polarity::Blue : Polarity::Red; // (Plan takes the other one)
    Plan(ARRIVE + CHARGE);
    if (HasGate(wave)) TideGate::Dock();
    GameAudio::Play(GameSound::ChargerWarning);
}

void Tide::Surge()
{
    if (!Standing()) return;
    g_Stage = Stage::Series;
    g_Series = SURGE_WALLS;
    g_Fired = 0;
    g_Hurt = false;
    g_ToWall = (std::min)(g_ToWall, CHARGE + 20);
}

void Tide::Update(bool pairs)
{
    if (g_Sweep.left > 0 && --g_Sweep.left == 0) GameEffect::SpawnAbsorb(GameState::player.x, GameState::player.y, 0.17f, g_Sweep.colour);
    StepFlying();
    if (g_Stage == Stage::None) return;
    ++g_Age;
    if (g_Kick > 0) --g_Kick;
    for (Emitter& emitter : g_Emitters)
        if (emitter.flash > 0) --emitter.flash;
    switch (g_Stage)
    {
    case Stage::Series:
        StepSeries();
        break;
    case Stage::Between:
        if (StepWall()) Plan(pairs && g_Fired % 2 != 0 ? PAIR_GAP : BETWEEN_GAP);
        break;
    default:
        if (++g_Leaving >= LEAVE) g_Stage = Stage::None;
        break;
    }
    if (g_Stage == Stage::Series || g_Stage == Stage::Between)
    {
        if (g_Stage == Stage::Series && g_Fired >= g_Series)
            TideGate::SetDark();
        else
            TideGate::SetNext(g_Next[TOP], g_Next[BOTTOM], std::clamp(1.0f - static_cast<float>(g_ToWall) / static_cast<float>(CHARGE), 0.0f, 1.0f));
    }
}

bool Tide::Present()
{
    return g_Stage != Stage::None;
}

bool Tide::Active()
{
    return g_Stage == Stage::Series || g_Stage == Stage::Leaving;
}

bool Tide::Standing()
{
    return g_Stage == Stage::Between;
}

void Tide::OnHurt(float x)
{
    g_Hurt = true;
    if (Wall* wall = WallAt(x)) wall->hurt = true;
}

void Tide::OnAbsorb(float x)
{
    Wall* wall = WallAt(x);
    if (wall == nullptr) return;
    wall->absorbed = true;
    wall->taken = GameState::player.polarity;
}

bool Tide::HitByShot(const Bullet& bullet)
{
    if (!g_Open) return false;
    for (int half = 0; half < 2; ++half)
    {
        if (!Alive(half) || !Collision::CheckAABB(bullet.x, bullet.y, bullet.halfWidth, bullet.halfHeight, WALL_X, EmitterY(half), HALF_W, HALF_H)) continue;
        GameEffect::SpawnHit(bullet.x + bullet.halfWidth, bullet.y, false);
        GameAudio::PlayEnemyHit(static_cast<int>(EnemyType::Turret), true, WALL_X, bullet.polarity == Polarity::Red, false);
        Damage(half, Mod::PlayerShotDamage(1.0f), false);
        return true;
    }
    return false;
}

void Tide::HitByBeam(float left, float right, float top, float bottom)
{
    if (!g_Open || right < WALL_X - HALF_W || left > WALL_X + HALF_W) return;
    for (int half = 0; half < 2; ++half)
        if (Alive(half) && top >= EmitterY(half) - HALF_H && bottom <= EmitterY(half) + HALF_H) Damage(half, LIFE / BEAM_TICKS + 1, true);
}

bool Tide::NextEmitter(float& x, float& y)
{
    if (!g_Open || (!Alive(TOP) && !Alive(BOTTOM))) return false;
    const int near = GameState::player.y > 0.0f ? TOP : BOTTOM;
    x = WALL_X;
    y = EmitterY(Alive(near) ? near : 1 - near);
    return true;
}

namespace
{
// one emitter: a dark wedge that points to the middle of the screen, a hard edge and a core in the colour of the coming wall. The core shrinks with the life that is left
void DrawEmitter(float x, float y, float side, float r, float g, float b, float charge, float life, float flash)
{
    const float w = 0.052f, h = 0.060f / ASPECT; // half width, height
    const float tipY = y - side * h * 0.55f, backY = y + side * h * 0.65f, midY = y + side * h * 0.10f;
    const float dark = 0.075f + 0.60f * flash; // (white for a moment: it was hit)
    // hull
    GameVfx::DrawTri(x - w, midY, x + w, midY, x, tipY, dark, dark, dark * 1.4f, 1.0f, false);
    GameVfx::DrawTri(x - w, midY, x + w, midY, x + w * 0.6f, backY, dark * 1.7f, dark * 1.7f, dark * 2.2f, 1.0f, false);
    GameVfx::DrawTri(x - w, midY, x + w * 0.6f, backY, x - w * 0.6f, backY, dark * 1.7f, dark * 1.7f, dark * 2.2f, 1.0f, false);
    // edges
    const float edge = 0.55f + 0.45f * charge;
    GameVfx::DrawBar(x - w, midY, x, tipY, 0.005f, r, g, b, edge);
    GameVfx::DrawBar(x + w, midY, x, tipY, 0.005f, r, g, b, edge);
    GameVfx::DrawBar(x - w, midY, x - w * 0.6f, backY, 0.003f, 0.75f, 0.80f, 0.90f, 0.55f);
    GameVfx::DrawBar(x + w, midY, x + w * 0.6f, backY, 0.003f, 0.75f, 0.80f, 0.90f, 0.55f);
    // core
    GameVfx::DrawDiamond(x, midY, (0.014f + 0.010f * charge) * (0.45f + 0.55f * life), 0.0f, r, g, b, 1.0f);
    GameVfx::DrawDiamond(x, midY, (0.008f + 0.006f * charge) * (0.45f + 0.55f * life), 0.0f, 1.0f, 1.0f, 1.0f, 0.4f + 0.6f * charge);
    GameVfx::DrawRound(GameVfx::Sprite::Glow, x, tipY, 0.10f + 0.10f * charge, r, g, b, 0.20f + 0.45f * charge);
}

// four gold corners: shoot this
void DrawCorners(float x, float y)
{
    using GameColor::GOLD;
    const float k = 0.75f + 0.25f * std::sin(static_cast<float>(g_Age) * 0.12f);
    constexpr float W = 0.078f, H = 0.112f, L = 0.026f;
    for (float sx = -1.0f; sx <= 1.0f; sx += 2.0f)
        for (float sy = -1.0f; sy <= 1.0f; sy += 2.0f)
        {
            const float cx = x + sx * W, cy = y + sy * H;
            GameVfx::DrawBar(cx, cy, cx - sx * L, cy, 0.0042f, GOLD.r, GOLD.g, GOLD.b, 0.85f * k);
            GameVfx::DrawBar(cx, cy, cx, cy - sy * L / ASPECT, 0.0042f, GOLD.r, GOLD.g, GOLD.b, 0.85f * k);
        }
}

// the arm that holds an emitter of the gate: the nearest layer of the scenery, it reaches out of the picture
void DrawArm(float x, float y, float side)
{
    constexpr float END = 1.08f;
    const float y0 = y + side * 0.030f, y1 = y + side * 0.150f;
    GameVfx::DrawTri(x, y0 - 0.030f, x, y0 + 0.030f, END, y1 + 0.060f, 0.055f, 0.060f, 0.080f, 1.0f, false);
    GameVfx::DrawTri(x, y0 - 0.030f, END, y1 - 0.060f, END, y1 + 0.060f, 0.055f, 0.060f, 0.080f, 1.0f, false);
    GameVfx::DrawBar(x, y0 - side * 0.030f, END, y1 - side * 0.060f, 0.003f, 0.75f, 0.80f, 0.90f, 0.40f);
}

// The light of a taken wall: it runs along the wall from both ends into the ship.
void DrawSweep()
{
    if (g_Sweep.left <= 0) return;
    const float t = 1.0f - static_cast<float>(g_Sweep.left) / static_cast<float>(SWEEP);
    const float eased = t * t;
    const float shipX = GamePlayer::GetRenderX(GameState::player), shipY = GamePlayer::GetRenderY(GameState::player);
    float r, g, b;
    GameVfx::GetPolarityColor(g_Sweep.colour == Polarity::Red, r, g, b);
    for (const float end : {g_Sweep.top, g_Sweep.bottom})
    {
        const float x = g_Sweep.x + (shipX - g_Sweep.x) * eased, y = end + (shipY - end) * eased; // the head
        GameVfx::DrawBar(x, y, shipX, shipY, 0.016f, r, g, b, 0.35f);
        GameVfx::DrawBar(x, y, shipX, shipY, 0.006f, r, g, b, 0.95f);
        GameVfx::DrawBar(x, y, shipX, shipY, 0.002f, 1.0f, 1.0f, 1.0f, 0.80f);
        GameVfx::DrawDiamond(x, y, 0.016f, 0.0f, 1.0f, 1.0f, 1.0f, 0.95f);
        GameVfx::DrawRound(GameVfx::Sprite::Glow, x, y, 0.11f, r, g, b, 0.60f);
    }
}

// What to do, without words: while the next wall has another colour than the ship at its height, a ring in the colour of the wall closes in on the ship. It is gone as soon as
// the colour is right, and it touches the hull when the wall does.
void DrawAnswer()
{
    constexpr float SEEN = 0.80f; // the distance from which the ring shows
    const Player& ship = GameState::player;
    if (GameState::playerHp <= 0) return;
    const int half = ship.y > 0.0f ? TOP : BOTTOM;
    const Wall* next = nullptr;
    float away = SEEN;
    for (const Wall& wall : g_Flying)
    {
        if (wall.age < 0 || !wall.half[half]) continue;
        const float x = WallX(wall);
        const float d = GameTimer::Blend(x + Tide::SPEED, x) - ship.x;
        if (d < 0.0f || d >= away) continue; // it has passed, or it is still far
        away = d;
        next = &wall;
    }
    if (next == nullptr || next->colour[half] == ship.polarity) return;
    const float near = 1.0f - away / SEEN;
    const float radius = 0.085f + 0.20f * (1.0f - near);
    float r, g, b;
    GameVfx::GetPolarityColor(next->colour[half] == Polarity::Red, r, g, b);
    constexpr int PARTS = 4, STEPS = 9; // four arcs with a gap between them
    for (int k = 0; k < PARTS * STEPS; ++k)
    {
        const float a0 = 6.2831853f * (static_cast<float>(k / STEPS) + 0.10f + 0.80f * static_cast<float>(k % STEPS) / STEPS) / PARTS;
        const float a1 = a0 + 6.2831853f * 0.80f / (PARTS * STEPS);
        GameVfx::DrawBar(ship.x + std::cos(a0) * radius, ship.y + std::sin(a0) * radius / ASPECT, ship.x + std::cos(a1) * radius, ship.y + std::sin(a1) * radius / ASPECT,
                         0.0035f + 0.0045f * near, r, g, b, 0.25f + 0.70f * near);
    }
}
}

void Tide::Draw()
{
    DrawSweep();
    if (g_Stage == Stage::None) return;
    DrawAnswer();
    const float in = Smooth(static_cast<float>(g_Age) / static_cast<float>(ARRIVE));
    const float out = g_Stage == Stage::Leaving ? Smooth(static_cast<float>(g_Leaving) / static_cast<float>(LEAVE)) : 0.0f;
    const float kick = static_cast<float>(g_Kick) / static_cast<float>(KICK);
    const float x = WALL_X + OUTSIDE * (1.0f - in + out) + 0.030f * kick * kick;
    const bool more = g_Stage == Stage::Between || (g_Stage == Stage::Series && g_Fired < g_Series);
    const float charge = more ? std::clamp(1.0f - static_cast<float>(g_ToWall) / static_cast<float>(CHARGE), 0.0f, 1.0f) : 0.0f;

    for (int half = 0; half < 2; ++half)
    {
        if (!Alive(half)) continue;
        const float side = half == TOP ? 1.0f : -1.0f;
        float r, g, b;
        GameVfx::GetPolarityColor(g_Next[half] == Polarity::Red, r, g, b);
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
        if (HasGate(g_Wave)) DrawArm(x, EmitterY(half), side);
        DrawEmitter(x, EmitterY(half), side, r, g, b, charge, static_cast<float>(g_Emitters[half].hp) / static_cast<float>(LIFE),
                    static_cast<float>(g_Emitters[half].flash) / 4.0f);
        if (g_Open) DrawCorners(x, EmitterY(half));
    }
}
