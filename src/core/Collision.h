#pragma once

namespace Collision
{
bool CheckAABB(float ax, float ay, float aHalfWidth, float aHalfHeight, float bx, float by, float bHalfWidth, float bHalfHeight);
// Does a box that moves by (vx, vy) every step touch a box that stands still within `steps` steps (now counts too)?
bool ReachesAABB(float x, float y, float vx, float vy, float halfWidth, float halfHeight, float targetX, float targetY, float targetHalfWidth, float targetHalfHeight, int steps);
}
