#pragma once

#include <cstdint>
#include <vector>

// Decodes an Ogg Vorbis file (all of it, in memory) into 16 bit PCM, interleaved. The music of the game is shipped as .ogg, about a seventh of the size of the .wav, and
// decoded once at the start of the game. The decoder is stb_vorbis (public domain, src/third_party/stb_vorbis.c).
namespace OggDecode
{
bool Decode(const std::vector<std::uint8_t>& file, int& channels, int& sampleRate, std::vector<std::int16_t>& samples);
}
