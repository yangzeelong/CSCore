#include <cscore/stdx/Unit.hpp>

#include <gtest/gtest.h>

#include <set>

TEST(UnitTest, ComparesEqual) {
    cs::Unit a;
    cs::Unit b;

    EXPECT_TRUE(a == b);
    EXPECT_FALSE(a != b);
    EXPECT_FALSE(a < b);
    EXPECT_FALSE(a > b);
    EXPECT_TRUE(a <= b);
    EXPECT_TRUE(a >= b);
}

TEST(UnitTest, IsUsableAsMapValue) {
    std::set<cs::Unit> units;
    units.insert(cs::Unit{});
    units.insert(cs::Unit{});

    EXPECT_EQ(1u, units.size());
}
