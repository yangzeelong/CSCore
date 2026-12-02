#include <cscore/stdx/SharedStr.hpp>

#include <gtest/gtest.h>

#include <string>
#include <unordered_set>

TEST(SharedStrTest, CopyOwnsText) {
    cscore::SharedStr text = cscore::SharedStr::Copy(std::string("hello"));

    EXPECT_EQ(5u, text.size());
    EXPECT_FALSE(text.empty());
    EXPECT_EQ("hello", text.toString());
}

TEST(SharedStrTest, FromLiteral) {
    cscore::SharedStr text = cscore::SharedStr::From("literal");

    EXPECT_EQ("literal", text.toString());
}

TEST(SharedStrTest, CloneSharesStorage) {
    cscore::SharedStr text = cscore::SharedStr::From("payload");
    cscore::SharedStr clone = text.clone();

    EXPECT_EQ(text.data(), clone.data());
    EXPECT_EQ(text, clone);
}

TEST(SharedStrTest, SliceSharesStorage) {
    cscore::SharedStr text = cscore::SharedStr::From("abcdef");
    cscore::SharedStr slice = text.slice(2, 3);

    EXPECT_EQ(3u, slice.size());
    EXPECT_EQ(text.data() + 2, slice.data());
    EXPECT_EQ("cde", slice.toString());
}

TEST(SharedStrTest, ComparesAgainstString) {
    cscore::SharedStr text = cscore::SharedStr::From("compare");

    EXPECT_EQ(std::string("compare"), text);
    EXPECT_TRUE(text == std::string("compare"));
    EXPECT_TRUE(text != std::string("other"));

    const cscore::SharedStr empty;
    EXPECT_TRUE(empty.empty());
    EXPECT_EQ(std::string(), empty);
}

TEST(SharedStrTest, HashesByContent) {
    cscore::SharedStr first = cscore::SharedStr::From("key");
    cscore::SharedStr second = cscore::SharedStr::Copy(std::string("ke") + "y");

    std::unordered_set<cscore::SharedStr, cscore::SharedStrHash> values;
    values.insert(first);
    values.insert(second);

    EXPECT_EQ(1u, values.size());
    EXPECT_EQ(first, second);
}

TEST(SharedStrTest, OwnedMovesText) {
    std::string source = "owned";
    cscore::SharedStr text = cscore::SharedStr::Owned(std::move(source));

    EXPECT_EQ("owned", text.toString());
}
