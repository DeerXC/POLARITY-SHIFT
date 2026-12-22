#include "game/Impact.h"
#include "core/GameAudio.h"
#include "core/PostFx.h"
#include "game/Combat.h"
#include "game/EnemyArt.h"
#include "game/GameEffect.h"
#include "game/GameState.h"
#include "game/ScreenShake.h"
#include "game/TimeFlow.h"

namespace
{
constexpr int CHAIN_WINDOW = 70; // steps in which the next kill has to follow

struct Weight
{
    float explosion;     // size of the explosion
    float cut;           // length of the cut of light through the ship
    int hitStop;         // frames: 0 for the small ships, they fall too often to stop the world
    int shakeFrames;     //
    float shakeStrength; //
};

Weight WeightOf(const Enemy& enemy)
{
    Weight w{0.09f, 0.34f, 0, 5, 0.0030f};
    switch (enemy.type)
    {
    case EnemyType::Charger:
        w = {0.12f, 0.42f, 0, 6, 0.0045f};
        break;
    case EnemyType::Sniper:
        w = {0.15f, 0.62f, 4, 14, 0.0100f};
        break;
    case EnemyType::Heavy:
    case EnemyType::Turret:
        w = {0.19f, 0.70f, 5, 16, 0.0125f};
        break;
    case EnemyType::Rival:
        w = {0.24f, 1.10f, 10, 26, 0.0200f};
        break;
    default:
        break;
    }
    if (enemy.elite)
    {
        w.explosion *= 1.15f;
        w.cut *= 1.25f;
        w.hitStop += 3;
        w.shakeStrength *= 1.25f;
    }
    return w;
}

int g_Chain = 0;
int g_ChainTimer = 0;
int g_SinceKill = 1000;
}

void Impact::Reset()
{
    g_Chain = 0;
    g_ChainTimer = 0;
    g_SinceKill = 1000;
}

void Impact::Update()
{
    if (g_ChainTimer > 0 && --g_ChainTimer == 0) g_Chain = 0;
    if (g_SinceKill < 1000) ++g_SinceKill;
}

int Impact::KillChain()
{
    return g_Chain;
}

void Impact::Kill(const Enemy& enemy)
{
    const Weight w = WeightOf(enemy);
    const bool heavy = Combat::UsesHeavyEnemyAudio(enemy.type);

    ++g_Chain;
    g_ChainTimer = CHAIN_WINDOW;
    g_SinceKill = 0;

    GameEffect::SpawnExplosion(enemy.x, enemy.y, w.explosion);
    // the cuts of a chain cross each other: down, up, down ...
    GameEffect::SpawnCut(enemy.x, enemy.y, w.cut, (g_Chain & 1) != 0 ? -0.62f : 0.62f, enemy.polarity);
    EnemyArt::OnDeath(enemy);

    GameAudio::PlayAt(heavy ? GameSound::EliteExplosion : GameSound::EnemyExplosion, enemy.x);
    if (g_Chain >= 2) GameAudio::PlayKillChain(g_Chain - 2, enemy.x); // every kill of a chain is a note higher

    ScreenShake::Start(w.shakeFrames, w.shakeStrength);
    TimeFlow::Blow(w.hitStop, w.hitStop * 2 + 4);
}

void Impact::BeamFired()
{
    TimeFlow::Blow(3, 8);
    ScreenShake::Start(20, 0.0140f);
    PostFx::Kick(0.006f);
}

void Impact::WaveWon()
{
    if (g_SinceKill > 3 || GameState::playerHp <= 0) return;
    TimeFlow::Slow(0.22f, 16, 34);
}
