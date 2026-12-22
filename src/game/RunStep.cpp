#include "game/RunStep.h"

#include "boss/GameBoss.h"
#include "core/DebugOptions.h"
#include "core/GameAudio.h"
#include "core/GameInput.h"
#include "core/GameTimer.h"
#include "game/Combat.h"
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
#include "game/ScreenShake.h"
#include "game/TimeFlow.h"
#include "rogue/Modules.h"

namespace
{
int g_LastBossPhase = 1;
bool g_BossDefeatShakePlayed = false;
bool g_BerserkMusic = false;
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
    g_BossDefeatShakePlayed = false;
    g_BerserkMusic = false;
}

RunStep::Outcome RunStep::Advance()
{
    ScreenShake::Update(); // (in the time of the screen: a hit stop shakes)
    // sparks, debris and flashes run in the time of the screen: they fly on while a hit stop holds the world
    GameEffect::Update();
    EnemyArt::UpdateParticles();
    // roguelite: the module pick screen slows the world down (about 0.4 s) until it stands still, and speeds it up again after the pick
    if (Mod::ChoiceOpen())
    {
        Mod::UpdateChoice();
    }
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

    if (GameState::playerInvincibleTimer > 0)
    {
        GameState::playerInvincibleTimer--;
    }

    if (DebugOptions::GodMode())
    {
        GameState::playerInvincibleTimer = 2;
    }

    if (GameState::energyFlashTimer > 0)
    {
        GameState::energyFlashTimer--;
    }

    if (GameState::comboRankEffectTimer > 0)
    {
        GameState::comboRankEffectTimer--;
    }

    if (GameState::playerDeathTimer > 0)
    {
        GameState::playerDeathTimer--;

        if (GameState::playerDeathTimer <= 0)
        {
            GameState::playerDeathTimer = 0;

            return Outcome::Dead;
        }

        return Outcome::Running;
    }

    if (!GameBoss::IsDefeated())
    {
        GamePlayer::SetHold(GameBoss::IsArriving()); // (the WARNING: a short cut scene, the ship waits at its place)
        GamePlayer::Update(GameState::player, GameState::shotCoolTime);

        Mod::AfterPlayerUpdate();

        GamePlayerBullet::Update();

        const bool specialShotActivated = !GamePlayer::IsHeld() && GameSpecialShot::TryActivate(GameState::player, GameState::energy, Mod::EnergyMax());

        if (specialShotActivated)
        {
            Mod::OnSpecialActivated();

            Impact::BeamFired();
        }
    }

    const bool shouldApplySpecialDamage = GameSpecialShot::Update(GameState::player);

    if (shouldApplySpecialDamage && !GameBoss::IsDefeated())
    {
        Combat::ApplySpecialShotDamage();
    }

    Mod::UpdateSpecial();

    if (!GameBoss::IsDefeated())
    {
        GameWave::Update(GameState::enemies, GameState::ENEMY_MAX);

        Mod::UpdateWaveEvents();

        if (GameWave::IsAllFinished() && !GameBoss::IsActive())
        {
            GameAudio::Stop(GameSound::StageBgm);

            GameAudio::Stop(GameSound::BossBgm);
            GameAudio::Stop(GameSound::BossBerserkBgm);
            GameAudio::Stop(GameSound::GameOverBgm);
            GameAudio::Stop(GameSound::ClearBgm);

            GameAudio::PlayLoop(GameSound::BossBgm);

            GameBoss::Start();
            Mod::LogEvent("boss_start", "");
        }

        GameEnemy::Update(GameState::enemies, GameState::ENEMY_MAX, GameState::enemyBullets, GameState::ENEMY_BULLET_MAX, GameState::player);
    }

    GameBoss::Update(GameState::player);

    // ---- test switch (config.ini boss_phase=2|3): push the boss to that phase ----
    if (DebugOptions::BossPhase() > 1 && GameBoss::IsBattleStarted() && !GameBoss::IsTransitioning() && GameBoss::GetPhase() < DebugOptions::BossPhase())
    {
        GameBoss::TakeDamage(9999);
    }

    // ---- boss requests: hit stop, extra shakes, bullets turned into energy --------
    {
        const int hitStop = GameBoss::ConsumeHitStop();
        TimeFlow::Blow(hitStop, hitStop * 2);

        int shakeDuration = 0;
        float shakeStrength = 0.0f;
        while (GameBoss::ConsumeShake(shakeDuration, shakeStrength))
        {
            ScreenShake::Start(shakeDuration, shakeStrength);
        }

        GameState::energy += GameBoss::ConsumeEnergyReward();
        if (GameState::energy > Mod::EnergyMax())
        {
            GameState::energy = Mod::EnergyMax();
        }

        const bool berserk = GameBoss::IsBerserk();
        if (berserk && !g_BerserkMusic)
        {
            GameAudio::Stop(GameSound::BossBgm);
            GameAudio::PlayLoop(GameSound::BossBerserkBgm);
        }
        g_BerserkMusic = berserk;
    }

    if (!GameBoss::IsDefeated())
    {
        Mod::UpdateZones();

        Combat::CheckBulletEnemyCollision();

        Bullet* playerBullets = GamePlayerBullet::GetBullets();

        const int playerBulletCount = GamePlayerBullet::GetBulletCount();

        GameBoss::CheckPlayerBullets(playerBullets, playerBulletCount); // (the score of the boss is paid while its bar goes down: Mod::UpdateBossScore)

        if (GameState::playerHp > 0)
        {
            const bool playerIsInvincible = GameState::playerInvincibleTimer > 0; // (the piercing beam does not protect the ship)

            const BossBulletHitResult bossHitResult = GameBoss::CheckPlayerCollision(GameState::player, playerIsInvincible);

            if (bossHitResult == BossBulletHitResult::Absorbed)
            {
                GameEffect::SpawnAbsorb(GameState::player.x, GameState::player.y, 0.095f, GameState::player.polarity);

                GameAudio::PlayAbsorb(GameState::player.polarity == Polarity::Red);

                Mod::OnAbsorb(GameState::ENERGY_PER_ABSORB_BOSS);
                Mod::FlushBossAbsorbBonus();
            }
            else if (bossHitResult == BossBulletHitResult::Damaged)
            {
                Combat::HurtPlayer(GameBoss::GetLastHitDamage(), GameBoss::GetLastHitSource());
            }
        }

        Combat::CheckPlayerEnemyCollision();
        Combat::CheckPlayerEnemyBulletCollision();
    }

    const int currentBossPhase = GameBoss::GetPhase();

    if (GameBoss::IsBattleStarted() && currentBossPhase > g_LastBossPhase)
    {
        ScreenShake::Start(18, 0.018f);

        g_LastBossPhase = currentBossPhase;
    }

    if (GameBoss::IsDefeated() && !g_BossDefeatShakePlayed)
    {
        ScreenShake::Start(28, 0.028f);

        g_BossDefeatShakePlayed = true;
    }

    if (GameBoss::IsDefeatAnimationFinished())
    {
        return Outcome::Cleared;
    }

    return Outcome::Running;
}
