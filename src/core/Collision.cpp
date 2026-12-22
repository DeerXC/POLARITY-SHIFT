#include "core/Collision.h"

#include <cmath>

bool Collision::CheckAABB(float ax, float ay, float aHalfWidth, float aHalfHeight, float bx, float by, float bHalfWidth, float bHalfHeight)
{
    const float distanceX = std::fabs(ax - bx);

    const float distanceY = std::fabs(ay - by);

    const float limitX = aHalfWidth + bHalfWidth;

    const float limitY = aHalfHeight + bHalfHeight;

    return distanceX <= limitX && distanceY <= limitY;
}

bool Collision::ReachesAABB(float x, float y, float vx, float vy, float halfWidth, float halfHeight, float targetX, float targetY, float targetHalfWidth, float targetHalfHeight,
                            int steps)
{
    for (int k = 0; k <= steps; ++k)
    {
        const float t = static_cast<float>(k);
        if (CheckAABB(x + vx * t, y + vy * t, halfWidth, halfHeight, targetX, targetY, targetHalfWidth, targetHalfHeight)) return true;
    }
    return false;
}
