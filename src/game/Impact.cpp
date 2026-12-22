#include "game/Impact.h"
#include "core/GameAudio.h"
#include "core/PostFx.h"
#include "game/Combat.h"
#include "game/EnemyArt.h"
#include "game/GameEffect.h"
#include "game/GameState.h"
#include "game/ScreenShake.h"
#include "rogue/Modules.h"

#include <algorithm>

namespace
{
constexpr int CHAIN_WINDOW = 70;    // steps in which the next kill has to follow
constexpr int LIGHT_STOP_WAIT = 14; // a swarm that goes down at once stops the world once, not once per ship

struct Weight
{
    float explosion;     // size of the explosion
    float cut;           // length of the cut of light through the ship
    int hitStop;         // frames
    int shakeFrames;     //
    float shakeStrength; //
};

Weight WeightOf(const Enemy& enemy)
{
    Weight w{0.09f, 0.34f, 2, 5, 0.0035f};
    switch (enemy.type)
    {
    case EnemyType::Charger:
        w = {0.12f, 0.42f, 3, 6, 0.0050f};
        break;
    case EnemyType::Sniper:
        w = {0.15f, 0.62f, 5, 12, 0.0100f};
        break;
    case EnemyType::Heavy:
    case EnemyType::Turret:
        w = {0.19f, 0.70f, 6, 14, 0.0125f};
        break;
    case EnemyType::Rival:
        w = {0.24f, 1.10f, 12, 22, 0.0200f};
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
int g_LightWait = 0;
int g_SinceKill = 1000;
}

void Impact::Reset()
{
    g_Chain = 0;
    g_ChainTimer = 0;
    g_LightWait = 0;
    g_SinceKill = 1000;
}

void Impact::Update()
{
    if (g_ChainTimer > 0 && --g_ChainTimer == 0) g_Chain = 0;
    if (g_LightWait > 0) --g_LightWait;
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
    if (heavy || g_LightWait <= 0)
    {
        GameState::hitStop = (std::max)(GameState::hitStop, w.hitStop);
        g_LightWait = LIGHT_STOP_WAIT;
    }
}

void Impact::BeamFired()
{
    GameState::hitStop = (std::max)(GameState::hitStop, 4);
    ScreenShake::Start(20, 0.0140f);
    PostFx::Kick(0.006f);
}

void Impact::WaveWon()
{
    if (g_SinceKill > 3 || GameState::playerHp <= 0) return;
    Mod::SlowMotion(34, 0.25f);
}
