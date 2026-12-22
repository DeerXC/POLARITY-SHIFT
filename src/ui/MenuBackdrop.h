#pragma once

// What GameMenuUi.cpp needs from the backdrop (MenuBackdrop.cpp). The screens use GameMenuUi.h: SetStage, DrawBackdrop, SetBackdropPolarity ...
namespace MenuBackdrop
{
// once per rendered frame; dt in 60 Hz frames
void BeginFrame(float dt);

// how much of the picture is red: 0 = blue wins, 1 = red wins (it moves from one to the other in 12 steps)
float RedShare();
}
