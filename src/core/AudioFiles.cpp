#include "core/AudioFiles.h"

#include "core/OggDecode.h"

#include <cstdlib>
#include <cstring>
#include <fstream>

namespace
{
bool FourCC(const char value[4], char a, char b, char c, char d)
{
    return value[0] == a && value[1] == b && value[2] == c && value[3] == d;
}

bool LoadOggInstead(const std::string& wavName, WAVEFORMATEX& format, AudioFiles::Pcm& pcm)
{
    if (wavName.size() < 5 || wavName.compare(wavName.size() - 4, 4, ".wav") != 0) return false;
    std::ifstream file(wavName.substr(0, wavName.size() - 4) + ".ogg", std::ios::binary | std::ios::ate);
    if (!file.is_open()) return false;
    const std::streamoff size = file.tellg();
    if (size <= 0 || size > 0x7FFFFFFF) return false;
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    file.seekg(0, std::ios::beg);
    if (!file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size))) return false;
    int channels = 0;
    int rate = 0;
    std::vector<std::int16_t> samples;
    if (!OggDecode::Decode(bytes, channels, rate, samples) || channels < 1 || channels > 2 || rate <= 0) return false;
    const std::size_t frames = samples.size() / static_cast<std::size_t>(channels);
    if (frames == 0) return false;
    format = WAVEFORMATEX{};
    format.wFormatTag = 1; // PCM
    format.nChannels = static_cast<decltype(format.nChannels)>(channels);
    format.nSamplesPerSec = static_cast<decltype(format.nSamplesPerSec)>(rate);
    format.wBitsPerSample = 16;
    format.nBlockAlign = static_cast<decltype(format.nBlockAlign)>(channels * 2);
    format.nAvgBytesPerSec = static_cast<decltype(format.nAvgBytesPerSec)>(rate * channels * 2);
    pcm.data.resize(frames * static_cast<std::size_t>(channels) * 2);
    std::memcpy(pcm.data.data(), samples.data(), pcm.data.size());
    pcm.frames = static_cast<std::uint32_t>(frames);
    return true;
}
}

bool AudioFiles::Load(const std::string& fileName, WAVEFORMATEX& format, Pcm& pcm)
{
    if (LoadOggInstead(fileName, format, pcm)) return true;
    std::ifstream file(fileName, std::ios::binary);
    if (!file.is_open()) return false;
    char riffId[4]{};
    std::uint32_t riffSize = 0;
    char waveId[4]{};
    file.read(riffId, 4);
    file.read(reinterpret_cast<char*>(&riffSize), sizeof(riffSize));
    file.read(waveId, 4);
    if (file.fail() || !FourCC(riffId, 'R', 'I', 'F', 'F') || !FourCC(waveId, 'W', 'A', 'V', 'E')) return false;
    bool formatFound = false;
    bool dataFound = false;
    while (file.good() && (!formatFound || !dataFound))
    {
        char chunkId[4]{};
        std::uint32_t chunkSize = 0;
        file.read(chunkId, 4);
        file.read(reinterpret_cast<char*>(&chunkSize), sizeof(chunkSize));
        if (file.fail()) break;
        if (FourCC(chunkId, 'f', 'm', 't', ' '))
        {
            if (chunkSize < 16) return false;
            std::vector<std::uint8_t> buffer(chunkSize);
            file.read(reinterpret_cast<char*>(buffer.data()), chunkSize);
            if (file.fail()) return false;
            ZeroMemory(&format, sizeof(WAVEFORMATEX));
            CopyMemory(&format, buffer.data(), chunkSize < sizeof(WAVEFORMATEX) ? chunkSize : sizeof(WAVEFORMATEX));
            if (format.wFormatTag != WAVE_FORMAT_PCM || format.wBitsPerSample != 16) return false;
            if (format.nChannels < 1 || format.nChannels > 2 || format.nBlockAlign == 0) return false;
            format.cbSize = 0;
            formatFound = true;
        }
        else if (FourCC(chunkId, 'd', 'a', 't', 'a'))
        {
            pcm.data.resize(chunkSize);
            file.read(reinterpret_cast<char*>(pcm.data.data()), chunkSize);
            if (file.fail()) return false;
            dataFound = true;
        }
        else
        {
            file.seekg(chunkSize, std::ios::cur);
        }
        if (chunkSize % 2 != 0) file.seekg(1, std::ios::cur);
    }
    if (!formatFound || !dataFound || pcm.data.empty()) return false;
    pcm.frames = static_cast<std::uint32_t>(pcm.data.size() / format.nBlockAlign);
    return pcm.frames > 0;
}

std::uint32_t AudioFiles::FindLoopBegin(const std::string& baseName)
{
    std::ifstream file("assets/audio/bgm/loops.txt");
    std::string line;
    while (std::getline(file, line))
    {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t tab = line.find('\t');
        if (tab == std::string::npos || line[0] == '#') continue;
        std::string key = line.substr(0, tab);
        if (key.size() > 4 && key.compare(key.size() - 4, 4, ".wav") == 0) key.resize(key.size() - 4); // (a line may name the file with its extension)
        if (key == baseName) return static_cast<std::uint32_t>(std::strtoul(line.c_str() + tab + 1, nullptr, 10));
    }
    return 0;
}
