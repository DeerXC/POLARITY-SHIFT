// The tests start the engine again and again, and every start decodes all of the music. Here every file is decoded once: the real decoder (core/OggDecode.cpp) is built
// under the name DecodeFile (see the Makefile), and this Decode keeps its results.
#include "core/OggDecode.h"

#include <map>
#include <string>

namespace OggDecode
{
bool DecodeFile(const std::vector<std::uint8_t>& file, int& channels, int& sampleRate, std::vector<std::int16_t>& samples);

bool Decode(const std::vector<std::uint8_t>& file, int& channels, int& sampleRate, std::vector<std::int16_t>& samples)
{
    struct Decoded
    {
        bool ok = false;
        int channels = 0, sampleRate = 0;
        std::vector<std::int16_t> samples;
    };
    static std::map<std::string, Decoded> cache;
    const auto [it, isNew] = cache.try_emplace(std::string(file.begin(), file.end()));
    Decoded& d = it->second;
    if (isNew) d.ok = DecodeFile(file, d.channels, d.sampleRate, d.samples);
    channels = d.channels;
    sampleRate = d.sampleRate;
    samples = d.samples;
    return d.ok;
}
}
