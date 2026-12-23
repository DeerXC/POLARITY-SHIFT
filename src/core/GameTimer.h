#pragma once

namespace GameTimer
{
void Initialize();
void BeginFrame();
bool ShouldUpdate();
void ConsumeUpdate();

// ---- frame statistics for the FPS overlay (Settings: SHOW FPS, or F3) ----------------------------------------------------
// Call StatsFrameBegin() at the top of every loop iteration, StatsBeforePresent() right before Present, StatsFrameEnd() after it.
struct FrameStats
{
    float fps = 0.0f;             // presented frames per second
    float avgMs = 0.0f;           // average time between two frames
    float maxMs = 0.0f;           // the longest frame of the last half second (a stutter shows up here)
    float cpuMs = 0.0f;           // time the CPU needed to build a frame (update + draw calls), without waiting for the display
    float updatesPerFrame = 0.0f; // 60 Hz update steps per presented frame
};
// ---- render interpolation ---------------------------------------------------------------------------------------------------
// The game logic runs in fixed steps of 1/60 s, the screen is drawn as often as the display allows (100, 144 ... frames per second).
// Without interpolation every position would be drawn as it was after the last step: on a 144 Hz display a bullet then stands still for
// one frame and jumps in the next. With interpolation an object is drawn between where it was one step ago and where it is now:
//     drawn = previous + (current - previous) * RenderAlpha()
// The world can run slower than the clock (hit stop, slow motion: game/TimeFlow). Its alpha is then at + speed * RenderAlpha(): `at` is how far the time of the world has come since
// the position before the last step, `speed` what this step of the clock adds. In slow motion it can pass 1 for a moment: the drawing goes on in a straight line until the next step.
float RenderAlpha();                                    // 0..1: how far the time has come between the last step and the next one
void SetWorldTime(float at, float speed, bool stepped); // TimeFlow::Step, once per step of the clock (stepped: the world has moved on by one step)
void HoldWorld();                                       // Game_Update, at the start of every step: the world stands still unless TimeFlow moves it (pause, menus)
void SetBackgroundAdvanced(bool advanced);              // the same for the scrolling background (GameBackground::Update)
float Blend(float previous, float current);             // a position of the world (ship, bullets, enemies, boss)
float WorldTime();       // the steps of the world so far, with the fraction: the clock of every animation in it (never count drawn frames: their rate is the display's)
float BackgroundAlpha(); // the background moves on its own (menus), or with the world

// The frame rate cap of the settings (GameSettings: fpsCap): waits until a frame has lasted 1 / cap seconds - a sleep for the first part, a short spin for the
// last 1.5 ms, so the frames are even. Call it once per loop, after Present. Does nothing with no cap.
void LimitFrameRate();

void StatsFrameBegin();
void StatsBeforePresent();
void StatsFrameEnd();
FrameStats GetStats(); // refreshed twice a second
}
