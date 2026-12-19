#pragma once

#include "bbcore/stdx/StringView.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>

namespace bbcore {
namespace encoding {

// 32-bit FNV-1a non-cryptographic hash.
inline std::uint32_t fnv1a32(const void* data, std::size_t size) noexcept {
    constexpr std::uint32_t kOffsetBasis = 2166136261u;
    constexpr std::uint32_t kPrime = 16777619u;
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    std::uint32_t hash = kOffsetBasis;
    for (std::size_t i = 0; i < size; ++i) {
        hash ^= bytes[i];
        hash *= kPrime;
    }
    return hash;
}

inline std::uint32_t fnv1a32(StringView text) noexcept {
    return fnv1a32(text.data(), text.size());
}

// 64-bit FNV-1a non-cryptographic hash.
inline std::uint64_t fnv1a64(const void* data, std::size_t size) noexcept {
    constexpr std::uint64_t kOffsetBasis = 14695981039346656037ULL;
    constexpr std::uint64_t kPrime = 1099511628211ULL;
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    std::uint64_t hash = kOffsetBasis;
    for (std::size_t i = 0; i < size; ++i) {
        hash ^= bytes[i];
        hash *= kPrime;
    }
    return hash;
}

inline std::uint64_t fnv1a64(StringView text) noexcept {
    return fnv1a64(text.data(), text.size());
}

// Incremental IEEE 802.3 CRC-32 (polynomial 0xEDB88320).
// Pass `previousCrc = 0` for the first chunk.
inline std::uint32_t crc32Update(std::uint32_t previousCrc,
                                 const void* data,
                                 std::size_t size) noexcept {
    constexpr std::uint32_t kPoly = 0xEDB88320u;
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    std::uint32_t crc = ~previousCrc;
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; ++bit) {
            const std::uint32_t mask = static_cast<std::uint32_t>(0u - (crc & 1u));
            crc = (crc >> 1) ^ (kPoly & mask);
        }
    }
    return ~crc;
}

inline std::uint32_t crc32(const void* data, std::size_t size) noexcept {
    return crc32Update(0u, data, size);
}

inline std::uint32_t crc32(StringView text) noexcept {
    return crc32(text.data(), text.size());
}

// Combines a value's std::hash into an existing seed (64-bit golden ratio
// mixing, analogous to boost::hash_combine).
template <typename T>
inline void hashCombine(std::size_t& seed, const T& value) noexcept(
    noexcept(std::hash<T>{}(value))) {
    const std::size_t h = std::hash<T>{}(value);
    seed ^= h + static_cast<std::size_t>(0x9e3779b97f4a7c15ULL) + (seed << 6) + (seed >> 2);
}

}  // namespace encoding
}  // namespace bbcore
