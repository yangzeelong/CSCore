#include <cscore/collections/Bytes.hpp>

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

TEST(BytesTest, CopyOwnsPayload) {
    const std::string source = "hello bytes";
    cs::Bytes bytes = cs::Bytes::Copy(source);

    EXPECT_EQ(source.size(), bytes.size());
    EXPECT_FALSE(bytes.empty());
    EXPECT_EQ(0, std::memcmp(source.data(), bytes.data(), source.size()));
    EXPECT_EQ(source, bytes.toString());
}

TEST(BytesTest, CloneSharesStorage) {
    cs::Bytes bytes = cs::Bytes::Copy(std::string("payload"));
    cs::Bytes clone = bytes.clone();

    EXPECT_EQ(bytes.data(), clone.data());
    EXPECT_EQ(bytes, clone);
}

TEST(BytesTest, SliceSharesStorage) {
    cs::Bytes bytes = cs::Bytes::Copy(std::string("abcdef"));
    cs::Bytes slice = bytes.slice(2, 3);

    EXPECT_EQ(3u, slice.size());
    EXPECT_EQ(bytes.data() + 2, slice.data());
    EXPECT_EQ("cde", slice.toString());

    cs::Bytes empty = bytes.slice(6, 0);
    EXPECT_TRUE(empty.empty());
}

TEST(BytesTest, ToVectorCopies) {
    cs::Bytes bytes = cs::Bytes::Copy(std::string("copy"));
    std::vector<std::uint8_t> copy = bytes.toVector();

    EXPECT_EQ(4u, copy.size());
    EXPECT_EQ('c', copy[0]);
    EXPECT_EQ('y', copy[3]);
}

TEST(BytesTest, EqualityComparesContent) {
    const auto first = cs::Bytes::Copy(std::string("same"));
    const auto second = cs::Bytes::Copy(std::string("same"));
    const auto other = cs::Bytes::Copy(std::string("other"));

    EXPECT_EQ(first, second);
    EXPECT_NE(first, other);

    const cs::Bytes empty;
    const cs::Bytes emptyCopy;

    EXPECT_EQ(empty, emptyCopy);
    EXPECT_NE(empty, first);
}

TEST(BytesMutTest, AppendAndFreeze) {
    cs::BytesMut buffer;
    buffer.append("abc", 3);
    buffer.append("de", 2);

    EXPECT_EQ(5u, buffer.size());

    cs::Bytes bytes = buffer.freeze();

    EXPECT_EQ("abcde", bytes.toString());
    EXPECT_TRUE(buffer.empty());
    EXPECT_EQ(0u, buffer.size());
}

TEST(BytesMutTest, ResizeAndCopy) {
    cs::BytesMut buffer(16);
    buffer.resize(4);
    buffer.data()[0] = 'x';

    EXPECT_EQ(4u, buffer.size());

    cs::Bytes bytes = buffer.copyToBytes();
    EXPECT_EQ(4u, bytes.size());
    EXPECT_EQ('x', bytes.toString()[0]);
}

TEST(BytesMutTest, FreezeSharesWithoutCopy) {
    cs::BytesMut buffer;
    buffer.append("keep", 4);
    const std::uint8_t* raw = buffer.data();

    cs::Bytes bytes = buffer.freeze();

    EXPECT_EQ("keep", bytes.toString());
    EXPECT_EQ(raw, bytes.data());
}
