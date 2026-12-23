// The bullets of the enemies: aimed shots, fans, rings, homing shots, the mines of the heavy and the rail of the elite sniper, and what every bullet does in a step.
#include "game/EnemyInternal.h"
#include "game/GameEffect.h"
#include "core/GameAudio.h"
#include "game/ScreenShake.h"
#include "game/Wrecks.h"
#include "rogue/Balance.h"
#include <cmath>

namespace EnemyInternal
{
MuzzleVisual g_MuzzleVisuals[MUZZLE_VISUAL_MAX]{};

void RecordMuzzleVisual(float x, float y, float angle, Polarity polarity)
{
    for (auto& v : g_MuzzleVisuals)
    {
        if (v.timer >= 5 && std::fabs(v.x - x) < 0.003f && std::fabs(v.y - y) < 0.003f && v.polarity == polarity)
        {
            return;
        }
    }

    for (auto& v : g_MuzzleVisuals)
    {
        if (v.timer > 0)
        {
            continue;
        }

        v.x = x;
        v.y = y;
        v.angle = std::atan2(std::sin(angle) * ASPECT, std::cos(angle));
        v.polarity = polarity;
        v.timer = 6;
        return;
    }
}

Rail g_Rails[4]{};

void StartRail(float x0, float y0, float tx, float ty)
{
    for (Rail& r : g_Rails)
    {
        if (r.active) continue;
        r = Rail{true, 1, 0, x0, y0, std::atan2((ty - y0) * ASPECT, tx - x0)};
        GameAudio::PlayAt(GameSound::BossDashWarning, x0);
        return;
    }
}

void UpdateRails()
{
    for (Rail& r : g_Rails)
    {
        if (!r.active) continue;
        ++r.t;
        if (r.state == 1 && r.t >= RAIL_WARN)
        {
            r.state = 2;
            r.t = 0;
            GameAudio::PlayAt(GameSound::BossLaserFire, r.x0);
            ScreenShake::Start(Shake::Tick);
        }
        else if (r.state == 2 && r.t >= RAIL_FIRE)
        {
            r.active = false;
            Wrecks::BreakOnRail(r.x0, r.y0, r.angle); // (what has held the rail off is used up)
        }
    }
}

// distance of a point to the line of a rail, across it (screen units); 9 = behind the sniper
float RailDistance(const Rail& r, float px, float py)
{
    const float dx = px - r.x0;
    const float dy = (py - r.y0) * ASPECT;
    const float c = std::cos(r.angle), s = std::sin(r.angle);
    if (dx * c + dy * s < 0.0f) return 9.0f;
    return std::fabs(-dx * s + dy * c);
}

// the type of the enemy that is being updated: the bullets it fires take its damage, and the sniper's bullets are white (neutral)
int g_ShooterType = 0;
int g_BulletsSpawned = 0;   // counts every bullet: an enemy whose update raised it has fired
int g_LastBulletIndex = -1; // the slot of the bullet that SpawnEnemyBullet filled last

bool SpawnEnemyBullet(EnemyBullet enemyBullets[], int enemyBulletCount, float x, float y, float angle, float speed, Polarity polarity, bool isHoming, float turnRate,
                      int homingTimer, bool white)
{
    for (int i = 0; i < enemyBulletCount; i++)
    {
        EnemyBullet& bullet = enemyBullets[i];

        if (bullet.active)
        {
            continue;
        }

        bullet = {};

        bullet.active = true;

        bullet.x = x;
        bullet.y = y;

        bullet.halfWidth = 0.026f;
        bullet.halfHeight = 0.026f;

        bullet.speed = speed;
        bullet.angle = angle;

        bullet.velocityX = std::cos(angle) * speed;

        bullet.velocityY = std::sin(angle) * speed;

        bullet.polarity = polarity;

        bullet.isHoming = isHoming;
        bullet.turnRate = turnRate;
        bullet.homingTimer = homingTimer;
        bullet.damage = Balance::DMG_BULLET[g_ShooterType];
        bullet.neutral = white || g_ShooterType == static_cast<int>(EnemyType::Sniper); // white: it cannot be absorbed, only avoided
        bullet.owner = g_ShooterType;
        bullet.burst = 0;
        bullet.energyMul = isHoming ? Balance::ABSORB_MUL_HOMING : 1.0f;
        bullet.grazed = false;
        bullet.deflected = false;
        bullet.fuse = 0;
        bullet.size = 1.0f;
        g_LastBulletIndex = i;
        ++g_BulletsSpawned;
        bullet.prevX = x; // a new bullet is drawn from where it was fired
        bullet.prevY = y;
        RecordMuzzleVisual(x, y, angle, polarity);

        return true;
    }

    return false;
}

void SpawnAimedRing(EnemyBullet enemyBullets[], int enemyBulletCount, float x, float y, int shotCount, float aimAngle, float speed, Polarity polarity, float arc)
{
    SpawnHalfRingShot(enemyBullets, enemyBulletCount, x, y, shotCount, aimAngle, arc, speed, polarity);
}

// ---- the mines of the heavy -------------------------------------------------------------------------------------------------------------------------------

// A mine is a big slow bullet that slows down even more and bursts into a ring of its own colour when the fuse is out. It does not hurt the ship that has its
// colour (the ship absorbs it, and then there is no ring), and it does not move on in the colour that the ship does not have: the ring is what is dangerous.
constexpr float MINE_SPEED = 0.0066f;
constexpr float MINE_DRAG = 0.988f;
constexpr int MINE_RING = 7;
constexpr float MINE_RING_SPEED = 0.0058f;

// A mine that bursts closer than this to the ship leaves a gap of MINE_GAP (radians, each side) in its arc where the ship is: the bullets would appear right in front of it
// with no time to react (a mine stops about 0.1 from a ship that came close, and the minefield lays its mines next to the ship).
constexpr float MINE_SAFE = 0.30f;
constexpr float MINE_GAP = 0.65f;

void SpawnMine(EnemyBullet enemyBullets[], int enemyBulletCount, float x, float y, float angle, Polarity polarity)
{
    if (!SpawnEnemyBullet(enemyBullets, enemyBulletCount, x, y, angle, MINE_SPEED, polarity) || g_LastBulletIndex < 0)
    {
        return;
    }
    EnemyBullet& mine = enemyBullets[g_LastBulletIndex];
    mine.fuse = MINE_FUSE;
    mine.energyMul = Balance::ABSORB_MUL_MINE;
    mine.size = MINE_SIZE;
    mine.halfWidth = 0.026f * MINE_SIZE * 0.85f;
    mine.halfHeight = 0.026f * MINE_SIZE * 0.85f;
}

void SpawnStraightShot(EnemyBullet enemyBullets[], int enemyBulletCount, float x, float y, float speed, Polarity polarity)
{
    SpawnEnemyBullet(enemyBullets, enemyBulletCount, x, y, PI, speed, polarity);
}

void SpawnFanShot(EnemyBullet enemyBullets[], int enemyBulletCount, float x, float y, float baseAngle, float spreadAngle, int shotCount, float speed, Polarity polarity)
{
    if (shotCount <= 0)
    {
        return;
    }

    if (shotCount == 1)
    {
        SpawnEnemyBullet(enemyBullets, enemyBulletCount, x, y, baseAngle, speed, polarity);

        return;
    }

    const float startAngle = baseAngle - spreadAngle * 0.5f;

    const float angleStep = spreadAngle / static_cast<float>(shotCount - 1);

    for (int i = 0; i < shotCount; i++)
    {
        const float angle = startAngle + angleStep * static_cast<float>(i);

        SpawnEnemyBullet(enemyBullets, enemyBulletCount, x, y, angle, speed, polarity);
    }
}

void SpawnHalfRingShot(EnemyBullet enemyBullets[], int enemyBulletCount, float x, float y, int shotCount, float centerAngle, float spreadAngle, float speed, Polarity polarity)
{
    if (shotCount <= 0)
    {
        return;
    }

    if (shotCount == 1)
    {
        SpawnEnemyBullet(enemyBullets, enemyBulletCount, x, y, centerAngle, speed, polarity);

        return;
    }

    const float startAngle = centerAngle - spreadAngle * 0.5f;

    const float angleStep = spreadAngle / static_cast<float>(shotCount - 1);

    for (int i = 0; i < shotCount; i++)
    {
        const float angle = startAngle + angleStep * static_cast<float>(i);

        SpawnEnemyBullet(enemyBullets, enemyBulletCount, x, y, angle, speed, polarity);
    }
}

void SpawnHomingShot(EnemyBullet enemyBullets[], int enemyBulletCount, float x, float y, const Player& player, float speed, Polarity polarity)
{
    const float directionX = player.x - x;

    const float directionY = player.y - y;

    const float angle = std::atan2(directionY, directionX);

    constexpr float TURN_RATE = PI / 120.0f;

    constexpr int HOMING_DURATION = 75;

    SpawnEnemyBullet(enemyBullets, enemyBulletCount, x, y, angle, speed, polarity, true, TURN_RATE, HOMING_DURATION);
}

void UpdateEnemyBulletArray(EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player)
{
    for (int i = 0; i < enemyBulletCount; i++)
    {
        EnemyBullet& bullet = enemyBullets[i];

        if (!bullet.active)
        {
            continue;
        }

        if (bullet.isHoming && bullet.homingTimer > 0)
        {
            const float targetAngle = std::atan2(player.y - bullet.y, player.x - bullet.x);

            float angleDifference = NormalizeAngle(targetAngle - bullet.angle);

            if (angleDifference > bullet.turnRate)
            {
                angleDifference = bullet.turnRate;
            }
            else if (angleDifference < -bullet.turnRate)
            {
                angleDifference = -bullet.turnRate;
            }

            bullet.angle = NormalizeAngle(bullet.angle + angleDifference);

            bullet.velocityX = std::cos(bullet.angle) * bullet.speed;

            bullet.velocityY = std::sin(bullet.angle) * bullet.speed;

            bullet.homingTimer--;

            if (bullet.homingTimer <= 0)
            {
                bullet.homingTimer = 0;
                bullet.isHoming = false;
            }
        }

        if (bullet.fuse > 0)
        {
            bullet.speed *= MINE_DRAG;
            bullet.velocityX = std::cos(bullet.angle) * bullet.speed;
            bullet.velocityY = std::sin(bullet.angle) * bullet.speed;
            if (--bullet.fuse == 0)
            {
                const float mx = bullet.x;
                const float my = bullet.y;
                const Polarity mp = bullet.polarity;
                bullet.active = false;
                g_ShooterType = static_cast<int>(EnemyType::Heavy);
                // the burst has both colours, one bullet after the other: half of it can be absorbed, the other half has to be dodged
                {
                    const int count = bullet.burst > 0 ? bullet.burst : MINE_RING;
                    const float aim = std::atan2(player.y - my, player.x - mx);
                    const float spread = PI * 1.10f;
                    const Polarity other = mp == Polarity::Red ? Polarity::Blue : Polarity::Red;
                    const bool close = std::hypot(player.x - mx, player.y - my) < MINE_SAFE;
                    for (int k = 0; k < count; ++k)
                    {
                        const float offset = -spread * 0.5f + spread * static_cast<float>(k) / static_cast<float>(count > 1 ? count - 1 : 1);
                        if (close && std::fabs(offset) < MINE_GAP) continue; // (the gap where the ship is)
                        SpawnEnemyBullet(enemyBullets, enemyBulletCount, mx, my, aim + offset, MINE_RING_SPEED, k % 2 == 0 ? mp : other);
                    }
                }
                GameEffect::SpawnAbsorb(mx, my, 0.09f, mp);
                GameAudio::PlayAt(GameSound::EliteHit, mx);
                continue;
            }
        }

        bullet.x += bullet.velocityX;

        bullet.y += bullet.velocityY;

        if (bullet.x < -1.25f || bullet.x > 1.25f || bullet.y < -1.25f || bullet.y > 1.25f)
        {
            bullet.active = false;
        }
    }
}
} // namespace EnemyInternal
