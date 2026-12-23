#pragma once

// TimeFlow: how fast the time of the world runs. The ship stands in that time too, so whatever slows it takes the ship out of the hands of the player. Two things may do so:
//   Blow   a hit stop: the world stands still for a few frames at the moment of a heavy hit and is back at full speed RECOVER frames later. Sparks, debris and the shake go on (they run in the time of
//          the screen), so the stop looks like weight and not like a lost frame. Small ships do not stop the world.
//   Slow   slow motion: down to a speed, a hold, and back, each with a ramp. The picture and the music follow Slowness(). Only when the fight is decided (the last ship of a wave
//          falls) and there is nothing left to dodge.
// What the player does (a switch, a dodge) and what an enemy begins never touches the time.
// The world still moves in whole steps of 1/60 s, only less often. Its time is a fraction between two steps and the drawing follows that fraction (GameTimer::Blend), so
// slow motion has a new picture in every frame of the display.
namespace TimeFlow
{
void Reset();
void Blow(int freezeFrames);
void Slow(float speed, int holdFrames, int recoverFrames);
bool Step(float menuSpeed = 1.0f); // once per frame of the logic: true when the world takes a step. menuSpeed: the module pick stops the world, too
float Slowness();                  // 0 = normal speed, 1 = the middle of a slow motion (a hit stop does not count)
}
