#include <cscore/stdx/Unit.hpp>

#include <gtest/gtest.h>

#include <set>

TEST(UnitTest, ComparesEqual) {
    cscore::Unit a;
    cscore::Unit b;

    EXPECT_TRUE(a == b);
    EXPECT_FALSE(a != b);
    EXPECT_FALSE(a < b);
    EXPECT_FALSE(a > b);
    EXPECT_TRUE(a <= b);
    EXPECT_TRUE(a >= b);
}

TEST(UnitTest, IsUsableAsMapValue) {
    std::set<cscore::Unit> units;
    units.insert(cscore::Unit{});
    units.insert(cscore::Unit{});

    EXPECT_EQ(1u, units.size());
}
