#pragma once

// How hard something is. Every shake of the game is one of these four, so the hand learns the size of a thing (the pad rumbles with it):
//   Tick   a small ship falls, a beam starts, a plate breaks
//   Blow   a big ship falls, the ship is hit, a drone or a part of the boss breaks
//   Heavy  an elite or a rival falls, the piercing beam, a hard hit, the next phase of the boss
//   Huge   the end of the boss
enum class Shake
{
    None,
    Tick,
    Blow,
    Heavy,
    Huge
};

// Camera shake for hits and explosions. The strongest request wins while a shake is running.
namespace ScreenShake
{
void Start(Shake shake);
void Update(); // once per game update
void Apply();  // before drawing the world: moves the camera, or clears the offset when no shake is running
void Reset();
}
