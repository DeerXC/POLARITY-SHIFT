// Wave 5: the crack that divides the space of the duel (Rift.h).
#include "game/Rift.h"
#include "game/RiftInternal.h"

#include "core/GameAudio.h"
#include "game/GameEffect.h"
#include "game/GameState.h"
#include "game/GameVfx.h"
#include "game/ScreenShake.h"
#include "rogue/Balance.h"

#include <algorithm>
#include <cmath>

namespace RiftInternal
{
Stage g_Stage = Stage::None;
int g_Time = 0;
float g_Angle = 0.0f, g_PrevAngle = 0.0f;
int g_Rest = 0;
float g_Speed = 0.0f;
Touch g_Touches[TOUCH_MAX];
int g_Flash = 0;

void ToCrack(float angle, float x, float y, float& along, float& away)
{
    const float dx = x - PIVOT_X, dy = y * GameVfx::ASPECT;
    along = dx * std::cos(angle) + dy * std::sin(angle);
    away = -dx * std::sin(angle) + dy * std::cos(angle);
}
}

namespace
{
using namespace RiftInternal;

constexpr float HALF_TURN = 3.14159265f;
constexpr float TILT = 0.245f;             // at rest it is not level: the ship and a rival at the same height can be in different halves
constexpr int WAIT = 12;                   // steps of the wave before the sky cracks
constexpr int TURN = 200;                  // steps of a turn
constexpr int REST_FIRST = 60 * 7;         // between two turns: both rivals are fresh ...
constexpr int REST_HURT = 60 * 3;          // ... one of them has lost half of its life
constexpr float SPIN = HALF_TURN / 330.0f; // one rival is left: this much in every step ...
constexpr float SPIN_UP = SPIN / 60.0f;    // ... after a second
constexpr float EDGE = 0.030f;             // a rival this close to the crack keeps its colour (it would flicker)

float g_From = 0.0f, g_To = 0.0f; // the turn that is running, or the next one
int g_Turned = 0;                 // steps of it
bool g_TiltUp = true;
int g_Rivals = 0;
bool g_Met = false; // both rivals have been there

float Ease(float t)
{
    t = (std::clamp)(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

void PlanTurn()
{
    // over by half a turn, and the tilt goes the other way
    g_From = g_Angle;
    g_TiltUp = !g_TiltUp;
    g_To = g_From + HALF_TURN + (g_TiltUp ? 2.0f : -2.0f) * TILT;
    g_Turned = 0;
}

float AngleAhead(int steps)
{
    if (g_Speed > 0.0f) return g_Angle + g_Speed * static_cast<float>(steps);
    const int turned = g_Rest > 0 ? steps - g_Rest : g_Turned + steps;
    return turned <= 0 ? g_Angle : g_From + (g_To - g_From) * Ease(static_cast<float>(turned) / TURN);
}

int Rivals(bool& hurt)
{
    int n = 0;
    for (const Enemy& enemy : GameState::enemies)
    {
        if (!enemy.active || enemy.type != EnemyType::Rival) continue;
        ++n;
        if (enemy.hp * 2 <= enemy.maxHp) hurt = true;
    }
    return n;
}

void Turn(bool hurt)
{
    if (g_Met && g_Rivals == 1) // the last one: no rest
    {
        g_Speed = (std::min)(SPIN, g_Speed + SPIN_UP);
        g_Angle += g_Speed;
        g_Rest = 0;
        return;
    }
    if (g_Rest > 0)
    {
        if (hurt && g_Rest > REST_HURT) g_Rest = REST_HURT;
        if (--g_Rest == 0) GameAudio::Play(GameSound::RiftTurn);
        return;
    }
    ++g_Turned;
    g_Angle = g_From + (g_To - g_From) * Ease(static_cast<float>(g_Turned) / TURN);
    if (g_Turned < TURN) return;
    PlanTurn();
    g_Rest = hurt ? REST_HURT : REST_FIRST;
}

// what is left of the duel breaks
void BreakBullets()
{
    int shown = 0;
    for (EnemyBullet& bullet : GameState::enemyBullets)
    {
        if (!bullet.active) continue;
        bullet.active = false;
        if (++shown <= 20)
            GameEffect::SpawnCrystals(bullet.x, bullet.y, 2, 0.016f, bullet.neutral ? GameEffect::CrystalTint::Mixed : GameEffect::TintOf(bullet.polarity), bullet.angle, 1.2f,
                                      0.003f, 0.010f);
    }
}

void AddTouch(float x, float y)
{
    float along = 0.0f, away = 0.0f;
    ToCrack(g_Angle, x, y, along, away);
    Touch* oldest = &g_Touches[0];
    for (Touch& touch : g_Touches)
        if (touch.left < oldest->left) oldest = &touch;
    *oldest = Touch{TOUCH_LIFE, along};
}
}

bool Rift::InWave(int wave)
{
    return wave == Balance::WAVE_COUNT;
}

void Rift::Reset()
{
    g_Stage = Stage::None;
    g_Time = 0;
    g_Speed = 0.0f;
    g_Flash = 0;
    g_Rivals = 0;
    g_Met = false;
    for (Touch& touch : g_Touches)
        touch.left = 0;
}

void Rift::Begin()
{
    Reset();
    g_Stage = Stage::Waiting;
    g_TiltUp = true;
    g_Angle = g_PrevAngle = TILT;
    PlanTurn();
    g_Rest = REST_FIRST;
}

void Rift::Update()
{
    if (g_Stage == Stage::None) return;
    g_PrevAngle = g_Angle;
    ++g_Time;
    if (g_Flash > 0) --g_Flash;
    for (Touch& touch : g_Touches)
        if (touch.left > 0) --touch.left;

    const auto go = [](Stage stage)
    {
        g_Stage = stage;
        g_Time = 0;
    };
    switch (g_Stage)
    {
    case Stage::Waiting:
        if (g_Time < WAIT) break;
        go(Stage::Opening);
        GameAudio::Play(GameSound::RiftOpen);
        break;
    case Stage::Opening:
        if (g_Time < OPENING) break;
        go(Stage::Duel);
        ScreenShake::Start(Shake::Tick);
        break;
    case Stage::Duel:
    {
        bool hurt = false;
        const int before = g_Rivals;
        g_Rivals = Rivals(hurt);
        if (g_Rivals < before) g_Flash = 30;
        if (g_Rivals >= 2) g_Met = true;
        if (before > 0 && g_Rivals == 0) // the duel is won
        {
            BreakBullets();
            GameAudio::Play(GameSound::RiftClose);
            go(Stage::Closing);
            break;
        }
        if (g_Rivals > 0) Turn(hurt);
        break;
    }
    case Stage::Closing:
        if (g_Time >= CLOSING) Reset();
        break;
    default:
        break;
    }
}

void Rift::Paint()
{
    if (!Active()) return;
    for (EnemyBullet& bullet : GameState::enemyBullets)
    {
        if (!bullet.active || bullet.neutral) continue;
        const Polarity colour = ColourAt(bullet.x, bullet.y);
        if (bullet.polarity == colour) continue;
        bullet.polarity = colour;
        AddTouch(bullet.x, bullet.y);
    }
    for (Enemy& enemy : GameState::enemies)
    {
        if (!enemy.active || enemy.type != EnemyType::Rival) continue;
        float along = 0.0f, away = 0.0f;
        ToCrack(g_Angle, enemy.x, enemy.y, along, away);
        const Polarity colour = away > 0.0f ? Polarity::Red : Polarity::Blue;
        if (enemy.polarity == colour || std::fabs(away) < EDGE) continue;
        enemy.polarity = colour;
        enemy.polaritySwitchTimer = 18; // (the ring of a switch, like a rival that switches by itself)
    }
}

bool Rift::Active()
{
    return g_Stage == Stage::Duel;
}

Polarity Rift::ColourAt(float x, float y, int ahead)
{
    float along = 0.0f, away = 0.0f;
    ToCrack(ahead > 0 ? AngleAhead(ahead) : g_Angle, x, y, along, away);
    return away > 0.0f ? Polarity::Red : Polarity::Blue;
}

bool Rift::Crossing(int& steps, Polarity& colour)
{
    if (!Active() || (g_Rest > SEEN && g_Speed <= 0.0f)) return false;
    const Player& player = GameState::player;
    const Polarity now = ColourAt(player.x, player.y);
    for (steps = 1; steps <= SEEN; ++steps)
    {
        colour = ColourAt(player.x, player.y, steps);
        if (colour != now) return true;
    }
    return false;
}

float Rift::Look()
{
    switch (g_Stage)
    {
    case Stage::Opening:
        return Ease(static_cast<float>(g_Time) / OPENING);
    case Stage::Duel:
        return 1.0f;
    case Stage::Closing:
        return 1.0f - Ease(static_cast<float>(g_Time) / CLOSING);
    default:
        return 0.0f;
    }
}
