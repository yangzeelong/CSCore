#include <bbcore/collections/Bytes.hpp>

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

TEST(BytesTest, CopyOwnsPayload) {
    const std::string source = "hello bytes";
    bbcore::Bytes bytes = bbcore::Bytes::Copy(source);

    EXPECT_EQ(source.size(), bytes.size());
    EXPECT_FALSE(bytes.empty());
    EXPECT_EQ(0, std::memcmp(source.data(), bytes.data(), source.size()));
    EXPECT_EQ(source, bytes.toString());
}

TEST(BytesTest, CloneSharesStorage) {
    bbcore::Bytes bytes = bbcore::Bytes::Copy(std::string("payload"));
    bbcore::Bytes clone = bytes.clone();

    EXPECT_EQ(bytes.data(), clone.data());
    EXPECT_EQ(bytes, clone);
}

TEST(BytesTest, SliceSharesStorage) {
    bbcore::Bytes bytes = bbcore::Bytes::Copy(std::string("abcdef"));
    bbcore::Bytes slice = bytes.slice(2, 3);

    EXPECT_EQ(3u, slice.size());
    EXPECT_EQ(bytes.data() + 2, slice.data());
    EXPECT_EQ("cde", slice.toString());

    bbcore::Bytes empty = bytes.slice(6, 0);
    EXPECT_TRUE(empty.empty());
}

TEST(BytesTest, ToVectorCopies) {
    bbcore::Bytes bytes = bbcore::Bytes::Copy(std::string("copy"));
    std::vector<std::uint8_t> copy = bytes.toVector();

    EXPECT_EQ(4u, copy.size());
    EXPECT_EQ('c', copy[0]);
    EXPECT_EQ('y', copy[3]);
}

TEST(BytesTest, EqualityComparesContent) {
    const auto first = bbcore::Bytes::Copy(std::string("same"));
    const auto second = bbcore::Bytes::Copy(std::string("same"));
    const auto other = bbcore::Bytes::Copy(std::string("other"));

    EXPECT_EQ(first, second);
    EXPECT_NE(first, other);

    const bbcore::Bytes empty;
    const bbcore::Bytes emptyCopy;

    EXPECT_EQ(empty, emptyCopy);
    EXPECT_NE(empty, first);
}

TEST(BytesMutTest, AppendAndFreeze) {
    bbcore::BytesMut buffer;
    buffer.append("abc", 3);
    buffer.append("de", 2);

    EXPECT_EQ(5u, buffer.size());

    bbcore::Bytes bytes = buffer.freeze();

    EXPECT_EQ("abcde", bytes.toString());
    EXPECT_TRUE(buffer.empty());
    EXPECT_EQ(0u, buffer.size());
}

TEST(BytesMutTest, ResizeAndCopy) {
    bbcore::BytesMut buffer(16);
    buffer.resize(4);
    buffer.data()[0] = 'x';

    EXPECT_EQ(4u, buffer.size());

    bbcore::Bytes bytes = buffer.copyToBytes();
    EXPECT_EQ(4u, bytes.size());
    EXPECT_EQ('x', bytes.toString()[0]);
}

TEST(BytesMutTest, FreezeSharesWithoutCopy) {
    bbcore::BytesMut buffer;
    buffer.append("keep", 4);
    const std::uint8_t* raw = buffer.data();

    bbcore::Bytes bytes = buffer.freeze();

    EXPECT_EQ("keep", bytes.toString());
    EXPECT_EQ(raw, bytes.data());
}
