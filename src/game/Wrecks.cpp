#include "game/Wrecks.h"

#include "core/GameAudio.h"
#include "core/GameColor.h"
#include "core/GameTimer.h"
#include "core/Rng.h"
#include "game/GameEffect.h"
#include "game/GameEnemy.h"
#include "game/GameState.h"
#include "game/GameVfx.h"
#include "game/ScreenShake.h"
#include "game/TimeFlow.h"
#include "game/WreckBelt.h"
#include "rogue/Balance.h"
#include "rogue/Modules.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace
{
using GameVfx::ASPECT;
using Wrecks::Kind;

constexpr int BODY_MAX = 40;
constexpr int BLAST_MAX = 24;
constexpr float RIGHT = 1.18f; // where a wreck comes from
constexpr float SMALL = 0.050f, LARGE = 0.074f;
constexpr int SMALL_HP = 4, LARGE_HP = 9; // in shots
constexpr int DRIFT_FIRST = 50, DRIFT_GAP = 105, DRIFT_MAX = 6;
constexpr int CELL_EVERY = 3; // of the pieces that come between the ships, one brings a cell
constexpr float LESSON_SPEED = 0.0066f;
constexpr int LESSON_ROW = 120;       // the row of cells comes this long after the nest
constexpr float LESSON_DONE = -0.30f; // the lesson is over when the rest of it is here
constexpr float EDGE = 1.35f;         // a blast reaches this far out of the screen: the back of the wall
constexpr float ARMED = 0.78f;        // the cells of the lesson and of the wall can be shot from here on: the player has seen them by then
constexpr int OPEN_STEPS = 45;        // the wall is open: the moment before the wave is won
constexpr int CHAIN_MEMORY = 40;      // steps after which a chain is over

enum class Stage
{
    None,
    Drift,
    Lesson,
    Barrier,
    Passing
};

struct Body
{
    bool active = false;
    Kind kind = Kind::Scrap;
    float x = 0.0f, y = 0.0f, prevX = 0.0f, prevY = 0.0f;
    float vx = 0.0f, vy = 0.0f;
    float radius = 0.0f, angle = 0.0f, spin = 0.0f;
    int hp = 0, maxHp = 1; // in points (Balance::HP_UNIT)
    int flash = 0;
    int seed = 0;
    int fuse = 0;                     // a cell: steps until it bursts, 0: nothing has set it off
    float fromX = 0.0f, fromY = 0.0f; // ... and the blast that did
    bool scripted = false;            // a part of the lesson or of the barrier
};

struct Blast // of a mine that a chain has reached
{
    int delay = 0;
    float x = 0.0f, y = 0.0f;
};

Stage g_Stage = Stage::None;
Body g_Bodies[BODY_MAX];
Blast g_Blasts[BLAST_MAX];
int g_Time = 0;   // steps of the stage
int g_ToNext = 0; // steps until the next piece of the drift
int g_Pieces = 0; // of the drift
int g_Seed = 0;
bool g_Taught = false; // the lesson is over: cells come between the ships
bool g_RowSent = false;
int g_Chain = 0, g_ChainTimer = 0;
float g_LastY = 0.0f;
bool g_BarrierOpen = false;

float Rnd(float a, float b)
{
    return a + (b - a) * static_cast<float>(Rng::Next() % 1000) / 999.0f;
}

// does a box touch the round hull of a body? (its radius is in x units, the picture is wider than high)
bool Touches(const Body& body, float x, float y, float halfWidth, float halfHeight)
{
    const float dx = (std::max)(0.0f, std::fabs(x - body.x) - halfWidth);
    const float dy = (std::max)(0.0f, std::fabs(y - body.y) - halfHeight) * ASPECT;
    return dx * dx + dy * dy < body.radius * body.radius;
}

Body* Add(Kind kind, float x, float y, float radius, float speed)
{
    for (Body& body : g_Bodies)
    {
        if (body.active) continue;
        body = {};
        body.active = true;
        body.kind = kind;
        body.x = body.prevX = x;
        body.y = body.prevY = y;
        body.vx = -speed;
        body.radius = radius;
        body.angle = Rnd(0.0f, 6.28f);
        body.spin = Rnd(0.002f, 0.006f) * (Rng::Next() % 2 == 0 ? 1.0f : -1.0f);
        body.maxHp = body.hp = (kind == Kind::Cell ? 1 : (radius > 0.062f ? LARGE_HP : SMALL_HP)) * Balance::HP_UNIT;
        body.seed = ++g_Seed;
        return &body;
    }
    return nullptr;
}

void AddScripted(Kind kind, float x, float y, float radius, float speed)
{
    if (Body* body = Add(kind, x, y, radius, speed)) body->scripted = true;
}

// can a shot set off this cell? (before that its core is dark and it has no gold corners)
bool Armed(const Body& cell)
{
    return !cell.scripted || cell.x <= ARMED;
}

int Alive(bool scripted)
{
    return static_cast<int>(std::count_if(std::begin(g_Bodies), std::end(g_Bodies), [scripted](const Body& b) { return b.active && b.scripted == scripted; }));
}

void Break(Body& body)
{
    body.active = false;
    GameEffect::SpawnExplosion(body.x, body.y, body.radius * 0.90f);
    GameEffect::SpawnCrystals(body.x, body.y, body.radius > 0.062f ? 6 : 4, body.radius * 0.42f, GameEffect::CrystalTint::White, 0.0f, 3.1416f, 0.004f, 0.014f, 16, 30);
    GameAudio::PlayAt(GameSound::WreckBreak, body.x);
    ScreenShake::Start(Shake::Tick);
    GameState::score += Balance::WRECK_SCORE * GameState::GetScoreMultiplier();
}

void SetOff(Body& cell, int delay, float fromX, float fromY)
{
    if (cell.fuse > 0) return;
    cell.fuse = delay;
    cell.fromX = fromX;
    cell.fromY = fromY;
}

void Burst(float x, float y)
{
    const auto reaches = [x, y](float bx, float by, float radius)
    {
        const float dx = bx - x, dy = (by - y) * ASPECT, r = Wrecks::BLAST_RADIUS + radius;
        return dx * dx + dy * dy < r * r;
    };
    WreckBelt::Flash(x, y);
    GameEffect::SpawnExplosion(x, y, 0.17f);
    GameAudio::PlayAt(GameSound::CellBlast, x);
    if (g_Chain > 0) GameAudio::PlayKillChain(g_Chain - 1, x); // every link is a note higher
    ScreenShake::Start(Shake::Blow);
    ++g_Chain;
    g_ChainTimer = CHAIN_MEMORY;
    GameState::score += Balance::CELL_SCORE * GameState::GetScoreMultiplier();
    Mod::OnAbsorbBonus(Balance::CELL_ENERGY);

    for (Body& body : g_Bodies)
    {
        if (!body.active || body.x > EDGE || !reaches(body.x, body.y, body.radius * 0.5f)) continue;
        if (body.kind == Kind::Cell)
            SetOff(body, Wrecks::CHAIN_DELAY, x, y);
        else
            Break(body);
    }
    int swept = 0;
    for (EnemyBullet& bullet : GameState::enemyBullets)
    {
        if (!bullet.active || !reaches(bullet.x, bullet.y, 0.0f)) continue;
        bullet.active = false;
        if (bullet.fuse > 0) // a mine: it does not throw its ring, it is the next link of the chain
        {
            for (Blast& blast : g_Blasts)
            {
                if (blast.delay > 0) continue;
                blast = {Wrecks::CHAIN_DELAY, bullet.x, bullet.y};
                break;
            }
        }
        else if (swept++ % 3 == 0)
            GameEffect::SpawnCrystals(bullet.x, bullet.y, 1, 0.014f, bullet.neutral ? GameEffect::CrystalTint::White : GameEffect::TintOf(bullet.polarity), 0.0f, 3.1416f, 0.002f,
                                      0.006f);
    }
    for (Enemy& enemy : GameState::enemies)
        if (GameEnemy::CanBeHit(enemy) && reaches(enemy.x, enemy.y, enemy.halfWidth * 0.5f)) Mod::BlastEnemy(enemy, Balance::CELL_BLAST_HITS);
}

void Damage(Body& body, int points)
{
    if (body.kind == Kind::Cell)
    {
        if (Armed(body))
            SetOff(body, 1, body.x, body.y);
        else
            GameAudio::PlayAt(GameSound::BossArmor, body.x);
        return;
    }
    body.hp -= points;
    body.flash = 4;
    if (body.hp <= 0)
        Break(body);
    else
        GameAudio::PlayAt(GameSound::WreckHit, body.x);
}

// one piece of the drift, away from the height of the last one; now and then it is a cell between two pieces of scrap
void SendPiece()
{
    ++g_Pieces;
    float y = 0.0f;
    for (int i = 0; i < 6; ++i)
    {
        y = Rnd(-0.62f, 0.62f);
        if (std::fabs(y - g_LastY) > 0.35f) break;
    }
    g_LastY = y;
    const float speed = Rnd(0.0038f, 0.0050f);
    if (g_Taught && g_Pieces % CELL_EVERY == 0)
    {
        Add(Kind::Cell, RIGHT, y, Wrecks::CELL_RADIUS, speed);
        Add(Kind::Scrap, RIGHT + 0.05f, y + 0.21f, SMALL, speed);
        Add(Kind::Scrap, RIGHT + 0.07f, y - 0.20f, SMALL, speed);
        return;
    }
    Add(Kind::Scrap, RIGHT, y, g_Pieces % 2 == 0 ? LARGE : SMALL, speed);
}

void SendNest()
{
    const float y = Rnd(-0.18f, 0.18f);
    AddScripted(Kind::Cell, RIGHT, y, Wrecks::CELL_RADIUS, LESSON_SPEED);
    constexpr float PLACE[6][2] = {{0.10f, 0.10f}, {0.10f, -0.16f}, {0.00f, 0.27f}, {0.02f, -0.29f}, {0.17f, 0.30f}, {0.20f, -0.05f}};
    for (int i = 0; i < 6; ++i)
        AddScripted(Kind::Scrap, RIGHT + PLACE[i][0], y + PLACE[i][1], i % 3 == 0 ? LARGE : SMALL, LESSON_SPEED);
}

void SendRow()
{
    const float up = Rng::Next() % 2 == 0 ? 1.0f : -1.0f;
    for (int i = 0; i < 4; ++i)
    {
        const float x = RIGHT + 0.12f * static_cast<float>(i), y = up * (-0.57f + 0.38f * static_cast<float>(i));
        AddScripted(Kind::Cell, x, y, Wrecks::CELL_RADIUS, LESSON_SPEED);
        AddScripted(Kind::Scrap, x + 0.10f, y - up * 0.04f, i % 2 == 0 ? LARGE : SMALL, LESSON_SPEED);
    }
}

void OpenBarrier()
{
    if (g_BarrierOpen) return;
    g_BarrierOpen = true;
    GameState::score += Balance::TIDE_SCORE * GameState::GetScoreMultiplier();
    Mod::OnAbsorbBonus(Balance::TIDE_ENERGY);
    ScreenShake::Start(Shake::Heavy);
    TimeFlow::Blow(6);
    WreckBelt::Pass();
}

void StepStage()
{
    switch (g_Stage)
    {
    case Stage::Drift:
        if (--g_ToNext > 0) break;
        g_ToNext = DRIFT_GAP;
        if (Alive(false) < DRIFT_MAX) SendPiece();
        break;
    case Stage::Lesson:
    {
        if (g_Time == LESSON_ROW) g_RowSent = true, SendRow();
        if (!g_RowSent) break;
        const bool over = std::none_of(std::begin(g_Bodies), std::end(g_Bodies), [](const Body& b) { return b.active && b.scripted && b.x > LESSON_DONE; });
        if (!over) break;
        g_Stage = Stage::Drift;
        g_Taught = true;
        g_ToNext = DRIFT_GAP;
        for (Body& body : g_Bodies)
            body.scripted = false;
        break;
    }
    case Stage::Barrier:
    {
        const bool closed = std::any_of(std::begin(g_Bodies), std::end(g_Bodies), [](const Body& b) { return b.active && b.scripted; });
        if (!closed)
        {
            if (!g_BarrierOpen) g_Time = 0;
            OpenBarrier();
            if (g_Time >= OPEN_STEPS) g_Stage = Stage::Passing;
            break;
        }
        // (the ship has squeezed through: what is left of the wall is behind it)
        const bool behind = std::none_of(std::begin(g_Bodies), std::end(g_Bodies), [](const Body& b) { return b.active && b.scripted && b.x > GameState::player.x - 0.12f; });
        if (behind) Wrecks::Pass();
        break;
    }
    default:
        break;
    }
}
}

bool Wrecks::InWave(int wave)
{
    return wave == 3;
}

void Wrecks::Reset()
{
    g_Stage = Stage::None;
    for (Body& body : g_Bodies)
        body.active = false;
    for (Blast& blast : g_Blasts)
        blast.delay = 0;
    g_Time = g_ToNext = g_Pieces = g_Seed = g_Chain = g_ChainTimer = 0;
    g_Taught = g_RowSent = g_BarrierOpen = false;
    g_LastY = 0.0f;
}

void Wrecks::Begin()
{
    Reset();
    g_Stage = Stage::Drift;
    g_ToNext = DRIFT_FIRST;
}

void Wrecks::Lesson()
{
    if (g_Stage != Stage::Drift) return;
    g_Stage = Stage::Lesson;
    g_Time = 0;
    g_RowSent = false;
    SendNest();
}

void Wrecks::Barrier()
{
    if (g_Stage != Stage::Drift) return;
    g_Stage = Stage::Barrier;
    g_Time = 0;
    GameAudio::Play(GameSound::HullGroan);
    ScreenShake::Start(Shake::Tick);
    constexpr float R = 0.090f;
    for (int i = 0; i < 7; ++i) // two layers: the second one closes the seams of the first
        AddScripted(Kind::Scrap, RIGHT + 0.12f, -0.93f + 0.31f * static_cast<float>(i), R, BARRIER_SPEED);
    for (int i = 0; i < 6; ++i)
        AddScripted(Kind::Scrap, RIGHT + 0.23f, -0.775f + 0.31f * static_cast<float>(i), R, BARRIER_SPEED);
    for (int i = 0; i < BARRIER_CELLS; ++i)
        AddScripted(Kind::Cell, RIGHT - 0.01f, -0.66f + 0.44f * static_cast<float>(i), CELL_RADIUS, BARRIER_SPEED);
    for (Body& body : g_Bodies)
        if (body.active && body.scripted && body.kind == Kind::Scrap) body.spin *= 0.15f;
}

void Wrecks::Pass()
{
    if (g_Stage == Stage::None) return;
    g_Stage = Stage::Passing;
    WreckBelt::Pass();
}

void Wrecks::Update()
{
    if (g_Stage == Stage::None) return;
    ++g_Time;
    if (g_ChainTimer > 0 && --g_ChainTimer == 0) g_Chain = 0;
    for (Body& body : g_Bodies)
    {
        if (!body.active) continue;
        body.prevX = body.x;
        body.prevY = body.y;
        if (g_Stage == Stage::Passing || g_BarrierOpen) body.vx -= 0.0011f;
        body.x += body.vx;
        body.y += body.vy;
        body.angle += body.spin;
        if (body.flash > 0) --body.flash;
        if (body.x < -1.20f) body.active = false;
    }
    for (Body& body : g_Bodies)
    {
        if (!body.active || body.fuse <= 0 || --body.fuse > 0) continue;
        body.active = false;
        Burst(body.x, body.y);
    }
    for (Blast& blast : g_Blasts)
        if (blast.delay > 0 && --blast.delay == 0) Burst(blast.x, blast.y);
    StepStage();
}

bool Wrecks::Active()
{
    return g_Stage == Stage::Lesson || g_Stage == Stage::Barrier;
}

bool Wrecks::Standing()
{
    return g_Stage == Stage::Drift;
}

bool Wrecks::HitByShot(const Bullet& bullet)
{
    if (g_Stage == Stage::None || g_Stage == Stage::Passing) return false;
    for (Body& body : g_Bodies)
    {
        if (!body.active || body.x > 1.0f || !Touches(body, bullet.x, bullet.y, bullet.halfWidth, bullet.halfHeight)) continue;
        GameEffect::SpawnHit(bullet.x + bullet.halfWidth, bullet.y, false);
        Damage(body, Mod::PlayerShotDamage(1.0f));
        return true;
    }
    return false;
}

void Wrecks::HitByBeam(float left, float right, float top, float bottom)
{
    if (g_Stage == Stage::None || g_Stage == Stage::Passing) return;
    for (Body& body : g_Bodies)
        if (body.active && body.x <= 1.0f && Touches(body, (left + right) * 0.5f, (top + bottom) * 0.5f, (right - left) * 0.5f, (top - bottom) * 0.5f))
            Damage(body, body.maxHp / 2 + 1);
}

void Wrecks::Collide()
{
    if (g_Stage == Stage::None || g_Stage == Stage::Passing) return;
    for (EnemyBullet& bullet : GameState::enemyBullets)
    {
        if (!bullet.active || bullet.fuse > 0) continue; // (a mine drifts among the scrap: it waits for a blast)
        for (const Body& body : g_Bodies)
        {
            if (!body.active || body.x > 1.0f || !Touches(body, bullet.x, bullet.y, 0.0f, 0.0f)) continue;
            bullet.active = false;
            GameEffect::SpawnHit(bullet.x, bullet.y, false);
            break;
        }
    }
    for (Enemy& enemy : GameState::enemies)
    {
        if (!enemy.active || enemy.type != EnemyType::Charger || enemy.state != EnemyState::Charging) continue;
        for (Body& body : g_Bodies)
        {
            if (!body.active || !Touches(body, enemy.x, enemy.y, enemy.halfWidth * 0.6f, enemy.halfHeight * 0.6f)) continue;
            if (body.kind == Kind::Cell)
                SetOff(body, 1, body.x, body.y);
            else
                Break(body);
            Mod::BlastEnemy(enemy, Balance::WRECK_RAM_HITS); // a plain charger does not survive it
            break;
        }
    }
}

bool Wrecks::HitsShip(const Player& player, float hurtHalfWidth, float hurtHalfHeight)
{
    if (g_Stage == Stage::None || g_Stage == Stage::Passing) return false;
    for (Body& body : g_Bodies)
    {
        if (!body.active || body.kind == Kind::Cell || !Touches(body, player.x, player.y, hurtHalfWidth, hurtHalfHeight)) continue;
        Break(body);
        return true;
    }
    return false;
}

namespace
{
// the first body on a line, and how far away it is
Body* FirstOnLine(float x0, float y0, float angle, float& reach)
{
    reach = 9.0f;
    if (g_Stage == Stage::None || g_Stage == Stage::Passing) return nullptr;
    const float c = std::cos(angle), s = std::sin(angle);
    Body* first = nullptr;
    for (Body& body : g_Bodies)
    {
        if (!body.active || body.x > 1.0f) continue;
        const float dx = body.x - x0, dy = (body.y - y0) * ASPECT;
        const float along = dx * c + dy * s, across = std::fabs(-dx * s + dy * c);
        if (along <= 0.0f || across >= body.radius) continue;
        const float face = (std::max)(0.0f, along - std::sqrt(body.radius * body.radius - across * across));
        if (face >= reach) continue;
        reach = face;
        first = &body;
    }
    return first;
}
}

float Wrecks::RailReach(float x0, float y0, float angle)
{
    float reach = 0.0f;
    FirstOnLine(x0, y0, angle, reach);
    return reach;
}

void Wrecks::BreakOnRail(float x0, float y0, float angle)
{
    float reach = 0.0f;
    Body* body = FirstOnLine(x0, y0, angle, reach);
    if (body == nullptr) return;
    if (body->kind == Kind::Cell)
        SetOff(*body, 1, body->x, body->y);
    else
        Break(*body);
}

bool Wrecks::Spawn(Kind kind, float x, float y, float radius)
{
    return Add(kind, x, y, radius, 0.0f) != nullptr;
}

int Wrecks::GetObstacles(Obstacle* out, int capacity)
{
    if (g_Stage == Stage::Passing) return 0;
    int n = 0;
    for (const Body& body : g_Bodies)
        if (body.active && body.kind == Kind::Scrap && n < capacity) out[n++] = {body.x, body.y, body.vx, body.vy, body.radius * 0.9f, body.radius * 0.9f / ASPECT};
    return n;
}

bool Wrecks::NextCell(float& x, float& y)
{
    if (g_Stage == Stage::None || g_Stage == Stage::Passing) return false;
    const Body* best = nullptr;
    for (const Body& body : g_Bodies)
    {
        if (!body.active || body.kind != Kind::Cell || body.fuse > 0 || body.x > 1.0f || !Armed(body) || body.x < GameState::player.x + 0.10f) continue;
        if (best == nullptr || std::fabs(body.y - GameState::player.y) < std::fabs(best->y - GameState::player.y)) best = &body;
    }
    if (best == nullptr) return false;
    x = best->x;
    y = best->y;
    return true;
}

int Wrecks::Count(Kind kind)
{
    return static_cast<int>(std::count_if(std::begin(g_Bodies), std::end(g_Bodies), [kind](const Body& b) { return b.active && b.kind == kind; }));
}

namespace
{
// a fuel cell: a short dark tank with pale caps and a gold core, in four gold corners
void DrawCell(const Body& body, float x, float y)
{
    using GameColor::GOLD;
    const float time = GameTimer::WorldTime();
    const float beat = 0.5f + 0.5f * std::sin(time * 0.13f + static_cast<float>(body.seed));
    const float w = body.radius, h = body.radius * 0.72f / ASPECT;
    const float lit = body.fuse > 0 ? 1.0f : 0.0f;
    const float d = 0.10f + 0.75f * lit;
    // the tank, upper half in the light
    GameVfx::DrawTri(x - w, y, x - w * 0.62f, y + h, x + w * 0.62f, y + h, d * 1.9f, d * 2.0f, d * 2.4f, 1.0f, false);
    GameVfx::DrawTri(x - w, y, x + w * 0.62f, y + h, x + w, y, d * 1.6f, d * 1.7f, d * 2.1f, 1.0f, false);
    GameVfx::DrawTri(x - w, y, x - w * 0.62f, y - h, x + w * 0.62f, y - h, d, d * 1.05f, d * 1.3f, 1.0f, false);
    GameVfx::DrawTri(x - w, y, x + w * 0.62f, y - h, x + w, y, d * 0.9f, d * 0.95f, d * 1.2f, 1.0f, false);
    GameVfx::DrawBar(x - w * 0.62f, y + h, x + w * 0.62f, y + h, 0.0035f, 0.80f, 0.86f, 0.96f, 0.90f);
    GameVfx::DrawBar(x - w * 0.62f, y - h, x + w * 0.62f, y - h, 0.0025f, 0.55f, 0.60f, 0.70f, 0.60f);
    for (const float side : {-1.0f, 1.0f})
        GameVfx::DrawBar(x + side * w * 0.56f, y - h, x + side * w * 0.56f, y + h, 0.0045f, 0.62f, 0.68f, 0.78f, 0.85f, false);
    if (!Armed(body))
    {
        GameVfx::DrawDiamond(x, y, 0.0140f, 0.0f, 0.30f, 0.24f, 0.10f, 0.95f, false);
        return;
    }
    GameVfx::DrawRound(GameVfx::Sprite::Glow, x, y, 0.085f + 0.02f * beat, GOLD.r, GOLD.g, GOLD.b, 0.35f + 0.20f * beat);
    GameVfx::DrawDiamond(x, y, 0.0165f, 0.0f, GOLD.r, GOLD.g, GOLD.b, 0.95f);
    GameVfx::DrawDiamond(x, y, 0.0080f, 0.0f, 1.0f, 1.0f, 1.0f, 0.60f + 0.40f * beat);
    if (body.fuse > 0)
    {
        // the chain runs along here
        GameVfx::DrawBar(body.fromX, body.fromY, x, y, 0.012f, GOLD.r, GOLD.g, GOLD.b, 0.45f);
        GameVfx::DrawBar(body.fromX, body.fromY, x, y, 0.004f, 1.0f, 1.0f, 1.0f, 0.90f);
        return;
    }
    const float k = 0.70f + 0.30f * beat;
    const float cw = body.radius * 1.45f, ch = body.radius * 1.30f / ASPECT, len = 0.016f;
    for (const float sx : {-1.0f, 1.0f})
        for (const float sy : {-1.0f, 1.0f})
        {
            const float cx = x + sx * cw, cy = y + sy * ch;
            GameVfx::DrawBar(cx, cy, cx - sx * len, cy, 0.0036f, GOLD.r, GOLD.g, GOLD.b, 0.85f * k);
            GameVfx::DrawBar(cx, cy, cx, cy - sy * len / ASPECT, 0.0036f, GOLD.r, GOLD.g, GOLD.b, 0.85f * k);
        }
}
}

void Wrecks::Draw()
{
    if (g_Stage == Stage::None) return;
    for (const Body& body : g_Bodies)
    {
        if (!body.active || body.kind != Kind::Scrap) continue;
        const float x = GameTimer::Blend(body.prevX, body.x), y = GameTimer::Blend(body.prevY, body.y);
        const float hurt = 1.0f - static_cast<float>(body.hp) / static_cast<float>(body.maxHp);
        WreckBelt::DrawHulk({x, y, body.radius * (body.radius > LARGE ? 1.42f : 1.16f), body.angle, body.seed, 1.0f, 1.0f, 0.85f, hurt, static_cast<float>(body.flash) / 4.0f});
    }
    for (const Body& body : g_Bodies)
        if (body.active && body.kind == Kind::Cell) DrawCell(body, GameTimer::Blend(body.prevX, body.x), GameTimer::Blend(body.prevY, body.y));
    WreckBelt::DrawFlashes();
}
