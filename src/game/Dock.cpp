#include "game/Dock.h"

#include "core/Collision.h"
#include "core/GameAudio.h"
#include "game/DockInternal.h"
#include "game/GameEffect.h"
#include "game/GameState.h"
#include "game/ScreenShake.h"
#include "game/TimeFlow.h"
#include "rogue/Balance.h"
#include "rogue/Modules.h"

#include <algorithm>
#include <iterator>

namespace DockInternal
{
Stage g_Stage = Stage::None;
Field g_Fields[FIELD_MAX];
Taken g_Taken;
int g_Time = 0;
float g_In = 0.0f;
float g_Scroll = 0.0f, g_PrevScroll = 0.0f;
float g_DoorX = 9.0f, g_PrevDoorX = 9.0f;
float g_Gap = 0.0f;
int g_ToField = 0;
Polarity g_Next = Polarity::Red;
int g_LockHp = 0, g_LockFlash = 0;
int g_Held = 0;

const Field* NextField()
{
    const Field* next = nullptr;
    for (const Field& field : g_Fields)
        if (field.active && (next == nullptr || field.x < next->x)) next = &field;
    return next;
}
}

namespace
{
using namespace DockInternal;

constexpr float FADE_IN = 1.0f / 30.0f;
constexpr float SPEED = 0.0060f; // of the tunnel, x units a step
constexpr float FIELD_SPEED = 0.0160f;
constexpr float FIELD_START = 1.12f;
constexpr float TOUCH = 0.085f;                                // a field of the right colour runs into the ship at this distance ...
constexpr float HOLD = 0.100f;                                 // ... and one of the other colour stops here
constexpr int LESSON_AT[Dock::LESSON_FIELDS] = {60, 106, 146}; // steps in which nothing holds the ship
constexpr float DOOR_START = 1.40f, DOOR_STOPPED = 0.012f;
constexpr int DOOR_GAP = 120; // steps between two fields of the door
constexpr int BEAM_TICKS = 3; // of the beam that break the lock
constexpr int LOCK_MAX = Balance::DOCK_LOCK_HP * Balance::HP_UNIT;
constexpr int OPEN_DELAY = 8, OPEN_STEPS = 42;
constexpr float RUSH = 0.00055f, RUSH_MAX = 0.034f; // the ship flies out faster and faster
constexpr float OUT_X = -0.90f, GONE_X = -1.50f;    // the door has passed the ship, has left the screen

int g_Sent = 0;
float g_Rush = 0.0f;

static_assert(DOOR_GAP > CHARGE, "the door charges for one field at a time");

Polarity Other(Polarity p)
{
    return p == Polarity::Red ? Polarity::Blue : Polarity::Red;
}

void Send(float x, Polarity colour)
{
    for (Field& field : g_Fields)
    {
        if (field.active) continue;
        field = {true, x, x, colour};
        return;
    }
}

void Take(Field& field)
{
    field.active = false;
    g_Taken = {SWEEP, field.x, field.colour};
    GameAudio::PlayAt(GameSound::TideTake, GameState::player.x);
    Mod::OnAbsorbBonus(Balance::FIELD_ENERGY);
}

// a field goes out: nobody has taken it
void PutOut(Field& field)
{
    field.active = false;
    for (float y = -ROW_TOP; y <= ROW_TOP; y += ROW_STEP * 2.0f)
        GameEffect::SpawnCrystals(field.x, y, 1, 0.014f, GameEffect::TintOf(field.colour), 0.0f, 3.1416f, 0.002f, 0.006f);
}

// the fields fly to the ship; true while one of them holds it (then the others wait too)
bool StepFields()
{
    Field* next = const_cast<Field*>(NextField());
    if (next == nullptr) return false;
    const Player& ship = GameState::player;
    const bool alive = GameState::playerHp > 0;
    const bool wrong = alive && next->colour != ship.polarity;
    if (wrong && next->x - FIELD_SPEED <= ship.x + HOLD)
    {
        next->x = (std::min)(next->x, (std::max)(next->x - FIELD_SPEED, ship.x + HOLD));
        if (g_Held == 0) GameAudio::PlayAt(GameSound::FieldHold, ship.x);
        if (++g_Held >= Dock::HOLD_MAX) PutOut(*next);
        return next->active;
    }
    for (Field& field : g_Fields)
        if (field.active) field.x -= FIELD_SPEED;
    if (alive && !wrong && next->x <= ship.x + TOUCH) Take(*next);
    if (next->x < -1.2f) next->active = false;
    return false;
}

void Open(bool broken)
{
    g_Stage = Stage::Opening;
    g_Time = 0;
    g_Rush = 0.0f;
    g_LockHp = 0;
    for (Field& field : g_Fields)
        if (field.active) PutOut(field);
    GameAudio::PlayAt(GameSound::DockOpen, g_DoorX);
    if (!broken) return;
    GameEffect::SpawnExplosion(g_DoorX, 0.0f, 0.26f);
    GameEffect::SpawnCrystals(g_DoorX, 0.0f, 14, 0.024f, GameEffect::CrystalTint::Mixed, 3.1416f, 1.3f, 0.008f, 0.024f, 20, 40);
    GameAudio::PlayAt(GameSound::EliteExplosion, g_DoorX);
    ScreenShake::Start(Shake::Heavy);
    TimeFlow::Blow(7);
    GameState::score += Balance::DOCK_SCORE * GameState::GetScoreMultiplier();
}

void Damage(int points, bool beam)
{
    const float unit = static_cast<float>(Balance::HP_UNIT);
    Mod::NoteDamage(static_cast<float>(points) / unit);
    Mod::NoteDealt(static_cast<float>((std::min)(points, g_LockHp)) / unit, 0.0f, beam);
    g_LockHp -= points;
    g_LockFlash = 4;
    if (g_LockHp <= 0) Open(true);
}

void StepDoor(bool held)
{
    const float left = g_DoorX - DOOR_X;
    if (left > DOOR_STOPPED)
    {
        const float move = (std::min)(SPEED * 1.5f, left * 0.05f); // it slows down and stops
        g_DoorX -= move;
        g_Scroll += move;
        if (left - move <= DOOR_STOPPED) ScreenShake::Start(Shake::Tick);
        return;
    }
    if (g_Time >= Dock::DOOR_TIME)
    {
        Open(false);
        return;
    }
    if (held) return;
    if (g_ToField == CHARGE) g_Next = Other(g_Next);
    if (--g_ToField > 0) return;
    Send(g_DoorX, g_Next);
    g_ToField = DOOR_GAP;
}

void StepOpening()
{
    g_Gap = std::clamp(static_cast<float>(g_Time - OPEN_DELAY) / static_cast<float>(OPEN_STEPS), 0.0f, 1.0f);
    if (g_Time < OPEN_DELAY + OPEN_STEPS / 2) return;
    g_Rush = (std::min)(RUSH_MAX, g_Rush + RUSH);
    g_DoorX -= g_Rush;
    g_Scroll += g_Rush;
    if (g_DoorX < OUT_X) g_Stage = Stage::Leaving;
    if (g_DoorX < GONE_X) Dock::Reset();
}
}

bool Dock::InWave(int wave)
{
    return wave == 1;
}

void Dock::Reset()
{
    g_Stage = Stage::None;
    for (Field& field : g_Fields)
        field.active = false;
    g_Taken.left = 0;
    g_Time = g_ToField = g_LockHp = g_LockFlash = g_Held = g_Sent = 0;
    g_In = g_Scroll = g_PrevScroll = g_Gap = g_Rush = 0.0f;
    g_DoorX = g_PrevDoorX = 9.0f;
}

void Dock::Begin()
{
    Reset();
    g_Stage = Stage::Lesson;
}

void Dock::Door()
{
    if (g_Stage != Stage::Flight) return;
    g_Stage = Stage::Door;
    g_Time = 0;
    g_DoorX = g_PrevDoorX = DOOR_START;
    g_LockHp = LOCK_MAX;
    g_ToField = CHARGE + 4;
    g_Next = GameState::player.polarity; // (the first field has the other colour)
    GameAudio::Play(GameSound::DockDoor);
}

void Dock::Update()
{
    if (g_Taken.left > 0 && --g_Taken.left == 0) GameEffect::SpawnAbsorb(GameState::player.x, GameState::player.y, 0.17f, g_Taken.colour);
    if (g_Stage == Stage::None) return;
    g_In = (std::min)(1.0f, g_In + FADE_IN);
    g_PrevScroll = g_Scroll;
    g_PrevDoorX = g_DoorX;
    if (g_LockFlash > 0) --g_LockFlash;
    for (Field& field : g_Fields)
        field.prevX = field.x;
    const bool held = StepFields();
    if (!held) g_Held = 0;
    if (!held || g_Stage == Stage::Door) ++g_Time;
    switch (g_Stage)
    {
    case Stage::Lesson:
        if (held) break; // everything waits for the ship
        g_Scroll += SPEED;
        if (g_Sent < LESSON_FIELDS)
        {
            if (g_Time < LESSON_AT[g_Sent]) break;
            g_Next = g_Sent == 0 ? GameState::player.polarity : Other(g_Next);
            Send(FIELD_START, g_Next);
            ++g_Sent;
        }
        else if (NextField() == nullptr)
            g_Stage = Stage::Flight;
        break;
    case Stage::Flight:
        g_Scroll += SPEED;
        break;
    case Stage::Door:
        StepDoor(held);
        break;
    default:
        StepOpening();
        break;
    }
}

bool Dock::Active()
{
    return g_Stage == Stage::Lesson || g_Stage == Stage::Door || g_Stage == Stage::Opening;
}

bool Dock::Standing()
{
    return g_Stage == Stage::Flight;
}

float Dock::Wall()
{
    float wall = 9.0f;
    const Field* next = NextField();
    if (next != nullptr && next->colour != GameState::player.polarity) wall = next->x - HOLD;
    if (g_Stage == Stage::Door || (g_Stage == Stage::Opening && g_Gap < 0.6f)) wall = (std::min)(wall, g_DoorX - 0.12f);
    return wall;
}

int Dock::HeldSteps()
{
    return g_Held;
}

bool Dock::AtDoor()
{
    return g_Stage == Stage::Door && g_DoorX - DOOR_X <= DOOR_STOPPED;
}

bool Dock::HitByShot(const Bullet& bullet)
{
    if (g_Stage != Stage::Door || bullet.x + bullet.halfWidth < g_DoorX - LOCK_W || bullet.x > 1.0f) return false;
    const bool lock = Collision::CheckAABB(bullet.x, bullet.y, bullet.halfWidth, bullet.halfHeight, g_DoorX, 0.0f, LOCK_W, LOCK_H);
    if (!lock && bullet.x < g_DoorX) return false;
    GameEffect::SpawnHit(bullet.x, bullet.y, false);
    if (!lock || !AtDoor()) return true; // the leaves of the door
    GameAudio::PlayEnemyHit(static_cast<int>(EnemyType::Heavy), true, g_DoorX, bullet.polarity == Polarity::Red, false);
    Damage(Mod::PlayerShotDamage(1.0f), false);
    return true;
}

void Dock::HitByBeam(float left, float right, float top, float bottom)
{
    if (AtDoor() && right > g_DoorX && left < g_DoorX && top > -LOCK_H && bottom < LOCK_H) Damage(LOCK_MAX / BEAM_TICKS + 1, true);
}

bool Dock::NextTarget(float& x, float& y)
{
    if (!AtDoor()) return false;
    x = g_DoorX;
    y = 0.0f;
    return true;
}

bool Dock::Answer(Polarity& colour)
{
    const Field* next = NextField();
    if (next == nullptr || next->x > GameState::player.x + 0.90f) return false;
    colour = next->colour;
    return true;
}
