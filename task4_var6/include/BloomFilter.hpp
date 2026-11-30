#pragma once
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>
#include "Hashing.hpp"

namespace structure 
{

    class BloomFilter {
    public:
        BloomFilter(std::size_t m, std::size_t d) 
            : m_(m)
            , d_(d)
            , bits_((m + 7) / 8, 0) 
        {
            if (m == 0) throw std::invalid_argument("m must be > 0");
            if (d < 1) throw std::invalid_argument("d must be >= 1");
        }

        void add(const std::string& key) 
        {
            std::uint64_t h1, h2;
            hashes(key, h1, h2);
            for (std::size_t i = 0; i < d_; ++i) {
                std::size_t pos = position(h1, h2, i);
                bits_[pos >> 3] |= static_cast<std::uint8_t>(1u << (pos & 7));
            }
        }

        bool might_contain(const std::string& key) const 
        {
            std::uint64_t h1, h2;
            hashes(key, h1, h2);
            for (std::size_t i = 0; i < d_; ++i) {
                std::size_t pos = position(h1, h2, i);
                if (!(bits_[pos >> 3] & (1u << (pos & 7)))) return false;
            }
            return true;
        }

        std::size_t memory_bytes() const { return bits_.size(); }

    private:
        static void hashes(const std::string& key, std::uint64_t& h1, std::uint64_t& h2) 
        {
            h1 = mix64(fnv1a64(key, 0x84222325cbf29ce4ULL));
            h2 = mix64(fnv1a64(key, 0x9e3779b97f4a7c15ULL)) | 1;  // нечётный шаг
        }

        std::size_t position(std::uint64_t h1, std::uint64_t h2, std::size_t i) const 
        {
            return static_cast<std::size_t>((h1 + i * h2) % m_); // хэширование Кирша-Миценмахера
        }

        std::size_t m_;
        std::size_t d_;
        std::vector<std::uint8_t> bits_;
    };

}