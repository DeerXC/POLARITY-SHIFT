#pragma once

#include "game/GameTypes.h"

namespace GameEnemy
{
void Initialize(Enemy enemies[], int enemyCount, EnemyBullet enemyBullets[], int enemyBulletCount);

bool Spawn(Enemy enemies[], int enemyCount, EnemyType type, Polarity polarity, float spawnY, int groupId);

// Call first in every world step (render interpolation).
void BeginStep(Enemy enemies[], int enemyCount, EnemyBullet enemyBullets[], int enemyBulletCount);
void Update(Enemy enemies[], int enemyCount, EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player);

void Draw(const Enemy enemies[], int enemyCount);

void DrawBullets(const EnemyBullet enemyBullets[], int enemyBulletCount);

// EnemyBullet::owner, after the seven types of enemies: what fires without being an Enemy
constexpr int OWNER_TIDE = 7;    // a wall of the tide (game/Tide.h)
constexpr int OWNER_CRUISER = 8; // a turret of the cruiser (game/Cruiser.h)
bool SpawnFieldBullet(EnemyBullet enemyBullets[], int enemyBulletCount, float x, float y, float angle, float speed, Polarity polarity, int owner, int damage);

bool HasActiveEnemy(const Enemy enemies[], int enemyCount);
// Spawn the ELITE version of a turret / sniper / heavy / charger (its template: more life, a shield, a faster beat, a move of its own).
bool SpawnElite(Enemy enemies[], int enemyCount, EnemyType type, Polarity polarity, float spawnY, int groupId);
// The rail of an elite sniper is firing and touches the ship (its hurt box)?
bool RailHits(const Player& player, float hurtHalfHeight);
// The rails for the bot of the simulator: origin, angle (screen space), steps until it fires (0 = firing). Returns how many.
// the colour that the enemy shows: that of its next shot (a turret flips it before its third volley). This is the colour that a shot is compared with.
Polarity ShownPolarity(const Enemy& enemy);
bool CanBeHit(const Enemy& enemy);  // it is on the field and its middle is on the screen: nothing of the ship reaches an enemy that the player cannot see yet
bool IsBigShip(const Enemy& enemy); // heavy, turret, sniper, the rival, every elite
int GetRailsForSim(float* x0, float* y0, float* angle, int* framesUntil, int capacity);
// Test hook: false = a rival comes alone (the twin does not join). True by default.
void SetTwinEnabled(bool enabled);
// Name of the enemy type for the run log ("heavy", "scout", ...).
const char* OwnerName(int owner);

}
