#pragma once

// The limiter on the output. The sum of the voices must never clip: a clipped sum sounds harsh, and the louder the fight the harsher. The work is
// AudioLogic::LookaheadLimiter (tested in tools/audio/test_audio_logic.cpp); this is the shell that XAudio2 wants, an XAPO on the mastering voice. It delays the sound by
// 1.5 ms and does nothing at all under the ceiling.

#include <Windows.h>
#include <xaudio2.h>

namespace AudioLimiter
{
bool Attach(IXAudio2MasteringVoice* voice, UINT32 channels);
}
