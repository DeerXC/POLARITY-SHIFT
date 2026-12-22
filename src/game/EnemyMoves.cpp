// What the ordinary enemies do in a step: the scout, the sine, the heavy, the turret, the sniper and the charger, each with the move of its elite version.
#include "game/EnemyInternal.h"
#include "core/Rng.h"
#include "game/GameEffect.h"
#include "core/GameAudio.h"
#include "rogue/Balance.h"
#include <algorithm>
#include <cmath>

namespace EnemyInternal
{
// ---- the elite templates ------------------------------------------------------------------------------------------------------------------------------------
// Every type that has an elite version has one fixed template (no random traits): more life (Balance::ELITE_HP_*), a faster beat, a stronger version of its own
// attack, and one high-risk move that only the elite has (every few cycles; it is shown longer and brighter than the plain attacks):
//   turret  BASTION : waits 30 % shorter, fans of 2 more bullets;    CROSS NET  - two wide fans of the two colours at once, crossing, a gap of two bullets
//   sniper  FALCON  : moves 40 % faster, five needles instead of 3;  RAIL       - a white laser across the screen along the line it locked
//   heavy   FORTRESS: three mines instead of two, they burst denser; MINEFIELD  - four mines around the ship, bursting one after the other
//   charger HOUND   : dashes 30 % faster, stays, leaves more bullets; ZIGZAG     - three dashes in a row, each lane shown before it
constexpr int ELITE_MOVE_EVERY = 3; // cycles between two elite moves (the charger: 2)
constexpr float ELITE_WAIT = 0.70f; // an elite waits this much of the time a plain one waits
constexpr int CROSSNET_WARN = 36;
constexpr int MINEFIELD_WARN = 34;

int ScaledWait(const Enemy& enemy, int frames)
{
    return enemy.elite ? (std::max)(4, static_cast<int>(static_cast<float>(frames) * ELITE_WAIT)) : frames;
}

void SwitchEnemyPolarity(Enemy& enemy)
{
    if (enemy.polarity == Polarity::Red)
    {
        enemy.polarity = Polarity::Blue;
    }
    else
    {
        enemy.polarity = Polarity::Red;
    }

    enemy.polaritySwitchTimer = 18;
}

// the minefield lays its mines at least this far from the ship (a mark pushed back by the edge of the screen goes to the other side of the ship)
constexpr float MINEFIELD_MIN_DISTANCE = 0.26f;

void UpdateScout(Enemy& enemy, EnemyBullet enemyBullets[], int enemyBulletCount)
{
    enemy.x -= enemy.vx;

    enemy.shotTimer--;

    if (enemy.shotTimer > 0)
    {
        return;
    }

    const float startX = enemy.x - enemy.halfWidth;

    SpawnStraightShot(enemyBullets, enemyBulletCount, startX, enemy.y, 0.0090f, enemy.polarity);

    enemy.attackPatternIndex++;

    enemy.shotTimer = 72 + Rng::Next() % 36;
}

void UpdateSine(Enemy& enemy, EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player)
{
    enemy.x -= enemy.vx;

    enemy.moveTime += 1.0f / 60.0f;

    enemy.y = enemy.baseY + std::sin(enemy.moveTime * enemy.frequency * PI) * enemy.amplitude;

    if (enemy.state == EnemyState::AttackWarning)
    {
        enemy.warningTimer--;

        if (enemy.warningTimer > 0)
        {
            return;
        }

        const float startX = enemy.x - enemy.halfWidth;

        if (enemy.pendingAttackType == EnemyAttackType::Homing)
        {
            SpawnHomingShot(enemyBullets, enemyBulletCount, startX, enemy.y, player, 0.0075f, enemy.polarity);

            enemy.shotTimer = 95 + Rng::Next() % 35;
        }
        else
        {
            const float aimedAngle = std::atan2(enemy.targetY - enemy.y, enemy.targetX - startX);

            SpawnFanShot(enemyBullets, enemyBulletCount, startX, enemy.y, aimedAngle, PI * 0.12f, 3, 0.0105f, enemy.polarity);

            enemy.shotTimer = 62 + Rng::Next() % 28;
        }

        enemy.attackPatternIndex++;

        enemy.state = EnemyState::Attack;

        enemy.stateTimer = 12;
        enemy.warningTimer = 0;

        return;
    }

    if (enemy.state == EnemyState::Attack)
    {
        enemy.stateTimer--;

        if (enemy.stateTimer <= 0)
        {
            enemy.state = EnemyState::Enter;

            enemy.stateTimer = 0;
        }

        return;
    }

    enemy.shotTimer--;

    if (enemy.shotTimer > 0)
    {
        return;
    }

    const bool useHomingShot = enemy.attackPatternIndex % 3 == 2;

    if (useHomingShot)
    {
        enemy.pendingAttackType = EnemyAttackType::Homing;

        enemy.warningTimer = 36;
    }
    else
    {
        enemy.pendingAttackType = EnemyAttackType::Aimed;

        enemy.warningTimer = 24;
    }

    enemy.targetX = player.x;
    enemy.targetY = player.y;

    enemy.state = EnemyState::AttackWarning;

    enemy.stateTimer = 0;
}

void UpdateHeavy(Enemy& enemy, EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player)
{
    switch (enemy.state)
    {
    case EnemyState::Enter:
        enemy.x -= enemy.vx;
        if (enemy.x <= 0.68f)
        {
            enemy.x = 0.68f;
            enemy.state = EnemyState::Wait;
            enemy.stateTimer = 18;
        }
        break;

    case EnemyState::Wait:
        if (--enemy.stateTimer > 0) break;
        if (enemy.elite && enemy.cycle % ELITE_MOVE_EVERY == ELITE_MOVE_EVERY - 1)
        {
            // FORTRESS: the minefield. Four places around the ship are marked; the mines are laid there when the mark is full
            enemy.pendingAttackType = EnemyAttackType::Minefield;
            enemy.warningTimer = MINEFIELD_WARN;
            enemy.targetX = player.x;
            enemy.targetY = player.y;
        }
        else if (enemy.attackPatternIndex % 3 == 2)
        {
            enemy.pendingAttackType = EnemyAttackType::Ring;
            enemy.warningTimer = 34;
        }
        else if (enemy.attackPatternIndex % 3 == 1)
        {
            enemy.pendingAttackType = EnemyAttackType::Mine; // the heavy lays two mines that bracket the ship (the elite: three)
            enemy.warningTimer = 30;
        }
        else
        {
            enemy.pendingAttackType = EnemyAttackType::Fan;
            enemy.warningTimer = 22;
        }
        enemy.state = EnemyState::AttackWarning;
        break;

    case EnemyState::AttackWarning:
        if (--enemy.warningTimer > 0) break;
        enemy.state = EnemyState::Attack;
        enemy.shotTimer = 1;
        break;

    case EnemyState::Attack:
    {
        if (--enemy.shotTimer > 0) break;
        const float startX = enemy.x - enemy.halfWidth;
        const float aimed = std::atan2(player.y - enemy.y, player.x - startX);
        if (enemy.pendingAttackType == EnemyAttackType::Minefield)
        {
            static const float OFFX[4] = {0.30f, 0.0f, -0.28f, 0.0f};
            static const float OFFY[4] = {0.0f, 0.34f, 0.0f, -0.34f};
            for (int k = 0; k < 4; ++k)
            {
                float mx = ClampFloat(enemy.targetX + OFFX[k], -0.92f, 0.40f);
                float my = ClampFloat(enemy.targetY + OFFY[k], -0.84f, 0.84f);
                if (std::hypot(mx - enemy.targetX, my - enemy.targetY) < MINEFIELD_MIN_DISTANCE) // the edge pushed the mark onto the ship: the other side of it
                {
                    mx = ClampFloat(enemy.targetX - OFFX[k], -0.92f, 0.40f);
                    my = ClampFloat(enemy.targetY - OFFY[k], -0.84f, 0.84f);
                }
                const Polarity mineColour = (k % 2 == 0) ? Polarity::Red : Polarity::Blue; // (the minefield: both colours)
                if (SpawnEnemyBullet(enemyBullets, enemyBulletCount, mx, my, 0.0f, 0.0001f, mineColour) && g_LastBulletIndex >= 0)
                {
                    EnemyBullet& mine = enemyBullets[g_LastBulletIndex];
                    mine.fuse = 70 + 22 * k; // one after the other: the way out opens and closes
                    mine.burst = 6;
                    mine.energyMul = Balance::ABSORB_MUL_MINE;
                    mine.size = MINE_SIZE;
                    mine.halfWidth = 0.026f * MINE_SIZE * 0.85f;
                    mine.halfHeight = 0.026f * MINE_SIZE * 0.85f;
                    GameEffect::SpawnAbsorb(mx, my, 0.08f, enemy.polarity);
                }
            }
            GameAudio::PlayAt(GameSound::EliteHit, enemy.x);
            ++enemy.cycle;
        }
        else if (enemy.pendingAttackType == EnemyAttackType::Ring)
        {
            SpawnAimedRing(enemyBullets, enemyBulletCount, startX, enemy.y, enemy.elite ? 20 : 16, aimed, 0.0078f, enemy.polarity);
            ++enemy.cycle;
        }
        else if (enemy.pendingAttackType == EnemyAttackType::Mine)
        {
            // a mine has the colour that the ship does NOT have when it is laid: to defuse it (absorb it, three times the energy) the ship has to switch
            const Polarity mineColour = OppositeOf(player.polarity);
            SpawnMine(enemyBullets, enemyBulletCount, startX, enemy.y, aimed + 0.26f, mineColour);
            SpawnMine(enemyBullets, enemyBulletCount, startX, enemy.y, aimed - 0.26f, mineColour);
            if (enemy.elite)
            {
                SpawnMine(enemyBullets, enemyBulletCount, startX, enemy.y, aimed, OppositeOf(mineColour)); // (the third one of the elite: the other colour)
                for (int k = 0; k < enemyBulletCount; ++k)                                                 // (the mines of the elite burst denser)
                    if (enemyBullets[k].active && enemyBullets[k].fuse == MINE_FUSE) enemyBullets[k].burst = 9;
            }
        }
        else
        {
            SpawnFanShot(enemyBullets, enemyBulletCount, startX, enemy.y, aimed, PI * 0.42f, enemy.elite ? 9 : 7, 0.0090f, enemy.polarity);
        }
        if (enemy.pendingAttackType != EnemyAttackType::Minefield) enemy.attackPatternIndex++;
        enemy.state = EnemyState::Wait;
        enemy.stateTimer = ScaledWait(enemy, 45 + Rng::Next() % 20);
        enemy.warningTimer = 0;
        break;
    }

    case EnemyState::Exit:
        enemy.x += 0.004f;
        break;

    default:
        break;
    }
}

void UpdateTurret(Enemy& enemy, EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player)
{
    // A cycle is a fan (A, A, then the other colour after a pause) or a half ring (A, A, the glow flips, B); the two alternate. The elite (BASTION) waits
    // shorter, its fans and half rings have two more bullets, and every third cycle is the CROSS NET.
    switch (enemy.state)
    {
    case EnemyState::Enter:
        enemy.x -= enemy.vx;
        if (enemy.x <= 0.68f)
        {
            enemy.x = 0.68f;
            enemy.state = EnemyState::Wait;
            enemy.stateTimer = 30;
            enemy.attackPatternIndex = 0;
        }
        break;

    case EnemyState::Wait:
        if (--enemy.stateTimer > 0) break;
        if (enemy.elite && enemy.cycle % ELITE_MOVE_EVERY == ELITE_MOVE_EVERY - 1)
        {
            enemy.pendingAttackType = EnemyAttackType::CrossNet;
            enemy.warningTimer = CROSSNET_WARN;
            enemy.aux = static_cast<float>(Rng::Next() % 5) - 2.0f; // where the gap is (in bullets from the line to the ship)
        }
        else
        {
            enemy.pendingAttackType = (enemy.cycle % 2 == 0) ? EnemyAttackType::Fan : EnemyAttackType::HalfRing;
            enemy.warningTimer = 30;
        }
        enemy.attackPatternIndex = 0;
        enemy.state = EnemyState::AttackWarning;
        break;

    case EnemyState::AttackWarning:
        if (--enemy.warningTimer > 0) break;
        enemy.state = EnemyState::Attack;
        enemy.shotTimer = 1;
        break;

    case EnemyState::Attack:
    {
        if (--enemy.shotTimer > 0) break;
        const float startX = enemy.x - enemy.halfWidth;
        const float startY = enemy.y;
        const float aimedAngle = std::atan2(player.y - startY, player.x - startX);
        const int extra = enemy.elite ? 2 : 0;
        const Polarity other = enemy.polarity == Polarity::Red ? Polarity::Blue : Polarity::Red;
        bool done = false;
        if (enemy.pendingAttackType == EnemyAttackType::CrossNet)
        {
            // the cross net: 19 bullets over a wide arc at the ship, the upper half one colour and the lower half the other, two bullets missing (the way through)
            constexpr int COUNT = 19;
            const float spread = PI * 0.62f;
            const int gap = COUNT / 2 + static_cast<int>(enemy.aux);
            for (int k = 0; k < COUNT; ++k)
            {
                if (k == gap || k == gap + 1) continue;
                const float a = aimedAngle - spread * 0.5f + spread * static_cast<float>(k) / static_cast<float>(COUNT - 1);
                SpawnEnemyBullet(enemyBullets, enemyBulletCount, startX, startY, a, 0.0080f, k < COUNT / 2 ? enemy.polarity : other);
            }
            GameAudio::PlayAt(GameSound::BossCannonFire, enemy.x);
            done = true;
        }
        else if (enemy.pendingAttackType == EnemyAttackType::HalfRing)
        {
            SpawnHalfRingShot(enemyBullets, enemyBulletCount, startX, startY, 9 + extra, aimedAngle + static_cast<float>(enemy.attackPatternIndex - 1) * 0.12f, PI * 0.92f, 0.0078f,
                              enemy.attackPatternIndex == 2 ? other : enemy.polarity);
            enemy.attackPatternIndex++;
            done = enemy.attackPatternIndex >= 3;
            if (enemy.attackPatternIndex == 2) enemy.polaritySwitchTimer = 18; // the glow flips: the next half ring has the other colour
            enemy.shotTimer = enemy.attackPatternIndex == 2 ? 44 : 22;
        }
        else
        {
            if (enemy.attackPatternIndex == 0)
                SpawnFanShot(enemyBullets, enemyBulletCount, startX, startY, aimedAngle, PI * 0.30f, 5 + extra, 0.0090f, enemy.polarity);
            else if (enemy.attackPatternIndex == 1)
                SpawnFanShot(enemyBullets, enemyBulletCount, startX, startY, aimedAngle + 0.10f, PI * 0.40f, 7 + extra, 0.0087f, enemy.polarity);
            else
                SpawnFanShot(enemyBullets, enemyBulletCount, startX, startY, aimedAngle - 0.10f, PI * 0.40f, 7 + extra, 0.0087f, other);
            enemy.attackPatternIndex++;
            done = enemy.attackPatternIndex >= 3;
            enemy.shotTimer = enemy.attackPatternIndex == 2 ? 46 : 18; // the volley of the other colour comes 46 steps after the last one of the first colour: time to switch
        }
        if (done)
        {
            enemy.polarity = other;
            enemy.attackPatternIndex = 0;
            ++enemy.cycle;
            enemy.state = EnemyState::Wait;
            enemy.stateTimer = ScaledWait(enemy, 65 + Rng::Next() % 21);
            enemy.shotTimer = 0;
            enemy.warningTimer = 0;
        }
        break;
    }

    case EnemyState::Exit:
        enemy.x += 0.004f;
        break;

    default:
        break;
    }
}

void UpdateSniper(Enemy& enemy, EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player)
{
    // The elite (FALCON) moves 40 % faster, fires five needles, and every third cycle the RAIL: a white laser along the line it locked.
    switch (enemy.state)
    {
    case EnemyState::Enter:
        enemy.x -= enemy.vx;
        if (enemy.x <= 0.72f)
        {
            enemy.x = 0.72f;
            enemy.state = EnemyState::Wait;
            enemy.stateTimer = 24;
            enemy.attackPatternIndex = 0;
        }
        break;

    case EnemyState::Wait:
        if (--enemy.stateTimer > 0) break;
        enemy.targetX = player.x;
        enemy.targetY = player.y;
        if (enemy.elite && enemy.cycle % ELITE_MOVE_EVERY == ELITE_MOVE_EVERY - 1)
        {
            enemy.pendingAttackType = EnemyAttackType::Rail;
            StartRail(enemy.x - enemy.halfWidth, enemy.y, player.x, player.y);
            enemy.warningTimer = RAIL_WARN + RAIL_FIRE;
        }
        else
        {
            enemy.pendingAttackType = EnemyAttackType::Aimed;
            enemy.warningTimer = 40;
        }
        enemy.attackPatternIndex = 0;
        enemy.state = EnemyState::AttackWarning;
        break;

    case EnemyState::AttackWarning:
        if (--enemy.warningTimer > 0) break;
        enemy.state = EnemyState::Attack;
        enemy.shotTimer = 1;
        break;

    case EnemyState::Attack:
    {
        if (--enemy.shotTimer > 0) break;
        const int shots = enemy.pendingAttackType == EnemyAttackType::Rail ? 0 : (enemy.elite ? 5 : 3);
        if (enemy.attackPatternIndex < shots)
        {
            static const float OFFSET[5] = {0.0f, 0.075f, -0.075f, 0.15f, -0.15f};
            const float startX = enemy.x - enemy.halfWidth;
            const float targetY = enemy.targetY + OFFSET[enemy.attackPatternIndex];
            const float shotAngle = std::atan2(targetY - enemy.y, enemy.targetX - startX);
            SpawnEnemyBullet(enemyBullets, enemyBulletCount, startX, enemy.y, shotAngle, 0.020f, enemy.polarity);
            enemy.attackPatternIndex++;
            enemy.shotTimer = 8;
            if (enemy.attackPatternIndex < shots) break;
        }
        ++enemy.cycle;
        enemy.attackPatternIndex = 0;
        {
            const int positionIndex = Rng::Next() % 5;
            constexpr float REPOSITION_Y[5] = {0.58f, 0.30f, 0.00f, -0.30f, -0.58f};
            enemy.targetX = 0.58f + static_cast<float>(Rng::Next() % 3) * 0.08f;
            enemy.targetY = REPOSITION_Y[positionIndex];
            for (int k = 0; k < 5; k++) // the first height (from the random one on) that no other elite occupies
            {
                const float y = REPOSITION_Y[(positionIndex + k) % 5];
                if (EliteClearance(y, enemy.halfHeight, &enemy) >= 0.0f)
                {
                    enemy.targetY = y;
                    break;
                }
            }
        }
        enemy.state = EnemyState::Reposition;
        enemy.stateTimer = 90;
        enemy.shotTimer = 0;
        enemy.warningTimer = 0;
        break;
    }

    case EnemyState::Reposition:
    {
        const float k = enemy.elite ? 1.4f : 1.0f;
        enemy.x = MoveTowards(enemy.x, enemy.targetX, 0.010f * k);
        enemy.y = MoveTowards(enemy.y, enemy.targetY, 0.013f * k);
        enemy.stateTimer--;
        const bool reachedTarget = std::fabs(enemy.targetX - enemy.x) <= 0.005f && std::fabs(enemy.targetY - enemy.y) <= 0.005f;
        if (reachedTarget || enemy.stateTimer <= 0)
        {
            enemy.x = enemy.targetX;
            enemy.y = enemy.targetY;
            enemy.state = EnemyState::Wait;
            enemy.stateTimer = ScaledWait(enemy, 28 + Rng::Next() % 18);
        }
        break;
    }

    case EnemyState::Exit:
        enemy.x += 0.006f;
        break;

    default:
        break;
    }
}

void UpdateCharger(Enemy& enemy, EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player)
{
    // A charger locks a lane and dashes along it, leaving a trail of slow bullets of its colour; a plain one leaves the screen, the elite (HOUND) stays: it dashes
    // 30 % faster, stops after a dash, and every second time it dashes three times in a row (the ZIGZAG), each lane shown before it.
    const float speed = enemy.elite ? 0.0325f : 0.025f;
    switch (enemy.state)
    {
    case EnemyState::Enter:
        enemy.x -= enemy.vx;
        if (enemy.x <= 0.75f)
        {
            enemy.x = 0.75f;
            enemy.state = EnemyState::ChargeWarning;
            enemy.stateTimer = 45;
            enemy.targetX = player.x;
            enemy.targetY = player.y;
            enemy.dashes = 1;
        }
        break;

    case EnemyState::ChargeWarning:
        if (enemy.stateTimer > 14)
        {
            enemy.targetX = player.x; // the lane follows the ship, then it is locked for the last 14 steps
            enemy.targetY = player.y;
        }
        if (--enemy.stateTimer <= 0)
        {
            const float aimedAngle = std::atan2(enemy.targetY - enemy.y, enemy.targetX - enemy.x);
            SpawnFanShot(enemyBullets, enemyBulletCount, enemy.x - enemy.halfWidth, enemy.y, aimedAngle, PI * 0.16f, 3, 0.0085f, enemy.polarity);
            const float directionX = enemy.targetX - enemy.x;
            const float directionY = enemy.targetY - enemy.y;
            const float length = std::sqrt(directionX * directionX + directionY * directionY);
            if (length > 0.0001f)
            {
                enemy.vx = directionX / length * speed;
                enemy.vy = directionY / length * speed;
            }
            else
            {
                enemy.vx = -speed;
                enemy.vy = 0.0f;
            }
            enemy.aux = length + 0.25f; // (the elite stops a little beyond the place it locked)
            enemy.state = EnemyState::Charging;
            enemy.shotTimer = 0;
        }
        break;

    case EnemyState::Charging:
    {
        enemy.x += enemy.vx;
        enemy.y += enemy.vy;
        // the trail: slow bullets of its colour drift off up and down from the lane
        if (++enemy.shotTimer % (enemy.elite ? 8 : 14) == 0)
        {
            SpawnEnemyBullet(enemyBullets, enemyBulletCount, enemy.x, enemy.y, PI * 0.5f, 0.0035f, enemy.polarity);
            SpawnEnemyBullet(enemyBullets, enemyBulletCount, enemy.x, enemy.y, -PI * 0.5f, 0.0035f, enemy.polarity);
        }
        if (!enemy.elite) break;
        enemy.aux -= std::sqrt(enemy.vx * enemy.vx + enemy.vy * enemy.vy);
        const bool wall = enemy.x < -0.86f || enemy.x > 0.86f || std::fabs(enemy.y) > 0.80f;
        if (enemy.aux > 0.0f && !wall) break;
        enemy.x = ClampFloat(enemy.x, -0.86f, 0.86f);
        enemy.y = ClampFloat(enemy.y, -0.80f, 0.80f);
        enemy.vx = enemy.vy = 0.0f;
        if (--enemy.dashes > 0)
        {
            // the next dash of the zigzag: a short warning, the lane shown
            enemy.state = EnemyState::ChargeWarning;
            enemy.stateTimer = 24;
            enemy.targetX = player.x;
            enemy.targetY = player.y;
            break;
        }
        ++enemy.cycle;
        enemy.state = EnemyState::Wait;
        enemy.stateTimer = ScaledWait(enemy, 70 + Rng::Next() % 20);
        break;
    }

    case EnemyState::Wait:
        // the elite between two runs: it drifts back to the right, then locks the next lane
        enemy.x = MoveTowards(enemy.x, 0.70f, 0.008f);
        if (--enemy.stateTimer > 0) break;
        enemy.dashes = (enemy.cycle % 2 == 1) ? 3 : 1;
        enemy.state = EnemyState::ChargeWarning;
        enemy.stateTimer = 40;
        enemy.targetX = player.x;
        enemy.targetY = player.y;
        break;

    default:
        break;
    }
}
} // namespace EnemyInternal
