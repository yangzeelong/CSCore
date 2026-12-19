#include "bbcore/encoding/Hash.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <unordered_map>

using namespace bbcore::encoding;

namespace {

struct PairKey {
    int a;
    std::string b;

    bool operator==(const PairKey& rhs) const { return a == rhs.a && b == rhs.b; }
};

struct PairKeyHash {
    std::size_t operator()(const PairKey& k) const {
        std::size_t seed = 0;
        hashCombine(seed, k.a);
        hashCombine(seed, k.b);
        return seed;
    }
};

}  // namespace

TEST(HashTest, Fnv1aStandardVectors) {
    EXPECT_EQ(fnv1a32(""), 0x811c9dc5u);
    EXPECT_EQ(fnv1a32("a"), 0xe40c292cu);
    EXPECT_EQ(fnv1a32("foobar"), 0xbf9cf968u);

    EXPECT_EQ(fnv1a64(""), 0xcbf29ce484222325ULL);
    EXPECT_EQ(fnv1a64("a"), 0xaf63dc4c8601ec8cULL);
    EXPECT_EQ(fnv1a64("foobar"), 0x85944171f73967e8ULL);
}

TEST(HashTest, Crc32CheckValueAndIncremental) {
    // Standard IEEE 802.3 CRC-32 check value for "123456789" is 0xCBF43926.
    EXPECT_EQ(crc32("123456789"), 0xCBF43926u);
    EXPECT_EQ(crc32(""), 0x00000000u);

    std::uint32_t partial = crc32Update(0u, "1234", 4);
    std::uint32_t combined = crc32Update(partial, "56789", 5);
    EXPECT_EQ(combined, 0xCBF43926u);
}

TEST(HashTest, HashCombineForUnorderedMapKey) {
    std::unordered_map<PairKey, int, PairKeyHash> table;
    table[{1, "alpha"}] = 10;
    table[{2, "beta"}] = 20;
    table[{1, "beta"}] = 30;

    EXPECT_EQ(table.size(), 3u);
    EXPECT_EQ((table[{1, "alpha"}]), 10);
    EXPECT_EQ((table[{2, "beta"}]), 20);
    EXPECT_EQ((table[{1, "beta"}]), 30);
}
