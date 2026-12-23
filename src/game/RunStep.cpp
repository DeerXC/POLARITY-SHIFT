#include "game/RunStep.h"

#include "boss/GameBoss.h"
#include "core/DebugOptions.h"
#include "core/GameAudio.h"
#include "core/GameInput.h"
#include "core/GameTimer.h"
#include "game/Combat.h"
#include "game/Cruiser.h"
#include "game/EnemyArt.h"
#include "game/GameBackground.h"
#include "game/GameEffect.h"
#include "game/GameEnemy.h"
#include "game/GamePlayer.h"
#include "game/GamePlayerBullet.h"
#include "game/GameSpecialShot.h"
#include "game/GameState.h"
#include "game/GameWave.h"
#include "game/Impact.h"
#include "game/Rift.h"
#include "game/ScreenShake.h"
#include "game/TimeFlow.h"
#include "game/Wrecks.h"
#include "rogue/Modules.h"

#include <algorithm>

namespace
{
int g_LastBossPhase = 1;
bool g_BossDown = false;
bool g_BerserkMusic = false;

void CountDown(int& timer)
{
    if (timer > 0) --timer;
}

void UpdateTimers()
{
    CountDown(GameState::playerInvincibleTimer);
    if (DebugOptions::GodMode()) GameState::playerInvincibleTimer = 2;
    CountDown(GameState::energyFlashTimer);
    CountDown(GameState::comboRankEffectTimer);
}

void UpdatePlayer()
{
    GamePlayer::SetHold(GameBoss::IsArriving()); // (the WARNING: a short cut scene, the ship waits at its place)
    GamePlayer::Update(GameState::player, GameState::shotCoolTime);
    Mod::AfterPlayerUpdate();
    GamePlayerBullet::Update();
    if (!GamePlayer::IsHeld() && GameSpecialShot::TryActivate(GameState::player, GameState::energy, Mod::EnergyMax()))
    {
        Mod::OnSpecialActivated();
        Impact::BeamFired();
    }
}

void StartBoss()
{
    for (const GameSound music : {GameSound::StageBgm, GameSound::BossBgm, GameSound::BossBerserkBgm, GameSound::GameOverBgm, GameSound::ClearBgm})
        GameAudio::Stop(music);
    GameAudio::PlayLoop(GameSound::BossBgm);
    GameBoss::Start();
    Mod::LogEvent("boss_start", "");
}

void UpdateWave()
{
    GameWave::Update(GameState::enemies, GameState::ENEMY_MAX);
    Mod::UpdateWaveEvents();
    if (GameWave::IsAllFinished() && !GameBoss::IsActive()) StartBoss();
    GameEnemy::Update(GameState::enemies, GameState::ENEMY_MAX, GameState::enemyBullets, GameState::ENEMY_BULLET_MAX, GameState::player);
    Rift::Paint();
}

// what the boss asks for: hit stop, shakes, energy for its bullets, the music of the berserk phase
void ServeBoss()
{
    TimeFlow::Blow(GameBoss::ConsumeHitStop());

    ScreenShake::Start(GameBoss::ConsumeShake());

    GameState::energy = std::min(GameState::energy + GameBoss::ConsumeEnergyReward(), Mod::EnergyMax());

    const bool berserk = GameBoss::IsBerserk();
    if (berserk && !g_BerserkMusic)
    {
        GameAudio::Stop(GameSound::BossBgm);
        GameAudio::PlayLoop(GameSound::BossBerserkBgm);
    }
    g_BerserkMusic = berserk;
}

void CheckBossHitsPlayer()
{
    const bool invincible = GameState::playerInvincibleTimer > 0; // (the piercing beam does not protect the ship)
    switch (GameBoss::CheckPlayerCollision(GameState::player, invincible))
    {
    case BossBulletHitResult::Absorbed:
        GameEffect::SpawnAbsorb(GameState::player.x, GameState::player.y, 0.095f, GameState::player.polarity);
        GameAudio::PlayAbsorb(GameState::player.polarity == Polarity::Red);
        Mod::OnAbsorb(GameState::ENERGY_PER_ABSORB_BOSS);
        Mod::FlushBossAbsorbBonus();
        break;
    case BossBulletHitResult::Damaged:
        Combat::HurtPlayer(GameBoss::GetLastHitDamage(), GameBoss::GetLastHitSource());
        break;
    default:
        break;
    }
}

void CheckCollisions()
{
    Wrecks::Collide();
    Cruiser::StopBullets();
    Combat::CheckBulletEnemyCollision();
    GameBoss::CheckPlayerBullets(GamePlayerBullet::GetBullets(), GamePlayerBullet::GetBulletCount()); // (its score is paid while its bar goes down: Mod::UpdateBossScore)
    if (GameState::playerHp > 0) CheckBossHitsPlayer();
    Combat::CheckPlayerEnemyCollision();
    Combat::CheckPlayerEnemyBulletCollision();
}

// after the last hit: the ship may fly on, but there is nothing left to shoot at
void UpdateAfterBattle()
{
    GamePlayer::Coast(GameState::player);
    GamePlayerBullet::Update();
}

// A new phase shakes the screen. With the last hit the music is cut off and the world goes on slowly, until the hull begins to come apart (the fight is decided: this is the one
// place in it where time is slow).
void FollowBoss()
{
    const int phase = GameBoss::GetPhase();
    if (GameBoss::IsBattleStarted() && phase > g_LastBossPhase)
    {
        ScreenShake::Start(Shake::Heavy);
        g_LastBossPhase = phase;
    }
    if (GameBoss::IsDefeated() && !g_BossDown)
    {
        g_BossDown = true;
        GameAudio::Stop(GameSound::BossBgm);
        GameAudio::Stop(GameSound::BossBerserkBgm);
        GameSpecialShot::End();
        TimeFlow::Slow(0.40f, 46, 30);
    }
}
}

void RunStep::Reset(Polarity startPolarity)
{
    GamePlayer::Initialize(GameState::player);
    GameState::player.polarity = startPolarity;
    GamePlayerBullet::Initialize();
    GameSpecialShot::Initialize();
    GameEffect::Initialize();
    GameEnemy::Initialize(GameState::enemies, GameState::ENEMY_MAX, GameState::enemyBullets, GameState::ENEMY_BULLET_MAX);
    GameWave::Initialize();
    GameBoss::Initialize();
    GameState::ResetRun();
    ScreenShake::Reset();
    Impact::Reset();
    TimeFlow::Reset();
    Mod::Reset();
    g_LastBossPhase = 1;
    g_BossDown = false;
    g_BerserkMusic = false;
}

RunStep::Outcome RunStep::Advance()
{
    ScreenShake::Update(); // (in the time of the screen: a hit stop shakes)
    // sparks, debris and flashes run in the time of the screen: they fly on while a hit stop holds the world
    GameEffect::Update();
    EnemyArt::UpdateParticles();
    // roguelite: the module pick screen slows the world down (about 0.4 s) until it stands still, and speeds it up again after the pick
    if (Mod::ChoiceOpen()) Mod::UpdateChoice();
    if (!TimeFlow::Step(Mod::MenuSpeed()))
    {
        if (Mod::ChoiceOpen())
            GameBackground::Update(); // (behind the cards the stars go on)
        else
            GameInput::KeepTriggers();
        return Outcome::Held;
    }
    // this update step moves the world: remember the positions it starts from, the drawing blends from there (see GameTimer::Blend)
    GamePlayer::BeginStep(GameState::player);
    GamePlayerBullet::BeginStep();
    GameEnemy::BeginStep(GameState::enemies, GameState::ENEMY_MAX, GameState::enemyBullets, GameState::ENEMY_BULLET_MAX);
    Mod::Tick();

    GameBackground::Update();
    if (!Mod::ChoiceOpen()) GameTimer::SetBackgroundAdvanced(false); // (it is drawn in the time of the world)

    Impact::Update();
    UpdateTimers();

    if (GameState::playerDeathTimer > 0)
    {
        --GameState::playerDeathTimer;
        return GameState::playerDeathTimer == 0 ? Outcome::Dead : Outcome::Running;
    }

    if (!GameBoss::IsDefeated())
        UpdatePlayer();
    else
        UpdateAfterBattle();

    const bool specialHits = GameSpecialShot::Update(GameState::player);
    if (specialHits && !GameBoss::IsDefeated()) Combat::ApplySpecialShotDamage();
    Mod::UpdateSpecial();

    if (!GameBoss::IsDefeated()) UpdateWave();
    GameBoss::Update(GameState::player);

    // test switch (config.ini boss_phase=2|3): push the boss to that phase
    if (DebugOptions::BossPhase() > 1 && GameBoss::IsBattleStarted() && !GameBoss::IsTransitioning() && GameBoss::GetPhase() < DebugOptions::BossPhase())
        GameBoss::TakeDamage(9999);

    ServeBoss();
    if (!GameBoss::IsDefeated())
    {
        Mod::UpdateZones();
        CheckCollisions();
    }
    FollowBoss();

    return GameBoss::IsDefeatAnimationFinished() ? Outcome::Cleared : Outcome::Running;
}
