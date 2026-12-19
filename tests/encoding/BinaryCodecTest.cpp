#include "bbcore/encoding/BinaryCodec.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

using bbcore::Bytes;
using bbcore::BytesMut;
using bbcore::encoding::ByteReader;
using bbcore::encoding::ByteWriter;

TEST(BinaryCodecTest, EndianIntegersAndFloatsRoundTrip) {
    ByteWriter writer;
    writer.writeU8(0xABu);
    writer.writeU16BE(0x1234u);
    writer.writeU16LE(0x5678u);
    writer.writeU32BE(0x11223344u);
    writer.writeU32LE(0x55667788u);
    writer.writeU64BE(0x0102030405060708ULL);
    writer.writeU64LE(0x1112131415161718ULL);
    writer.writeI16BE(-1234);
    writer.writeI32LE(-987654);
    writer.writeI64BE(-1234567890123LL);
    writer.writeF32BE(3.5f);
    writer.writeF64LE(-123.75);
    writer.writeString("bbcore");

    Bytes frozen = writer.freeze();
    // Verify big-endian wire order explicitly for the first 3 bytes.
    ASSERT_GE(frozen.size(), 3u);
    EXPECT_EQ(frozen[0], 0xABu);
    EXPECT_EQ(frozen[1], 0x12u);
    EXPECT_EQ(frozen[2], 0x34u);

    ByteReader reader(frozen);
    EXPECT_EQ(reader.readU8().unwrap(), 0xABu);
    EXPECT_EQ(reader.readU16BE().unwrap(), 0x1234u);
    EXPECT_EQ(reader.readU16LE().unwrap(), 0x5678u);
    EXPECT_EQ(reader.readU32BE().unwrap(), 0x11223344u);
    EXPECT_EQ(reader.readU32LE().unwrap(), 0x55667788u);
    EXPECT_EQ(reader.readU64BE().unwrap(), 0x0102030405060708ULL);
    EXPECT_EQ(reader.readU64LE().unwrap(), 0x1112131415161718ULL);
    EXPECT_EQ(reader.readI16BE().unwrap(), -1234);
    EXPECT_EQ(reader.readI32LE().unwrap(), -987654);
    EXPECT_EQ(reader.readI64BE().unwrap(), -1234567890123LL);
    EXPECT_FLOAT_EQ(reader.readF32BE().unwrap(), 3.5f);
    EXPECT_DOUBLE_EQ(reader.readF64LE().unwrap(), -123.75);
    EXPECT_EQ(reader.readString(6).unwrap(), "bbcore");
    EXPECT_TRUE(reader.empty());
    EXPECT_TRUE(reader.readU8().isErr());
}

TEST(BinaryCodecTest, VarintUnsignedAndZigZagSigned) {
    const std::uint64_t unsignedCases[] = {
        0ULL,
        1ULL,
        127ULL,
        128ULL,
        16383ULL,
        16384ULL,
        0xFFFFFFFFULL,
        std::numeric_limits<std::uint64_t>::max(),
    };
    const std::int64_t signedCases[] = {
        0LL,
        -1LL,
        1LL,
        -2LL,
        2LL,
        -64LL,
        64LL,
        std::numeric_limits<std::int64_t>::min(),
        std::numeric_limits<std::int64_t>::max(),
    };

    BytesMut external;
    ByteWriter writer(external);
    for (std::uint64_t v : unsignedCases) {
        writer.writeVarintU64(v);
    }
    for (std::int64_t v : signedCases) {
        writer.writeVarintI64(v);
    }

    Bytes frozen = external.freeze();
    ByteReader reader(frozen);
    for (std::uint64_t expected : unsignedCases) {
        auto res = reader.readVarintU64();
        ASSERT_TRUE(res.isOk());
        EXPECT_EQ(res.unwrap(), expected);
    }
    for (std::int64_t expected : signedCases) {
        auto res = reader.readVarintI64();
        ASSERT_TRUE(res.isOk());
        EXPECT_EQ(res.unwrap(), expected);
    }
    EXPECT_TRUE(reader.empty());
}

TEST(BinaryCodecTest, TruncatedAndOverflowVarintErrors) {
    // Truncated varint (MSB set on final byte)
    const std::uint8_t truncated[] = {0x80u, 0x80u};
    ByteReader r1(truncated, sizeof(truncated));
    EXPECT_TRUE(r1.readVarintU64().isErr());
    EXPECT_EQ(r1.position(), 0u);  // Position rolled back on error

    // 10th byte with bits beyond bit 0 -> overflow
    const std::uint8_t overflow[] = {
        0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0x02u};
    ByteReader r2(overflow, sizeof(overflow));
    EXPECT_TRUE(r2.readVarintU64().isErr());
    EXPECT_EQ(r2.position(), 0u);

    // Zero-length reads on empty/null buffer must not pass nullptr to memcpy/string.
    ByteReader emptyReader(Bytes{});
    auto emptyVec = emptyReader.readBytes(0);
    ASSERT_TRUE(emptyVec.isOk());
    EXPECT_TRUE(emptyVec.unwrap().empty());
    auto emptyStr = emptyReader.readString(0);
    ASSERT_TRUE(emptyStr.isOk());
    EXPECT_TRUE(emptyStr.unwrap().empty());
    EXPECT_TRUE(emptyReader.readBytes(1).isErr());
    EXPECT_TRUE(emptyReader.readString(1).isErr());
}
