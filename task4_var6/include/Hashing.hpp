#pragma once
// Простые некриптографические хеши для строк (стабильные, не зависят от платформы).
#include <cstdint>
#include <string>

namespace structure 
{

    constexpr std::uint64_t kFnvBasis = 0xcbf29ce484222325ULL;

    inline std::uint64_t fnv1a64(const std::string& s, std::uint64_t basis = kFnvBasis) 
    {
        std::uint64_t h = basis;
        for (unsigned char c : s) {
            h ^= c;
            h *= 0x100000001b3ULL;
        }
        return h;
    }

    // Финализатор splitmix64: перемешивает биты, чтобы остаток от деления был равномерным.
    inline std::uint64_t mix64(std::uint64_t x) 
    {
        x += 0x9e3779b97f4a7c15ULL;
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
        return x ^ (x >> 31);
    }

}