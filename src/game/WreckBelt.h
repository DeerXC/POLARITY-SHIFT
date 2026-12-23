#pragma once

// WreckBelt: the scenery of wave 3, the remains of a fleet in three layers. A dead cruiser far behind, pieces of hull in the middle, dark plates that pass close to the camera along the
// upper and lower edge. The pieces that the ship can touch are drawn with the same shapes, but bright and with a hard lit edge (game/Wrecks.h). Nothing here touches the game.
namespace WreckBelt
{
struct Hulk // one broken piece of a ship
{
    float x, y, radius, angle; // radius in x units, angle in screen space
    int seed;                  // its shape
    float tone;                // brightness of the plates
    float alpha;
    float rim;   // the light on its edges
    float hurt;  // 0 whole .. 1 about to break: cracks
    float flash; // white, it was hit
};

void Reset();
void Approach(); // the wave begins: the belt comes nearer
void Pass();     // the ship leaves it: everything rushes past
void Update();
void Flash(float x, float y); // a cell has burst here
void Draw();                  // behind the fight
void DrawFlashes();           // the light of the blasts
void DrawHulk(const Hulk& hulk);
}
