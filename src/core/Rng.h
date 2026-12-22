#pragma once

#include <cstdint>

// The random numbers of the game logic (waves, attacks, cards). Not std::rand(): that one is a different generator on every platform, and the one of Windows starts nearly the
// same for neighbouring seeds (run 7 and run 8 of a measurement opened with the same formation). Here the same seed is the same game everywhere, and every seed is a new one.
// The art and the audio have their own numbers, so a particle never changes a wave.
namespace Rng
{
inline std::uint64_t g_State = 0x9E3779B97F4A7C15ull;

// splitmix64: every bit of the seed changes every bit of the result
inline std::uint64_t Mix(std::uint64_t x)
{
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

inline void Seed(std::uint64_t seed)
{
    g_State = Mix(seed + 0x9E3779B97F4A7C15ull);
}

// 0 .. 2^31 - 1, used like std::rand(): Next() % n
inline int Next()
{
    g_State += 0x9E3779B97F4A7C15ull;
    return static_cast<int>(Mix(g_State) >> 33);
}
}
