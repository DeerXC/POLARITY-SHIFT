// mine_test: the burst of a heavy's mine never puts bullets right in front of the ship. A heavy (and an elite heavy, with its minefield) fights a ship that stands
// still at three distances; every bullet that appears within 0.22 of the ship and flies towards it is a hit the player could not react to.
// (A mine used to stop about 0.1 from a ship that came close and burst at it; the minefield laid mines 0.12 from a ship at the edge of the screen.)
// mine_test returns 1 when a check fails
#include "game/GameEnemy.h"
#include "game/GamePlayer.h"
#include "game/GameState.h"
#include "rogue/Modules.h"
#include "sim_input.h"
#include <cmath>
#include <cstdio>
int main()
{
    int unfair = 0, totalBursts = 0;
    for (int elite = 0; elite <= 1; ++elite)
        for (int px10 = -8; px10 <= 2; px10 += 5)
        {
            GameState::ResetRun();
            Mod::Reset();
            GameEnemy::Initialize(GameState::enemies, GameState::ENEMY_MAX, GameState::enemyBullets, GameState::ENEMY_BULLET_MAX);
            Player p{};
            p.x = px10 * 0.1f;
            p.y = 0.0f;
            p.halfWidth = 0.06f;
            p.halfHeight = 0.08f;
            p.polarity = Polarity::Blue;
            if (elite)
                GameEnemy::SpawnElite(GameState::enemies, GameState::ENEMY_MAX, EnemyType::Heavy, Polarity::Red, 0.0f, 1);
            else
                GameEnemy::Spawn(GameState::enemies, GameState::ENEMY_MAX, EnemyType::Heavy, Polarity::Red, 0.0f, 1);
            bool was[512] = {};
            int prevFuse[512] = {};
            int near = 0, bursts = 0, nearNoMine = 0;
            for (int f = 0; f < 1500; ++f)
            {
                GameEnemy::BeginStep(GameState::enemies, GameState::ENEMY_MAX, GameState::enemyBullets, GameState::ENEMY_BULLET_MAX);
                GameEnemy::Update(GameState::enemies, GameState::ENEMY_MAX, GameState::enemyBullets, GameState::ENEMY_BULLET_MAX, p);
                // a mine that burst this step (its fuse ran out)
                bool burstNow = false;
                for (int i = 0; i < GameState::ENEMY_BULLET_MAX && i < 512; ++i)
                    if (was[i] && prevFuse[i] == 1) burstNow = true;
                for (int i = 0; i < GameState::ENEMY_BULLET_MAX && i < 512; ++i)
                {
                    const EnemyBullet& b = GameState::enemyBullets[i];
                    if (b.active && (!was[i] || prevFuse[i] == 1))
                    {
                        const float d = std::hypot(b.x - p.x, (b.y - p.y));
                        const float toward = ((p.x - b.x) * b.velocityX + (p.y - b.y) * b.velocityY) / (d * std::hypot(b.velocityX, b.velocityY) + 1e-6f);
                        if (d < 0.22f && toward > 0.8f)
                        {
                            ++near;
                            ++unfair;
                            if (!burstNow) ++nearNoMine;
                            if (near <= 12) std::printf("   f%4d new bullet at (%.2f,%.2f) d=%.2f fuse=%d owner=%d burst-step=%d\n", f, b.x, b.y, d, b.fuse, b.owner, burstNow);
                        }
                    }
                }
                for (int i = 0; i < GameState::ENEMY_BULLET_MAX && i < 512; ++i)
                {
                    if (was[i] && prevFuse[i] == 1)
                    {
                        ++bursts;
                        ++totalBursts;
                    }
                    was[i] = GameState::enemyBullets[i].active;
                    prevFuse[i] = GameState::enemyBullets[i].fuse;
                }
            }
            std::printf("elite %d ship x %.1f: %d bursts, %d new bullets within 0.22 of the ship (%d not on a burst step)\n", elite, p.x, bursts, near, nearNoMine);
        }
    const bool ok = unfair == 0 && totalBursts > 50;
    std::printf("  %-4s no mine bursts at the ship from close by (%d bursts)\n", ok ? "ok" : "FAIL", totalBursts);
    std::printf(ok ? "all checks passed\n" : "1 CHECKS FAILED\n");
    return ok ? 0 : 1;
}
