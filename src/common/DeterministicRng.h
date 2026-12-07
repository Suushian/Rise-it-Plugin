#pragma once

#include <cstdint>

namespace riseit
{

// Platform-independent SplitMix64 PRNG (AD-15).
// Avoids std::uniform_real_distribution differences across MSVC / libstdc++ / libc++.
class SplitMix64 final
{
public:
    explicit constexpr SplitMix64(std::uint64_t seed) noexcept
        : state_(seed)
    {
    }

    constexpr std::uint64_t nextU64() noexcept
    {
        std::uint64_t z = (state_ += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    }

    // Uniform double in [0.0, 1.0) using exact top 53 bits.
    constexpr double nextDouble01() noexcept
    {
        return static_cast<double>(nextU64() >> 11) * (1.0 / 9007199254740992.0);
    }

    // Uniform double in [-1.0, 1.0).
    constexpr double nextDoubleSigned() noexcept
    {
        return nextDouble01() * 2.0 - 1.0;
    }

    // Uniform float in [-1.0f, 1.0f).
    constexpr float nextFloatSigned() noexcept
    {
        return static_cast<float>(nextDoubleSigned());
    }

private:
    std::uint64_t state_;
};

} // namespace riseit
