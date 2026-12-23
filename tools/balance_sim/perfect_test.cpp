// perfect_test: the perfect switch (Mod::AfterPlayerUpdate, the real code).
//   1. a switch counts when a bullet of the new colour is about to hit the ship: energy, score, and the time goes on
//   2. ... and does not when nothing was in danger: an empty field, a far bullet, one that flies past, a white one, one of the old colour, a ship that cannot be hurt
//   3. a mashed key counts once; a new run starts from nothing
//   4. a hit stop is short and the same for all; slow motion is slow, but does not stop
//   5. a key that is pressed while the world stands still is not lost
//   perfect_test returns 1 when a check fails
#include "core/GameInput.h"
#include "game/GamePlayer.h"
#include "game/GameState.h"
#include "game/TimeFlow.h"
#include "rogue/Balance.h"
#include "rogue/Modules.h"
#include "rogue/ModulesInternal.h"
#include "sim_input.h"
#include <cstdio>

static int g_Failures = 0;
static void Check(bool ok, const char* what)
{
    std::printf("  %-4s %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++g_Failures;
}

static void Fresh()
{
    TimeFlow::Reset();
    GamePlayer::Initialize(GameState::player);
    GameState::player.polarity = Polarity::Blue;
    GameState::ResetRun();
    for (EnemyBullet& b : GameState::enemyBullets)
        b = EnemyBullet{};
    Mod::Reset();
    GameState::playerHp = Mod::MaxHp();
}

// a bullet that flies to the left, `steps` steps away from the ship
static EnemyBullet& Shoot(float steps, Polarity polarity)
{
    EnemyBullet& b = GameState::enemyBullets[0];
    b = EnemyBullet{};
    b.active = true;
    b.halfWidth = b.halfHeight = 0.01f;
    b.velocityX = -0.012f;
    b.polarity = polarity;
    b.energyMul = 1.0f;
    b.x = GameState::player.x + GamePlayer::GetHurtHalfWidth(GameState::player) * Balance::PERFECT_PAD + b.halfWidth + 0.012f * steps;
    b.y = GameState::player.y;
    return b;
}

static void Switch()
{
    GameState::player.polarity = GameState::player.polarity == Polarity::Red ? Polarity::Blue : Polarity::Red;
    Mod::AfterPlayerUpdate();
}

int main()
{
    const float window = static_cast<float>(Balance::PERFECT_WINDOW);
    std::printf("1. a switch at the last moment\n");
    {
        Fresh();
        Shoot(window - 2.0f, Polarity::Red);
        Switch();
        Check(Mod::PerfectSwitches() == 1, "a red bullet is about to hit the blue ship, it turns red: perfect");
        Check(GameState::energy > 0 && GameState::score == Balance::PERFECT_SCORE, "energy and score");
        int steps = 0;
        for (int i = 0; i < 60; ++i)
            steps += TimeFlow::Step() ? 1 : 0;
        Check(steps == 60, "the time of the world is not touched: the ship stays in the hands of the player");
    }

    std::printf("2. a switch that saved nothing\n");
    {
        Fresh();
        Switch();
        Check(Mod::PerfectSwitches() == 0 && GameState::energy == 0 && GameState::score == 0, "an empty field");
        Fresh();
        Shoot(window + 3.0f, Polarity::Red);
        Switch();
        Check(Mod::PerfectSwitches() == 0, "too early: the bullet is still far");
        Fresh();
        Shoot(4.0f, Polarity::Red).y += 0.2f;
        Switch();
        Check(Mod::PerfectSwitches() == 0, "the bullet flies past the ship");
        Fresh();
        Shoot(4.0f, Polarity::Red).velocityX = 0.012f;
        Switch();
        Check(Mod::PerfectSwitches() == 0, "the bullet flies away from the ship");
        Fresh();
        Shoot(4.0f, Polarity::Red).neutral = true;
        Switch();
        Check(Mod::PerfectSwitches() == 0, "a white bullet: no colour helps");
        Fresh();
        Shoot(4.0f, Polarity::Blue);
        Switch();
        Check(Mod::PerfectSwitches() == 0, "the wrong way: a blue bullet, and the ship turns red");
        Fresh();
        Shoot(4.0f, Polarity::Red);
        GameState::playerInvincibleTimer = 20;
        Switch();
        Check(Mod::PerfectSwitches() == 0, "the ship cannot be hurt: there was no danger");
    }

    std::printf("3. the next one\n");
    {
        Fresh();
        Shoot(4.0f, Polarity::Red);
        Switch();
        Switch(); // back to blue: the red bullet is still there
        Switch();
        Check(Mod::PerfectSwitches() == 1, "mashing the key in front of one bullet counts once");
        for (int i = 0; i < Balance::PERFECT_HOLD; ++i)
            Mod::AfterPlayerUpdate();
        Shoot(4.0f, Polarity::Blue);
        Switch();
        Check(Mod::PerfectSwitches() == 2, "after the ship has kept its colour it counts again");
        Mod::Reset();
        Check(Mod::PerfectSwitches() == 0, "a new run starts from nothing");
    }

    std::printf("4. hit stops and slow motion\n");
    {
        auto held = [](int frames)
        {
            int n = 0;
            for (int i = 0; i < frames; ++i)
                n += TimeFlow::Step() ? 0 : 1;
            return n;
        };
        TimeFlow::Reset();
        Check(held(60) == 0, "without a blow every frame is a step");
        TimeFlow::Blow(5);
        const int first = held(5);
        Check(first == 5 && held(8) > 0 && held(60) <= 1, "five frames of stop, and full speed eight frames later");
        TimeFlow::Reset();
        int stops = 0;
        for (int i = 0; i < 240; ++i) // a heavy hit in every frame
        {
            TimeFlow::Blow(5);
            stops += TimeFlow::Step() ? 0 : 1;
        }
        Check(stops < 180, "a row of heavy hits does not freeze the game");
        TimeFlow::Reset();
        TimeFlow::Slow(0.22f, 16, 34);
        int steps = 0, longest = 0, wait = 0;
        for (int i = 0; i < 54; ++i)
        {
            wait = TimeFlow::Step() ? 0 : wait + 1;
            steps += wait == 0 ? 1 : 0;
            longest = wait > longest ? wait : longest;
        }
        Check(steps > 13 && steps < 41 && longest <= 5, "slow motion: the world is slow, but it does not stop");
        Check(held(60) <= 2, "... and is back to full speed after it");
    }

    std::printf("5. a key pressed while the world stands still\n");
    {
        SimInput::Clear();
        SimInput::EndFrame();
        SimInput::EndFrame();
        SimInput::down['C'] = true; // pressed in a step the world skips ...
        GameInput::KeepTriggers();
        SimInput::EndFrame();
        SimInput::Clear(); // ... and let go before the next one
        Check(GameInput::ActionTriggered(GameSettings::Action::Switch), "it is still there in the next step");
        SimInput::EndFrame();
        Check(!GameInput::ActionTriggered(GameSettings::Action::Switch), "... once");
    }
    std::printf(g_Failures == 0 ? "all checks passed\n" : "%d checks FAILED\n", g_Failures);
    return g_Failures == 0 ? 0 : 1;
}
