#pragma once

// Reads the sound files of the game into memory: 16 bit PCM, one or two channels, from a .wav or from the .ogg that is next to it.

#include <Windows.h>

#include <cstdint>
#include <string>
#include <vector>

namespace AudioFiles
{
struct Pcm
{
    std::vector<std::uint8_t> data;
    std::uint32_t frames = 0;
};

// name.wav, or name.ogg in its place when there is one (OggDecode.h): the same PCM in memory, frame for frame. The music is shipped as .ogg, a tenth of the size.
// False: the file is missing or has another format; the sound then stays silent.
bool Load(const std::string& wavName, WAVEFORMATEX& format, Pcm& pcm);

// The frame a track loops from (assets/audio/bgm/loops.txt: "title<TAB>frames"): the part before it plays once. 0 = the whole file loops.
std::uint32_t FindLoopBegin(const std::string& baseName);
} // namespace AudioFiles
