#include "game/Cruiser.h"

#include "core/Collision.h"
#include "core/GameAudio.h"
#include "core/Rng.h"
#include "game/CruiserInternal.h"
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
#include <iterator>

namespace CruiserInternal
{
Stage g_Stage = Stage::None;
Turret g_Turrets[TURRET_MAX];
int g_Time = 0;
float g_Scroll = 0.0f, g_PrevScroll = 0.0f;
float g_Rise = 0.0f;
float g_Sink = 0.0f, g_PrevSink = 0.0f;
float g_BridgeX = 0.0f, g_PrevBridgeX = 0.0f;
bool g_Shield = false;
int g_CoreHp = 0, g_CoreMax = 1, g_CoreFlash = 0, g_ShieldFlash = 0;

float DeckY()
{
    const float t = g_Rise * g_Rise * (3.0f - 2.0f * g_Rise);
    return DECK_Y - 0.55f * (1.0f - t) - g_Sink;
}

float BlastX(int n)
{
    return g_BridgeX - 1.65f * static_cast<float>(n) / static_cast<float>(SINK_BLASTS);
}
}

namespace
{
using namespace CruiserInternal;
using GameVfx::ASPECT;

constexpr float RIGHT = 1.18f;
constexpr float SPEED = 0.0050f; // of the hull, x units a step
constexpr float RISE_STEP = 1.0f / 260.0f;
constexpr float SHIP_GAP = 0.095f;              // the middle of the ship stays this far above the deck
constexpr int LESSON_AT[4] = {1, 90, 190, 205}; // the four turrets of the lesson: one, the other colour, then a pair
constexpr float LESSON_DONE = -0.25f;
constexpr int DECK_GAP = 200, DECK_MAX = 3; // between two turrets while ships are there
constexpr int REST = 125;                   // of a turret on the deck between two bursts
constexpr int BURST = 3, BURST_GAP = 9;
constexpr float SHOT_SPEED = 0.0100f;
constexpr float FIRES_UNTIL = 0.20f; // a turret that is not further than this ahead of the ship is quiet
constexpr float BRIDGE_START = 1.32f;
constexpr int TURN = 58; // steps from the shot of one turret of the bridge to the next; the light grows over the last ones
constexpr int FAN = 5;
constexpr float FAN_ANGLE = 0.52f, FAN_SPEED = 0.0092f;
constexpr float BRIDGE_Y[Cruiser::BRIDGE_TURRETS] = {DECK_Y + TURRET_H, -0.290f, 0.070f, 0.400f};
constexpr float BRIDGE_DX[Cruiser::BRIDGE_TURRETS] = {-0.060f, 0.0f, 0.0f, 0.020f};
constexpr int CLIMB_BLASTS = 3, CLIMB_GAP = 11;
constexpr int SINK_STEPS = 145; // from the reactor going up until the wave is won

int g_ToNext = 0;
int g_LessonSent = 0;
int g_Turn = -1; // the turret of the bridge that fires next
Polarity g_NextColour = Polarity::Red;
float g_SinkSpeed = 0.0f;

Polarity Other(Polarity p)
{
    return p == Polarity::Red ? Polarity::Blue : Polarity::Red;
}

Turret* Add(float x, float y, Polarity polarity, int hp)
{
    for (Turret& turret : g_Turrets)
    {
        if (turret.active) continue;
        turret = {};
        turret.active = true;
        turret.x = turret.prevX = x;
        turret.y = y;
        turret.polarity = polarity;
        turret.hp = turret.maxHp = hp * Balance::HP_UNIT;
        turret.toFire = REST;
        return &turret;
    }
    return nullptr;
}

void SendTurret()
{
    if (Turret* turret = Add(RIGHT, DECK_Y + TURRET_H, g_NextColour, Balance::DECK_TURRET_HP)) turret->toFire = 95; // (it is well on the screen by then)
    g_NextColour = Other(g_NextColour);
}

// direction from a turret to the ship, in the coordinates of the bullets
float AngleToShip(const Turret& turret)
{
    return std::atan2(GameState::player.y - turret.y, GameState::player.x - turret.x);
}

void Fire(Turret& turret, float angle, float speed)
{
    const float muzzleX = turret.x + std::cos(turret.angle) * 0.060f, muzzleY = turret.y + std::sin(turret.angle) * 0.060f / ASPECT;
    GameEnemy::SpawnFieldBullet(GameState::enemyBullets, GameState::ENEMY_BULLET_MAX, muzzleX, muzzleY, angle, speed, turret.polarity, GameEnemy::OWNER_CRUISER,
                                Balance::DMG_CRUISER);
    turret.kick = 8;
}

void Aim(Turret& turret)
{
    const float to = std::atan2((GameState::player.y - turret.y) * ASPECT, GameState::player.x - turret.x);
    float turn = to - turret.angle;
    while (turn > 3.1416f)
        turn -= 6.2832f;
    while (turn < -3.1416f)
        turn += 6.2832f;
    turret.angle += std::clamp(turn, -0.045f, 0.045f);
}

void StepTurrets()
{
    for (Turret& turret : g_Turrets)
    {
        if (!turret.active) continue;
        if (turret.flash > 0) --turret.flash;
        if (turret.kick > 0) --turret.kick;
        if (turret.x < -1.2f) turret.active = false;
        if (turret.dead) continue;
        Aim(turret);
        if (turret.bridge) continue; // (they take turns: StepBridge)
        if (--turret.toFire > 0) continue;
        if (turret.x < GameState::player.x + FIRES_UNTIL || GameState::playerHp <= 0)
        {
            turret.toFire = REST;
            continue;
        }
        if (turret.shots == 0) turret.shots = BURST;
        Fire(turret, AngleToShip(turret), SHOT_SPEED);
        if (turret.shots == BURST) GameAudio::PlayAt(GameSound::TurretFire, turret.x);
        turret.toFire = --turret.shots > 0 ? BURST_GAP : REST;
    }
}

void StepBridge()
{
    const float left = g_BridgeX - BRIDGE_X;
    const float move = (std::min)(SPEED, left * 0.035f); // it slows down and stops
    g_BridgeX -= move;
    g_Scroll += move;
    for (int i = 0; i < TURRET_MAX; ++i)
        if (g_Turrets[i].active) g_Turrets[i].x -= move;
    if (left > 0.10f || !g_Shield) return;
    // they fire in turn; the one that is next glows, and when it falls the next one has to start over
    const bool ready = g_Turn >= 0 && g_Turrets[g_Turn].active && !g_Turrets[g_Turn].dead;
    if (ready)
    {
        Turret& turret = g_Turrets[g_Turn];
        if (--turret.toFire > 0) return;
        const float aim = AngleToShip(turret);
        for (int i = 0; i < FAN; ++i)
            Fire(turret, aim + FAN_ANGLE * (static_cast<float>(i) / static_cast<float>(FAN - 1) - 0.5f), FAN_SPEED);
        GameAudio::PlayAt(GameSound::TurretFire, turret.x);
        turret.toFire = REST;
    }
    for (int k = 1; k <= TURRET_MAX; ++k)
    {
        const int next = (g_Turn + k) % TURRET_MAX;
        if (!g_Turrets[next].active || g_Turrets[next].dead || !g_Turrets[next].bridge) continue;
        g_Turn = next;
        g_Turrets[next].toFire = TURN;
        break;
    }
}

void Win()
{
    g_Stage = Stage::Sinking;
    g_Time = 0;
    g_SinkSpeed = 0.0f;
    GameState::score += Balance::CRUISER_SCORE * GameState::GetScoreMultiplier();
    Mod::OnAbsorbBonus(Balance::CRUISER_ENERGY);
    // its last bullets are gone with it
    for (EnemyBullet& bullet : GameState::enemyBullets)
    {
        if (!bullet.active || bullet.owner != GameEnemy::OWNER_CRUISER) continue;
        bullet.active = false;
        GameEffect::SpawnCrystals(bullet.x, bullet.y, 1, 0.014f, GameEffect::TintOf(bullet.polarity), 0.0f, 3.1416f, 0.002f, 0.006f);
    }
    GameEffect::SpawnExplosion(g_BridgeX + CORE_DX, CORE_Y, 0.30f);
    GameAudio::PlayAt(GameSound::CruiserBreak, g_BridgeX);
    ScreenShake::Start(Shake::Heavy);
    TimeFlow::Blow(8);
}

void Break(Turret& turret)
{
    turret.hp = 0;
    turret.dead = true;
    GameEffect::SpawnExplosion(turret.x, turret.y, 0.15f);
    GameEffect::SpawnCut(turret.x, turret.y, 0.55f, 0.62f, turret.polarity);
    GameEffect::SpawnCrystals(turret.x, turret.y, 7, 0.024f, GameEffect::TintOf(turret.polarity), 1.5708f, 1.3f, 0.006f, 0.018f);
    GameAudio::PlayAt(GameSound::EliteExplosion, turret.x);
    ScreenShake::Start(Shake::Blow);
    TimeFlow::Blow(4);
    GameState::score += Balance::DECK_TURRET_SCORE * GameState::GetScoreMultiplier();
    Mod::OnAbsorbBonus(Balance::DECK_TURRET_ENERGY);
    if (!turret.bridge || !g_Shield || std::any_of(std::begin(g_Turrets), std::end(g_Turrets), [](const Turret& t) { return t.active && t.bridge && !t.dead; })) return;
    // the last one of the bridge: nothing holds the shield any more
    g_Shield = false;
    GameEffect::SpawnShieldBreak(g_BridgeX + CORE_DX, CORE_Y, CORE_RADIUS * 1.7f);
    GameAudio::PlayAt(GameSound::PlateBreak, g_BridgeX);
}

void Damage(int& hp, int points, bool beam)
{
    const float unit = static_cast<float>(Balance::HP_UNIT);
    Mod::NoteDamage(static_cast<float>(points) / unit);
    Mod::NoteDealt(static_cast<float>((std::min)(points, hp)) / unit, 0.0f, beam);
    hp -= points;
}

void StepSinking()
{
    // blasts run along the hull from the reactor to the bow
    if (g_Time % BLAST_GAP == 0 && g_Time / BLAST_GAP <= SINK_BLASTS)
    {
        const float t = static_cast<float>(g_Time / BLAST_GAP) / static_cast<float>(SINK_BLASTS);
        const float x = BlastX(g_Time / BLAST_GAP);
        GameEffect::SpawnExplosion(x, DeckY() - 0.03f + 0.08f * static_cast<float>(g_Time / BLAST_GAP % 2), 0.13f + 0.05f * t);
        ScreenShake::Start(Shake::Blow);
    }
    // ... then they climb the bridge, and the last one takes it
    const int climb = g_Time - (SINK_BLASTS + 1) * BLAST_GAP;
    if (climb >= 0 && climb < CLIMB_BLASTS * CLIMB_GAP && climb % CLIMB_GAP == 0)
    {
        const float up = static_cast<float>(climb / CLIMB_GAP);
        GameEffect::SpawnExplosion(g_BridgeX + 0.10f + 0.09f * static_cast<float>(climb / CLIMB_GAP % 2), -0.45f + 0.26f * up - g_Sink, 0.16f);
        GameAudio::PlayAt(GameSound::EliteExplosion, g_BridgeX);
        ScreenShake::Start(Shake::Tick);
    }
    if (climb == CLIMB_BLASTS * CLIMB_GAP)
    {
        const float y = 0.10f - g_Sink;
        GameEffect::SpawnExplosion(g_BridgeX + 0.14f, y, 0.42f);
        GameEffect::SpawnCrystals(g_BridgeX + 0.10f, y, 22, 0.030f, GameEffect::CrystalTint::Mixed, 3.1416f, 1.9f, 0.006f, 0.026f, 30, 60);
        GameAudio::PlayAt(GameSound::BossExplosion, g_BridgeX);
        ScreenShake::Start(Shake::Heavy);
    }
    if (g_Time > SINK_BLASTS * BLAST_GAP / 2) g_SinkSpeed += 0.00016f;
    if (g_Time >= SINK_STEPS) g_Stage = Stage::Leaving;
}
}

bool Cruiser::InWave(int wave)
{
    return wave == 4;
}

void Cruiser::Reset()
{
    g_Stage = Stage::None;
    for (Turret& turret : g_Turrets)
        turret = {};
    g_Time = g_ToNext = g_LessonSent = 0;
    g_Turn = -1;
    g_Scroll = g_PrevScroll = g_Rise = g_Sink = g_PrevSink = g_SinkSpeed = 0.0f;
    g_BridgeX = g_PrevBridgeX = 9.0f;
    g_Shield = false;
    g_CoreHp = g_CoreFlash = g_ShieldFlash = 0;
}

void Cruiser::Begin()
{
    Reset();
    g_Stage = Stage::Rise;
    g_NextColour = Rng::Next() % 2 == 0 ? Polarity::Red : Polarity::Blue;
    g_ToNext = 1000000; // (the first turrets come with the lesson)
}

void Cruiser::Lesson()
{
    if (g_Stage != Stage::Rise) return;
    g_Stage = Stage::Lesson;
    g_Time = 0;
    g_LessonSent = 0;
}

void Cruiser::Bridge()
{
    if (g_Stage != Stage::Rise) return;
    g_Stage = Stage::Bridge;
    g_Time = 0;
    g_BridgeX = g_PrevBridgeX = BRIDGE_START;
    g_Shield = true;
    g_CoreHp = g_CoreMax = Balance::CRUISER_CORE_HP * Balance::HP_UNIT;
    // (the picture has room for them: stumps of the deck make way)
    for (Turret& turret : g_Turrets)
        if (turret.active && turret.dead && turret.x < -0.5f) turret.active = false;
    Polarity colour = g_NextColour;
    for (int i = 0; i < BRIDGE_TURRETS; ++i)
    {
        if (Turret* turret = Add(g_BridgeX + BRIDGE_DX[i], BRIDGE_Y[i], colour, Balance::BRIDGE_TURRET_HP)) turret->bridge = true;
        colour = Other(colour);
    }
    GameAudio::Play(GameSound::CruiserHorn);
    ScreenShake::Start(Shake::Tick);
}

void Cruiser::Pass()
{
    if (g_Stage == Stage::None) return;
    g_Stage = Stage::Leaving;
}

void Cruiser::Update()
{
    if (g_Stage == Stage::None) return;
    ++g_Time;
    g_PrevScroll = g_Scroll;
    g_PrevSink = g_Sink;
    g_PrevBridgeX = g_BridgeX;
    if (g_CoreFlash > 0) --g_CoreFlash;
    if (g_ShieldFlash > 0) --g_ShieldFlash;
    g_Rise = (std::min)(1.0f, g_Rise + RISE_STEP);
    for (Turret& turret : g_Turrets)
        turret.prevX = turret.x;
    if (g_Stage == Stage::Rise || g_Stage == Stage::Lesson)
    {
        g_Scroll += SPEED;
        for (Turret& turret : g_Turrets)
            turret.x -= SPEED;
    }
    switch (g_Stage)
    {
    case Stage::Rise:
        if (--g_ToNext > 0) break;
        g_ToNext = DECK_GAP;
        if (Turrets() < DECK_MAX) SendTurret();
        break;
    case Stage::Lesson:
        if (g_LessonSent < 4 && g_Rise >= 1.0f && g_Time >= LESSON_AT[g_LessonSent])
        {
            SendTurret();
            ++g_LessonSent;
        }
        if (g_LessonSent < 4 || std::any_of(std::begin(g_Turrets), std::end(g_Turrets), [](const Turret& t) { return t.active && !t.dead && t.x > LESSON_DONE; })) break;
        g_Stage = Stage::Rise;
        g_ToNext = DECK_GAP / 2;
        break;
    case Stage::Bridge:
        StepBridge();
        if (g_Time >= BRIDGE_TIME) g_Stage = Stage::Leaving;
        break;
    case Stage::Sinking:
        StepSinking();
        break;
    default:
        g_SinkSpeed += 0.00030f;
        break;
    }
    if (g_Stage == Stage::Rise || g_Stage == Stage::Lesson || g_Stage == Stage::Bridge) StepTurrets();
    g_Sink += g_SinkSpeed;
    if (g_Sink > 2.0f) Reset();
}

bool Cruiser::Active()
{
    return g_Stage == Stage::Lesson || g_Stage == Stage::Bridge || g_Stage == Stage::Sinking;
}

bool Cruiser::Standing()
{
    return g_Stage == Stage::Rise;
}

float Cruiser::Floor()
{
    return g_Stage == Stage::None ? -9.0f : DeckY() + SHIP_GAP;
}

bool Cruiser::HitByShot(const Bullet& bullet)
{
    if (g_Stage != Stage::Rise && g_Stage != Stage::Lesson && g_Stage != Stage::Bridge) return false;
    for (Turret& turret : g_Turrets)
    {
        if (!turret.active || turret.dead || turret.x > 1.0f) continue;
        if (!Collision::CheckAABB(bullet.x, bullet.y, bullet.halfWidth, bullet.halfHeight, turret.x, turret.y, TURRET_W, TURRET_H)) continue;
        const bool counter = bullet.polarity != turret.polarity;
        turret.flash = 4;
        GameEffect::SpawnHit(bullet.x + bullet.halfWidth, bullet.y, false);
        if (counter) GameEffect::SpawnCrystals(bullet.x + bullet.halfWidth, bullet.y, 2, 0.022f, GameEffect::TintOf(bullet.polarity), 0.0f, 0.9f, 0.012f, 0.024f, 10, 16);
        Damage(turret.hp, Mod::PlayerShotDamage(counter ? Balance::COUNTER_MUL : 1.0f), false);
        if (turret.hp <= 0)
            Break(turret);
        else
            GameAudio::PlayEnemyHit(static_cast<int>(EnemyType::Turret), true, turret.x, bullet.polarity == Polarity::Red, counter);
        return true;
    }
    if (g_Stage != Stage::Bridge) return false;
    const float coreX = g_BridgeX + CORE_DX;
    if (coreX > 1.0f || !Collision::CheckAABB(bullet.x, bullet.y, bullet.halfWidth, bullet.halfHeight, coreX, CORE_Y, CORE_RADIUS, CORE_RADIUS / ASPECT))
    {
        if (bullet.x < g_BridgeX + 0.10f || bullet.y > 0.60f) return false;
        GameEffect::SpawnHit(bullet.x, bullet.y, false); // (the hull behind the turrets)
        return true;
    }
    GameEffect::SpawnHit(bullet.x + bullet.halfWidth, bullet.y, false);
    if (g_Shield)
    {
        g_ShieldFlash = 8;
        GameAudio::PlayAt(GameSound::BossArmor, coreX);
        return true;
    }
    g_CoreFlash = 4;
    Damage(g_CoreHp, Mod::PlayerShotDamage(1.0f), false);
    if (g_CoreHp <= 0)
        Win();
    else
        GameAudio::PlayEnemyHit(static_cast<int>(EnemyType::Heavy), true, coreX, bullet.polarity == Polarity::Red, false);
    return true;
}

void Cruiser::HitByBeam(float left, float right, float top, float bottom)
{
    if (g_Stage != Stage::Rise && g_Stage != Stage::Lesson && g_Stage != Stage::Bridge) return;
    const bool shield = g_Shield;
    for (Turret& turret : g_Turrets)
    {
        if (!turret.active || turret.dead || turret.x > 1.0f || right < turret.x - TURRET_W || left > turret.x + TURRET_W) continue;
        if (top < turret.y - TURRET_H || bottom > turret.y + TURRET_H) continue;
        turret.flash = 4;
        Damage(turret.hp, turret.maxHp / 3 + 1, true);
        if (turret.hp <= 0) Break(turret);
    }
    const float coreX = g_BridgeX + CORE_DX;
    if (g_Stage != Stage::Bridge || shield || coreX > 1.0f || right < coreX || top < CORE_Y - CORE_RADIUS / ASPECT || bottom > CORE_Y + CORE_RADIUS / ASPECT) return;
    g_CoreFlash = 4;
    Damage(g_CoreHp, g_CoreMax / 4 + 1, true);
    if (g_CoreHp <= 0) Win();
}

void Cruiser::StopBullets()
{
    if (g_Stage == Stage::None || g_Rise < 1.0f || g_Sink > 0.0f) return;
    for (EnemyBullet& bullet : GameState::enemyBullets)
    {
        if (!bullet.active || bullet.y > DECK_Y - 0.015f || std::fabs(bullet.x) > 1.0f) continue;
        bullet.active = false;
        GameEffect::SpawnHit(bullet.x, DECK_Y, false);
    }
}

bool Cruiser::NextTarget(float& x, float& y)
{
    if (g_Stage != Stage::Rise && g_Stage != Stage::Lesson && g_Stage != Stage::Bridge) return false;
    const Turret* best = nullptr;
    for (const Turret& turret : g_Turrets)
    {
        if (!turret.active || turret.dead || turret.x > 1.0f || turret.x < GameState::player.x + 0.10f) continue;
        if (best == nullptr || std::fabs(turret.y - GameState::player.y) < std::fabs(best->y - GameState::player.y)) best = &turret;
    }
    if (best != nullptr)
    {
        x = best->x;
        y = (std::max)(best->y, Floor());
        return true;
    }
    if (g_Stage != Stage::Bridge || g_Shield) return false;
    x = g_BridgeX + CORE_DX;
    y = CORE_Y;
    return true;
}

int Cruiser::Turrets()
{
    return static_cast<int>(std::count_if(std::begin(g_Turrets), std::end(g_Turrets), [](const Turret& t) { return t.active && !t.dead; }));
}
