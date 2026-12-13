#include <bbcore/stdx/Unit.hpp>

#include <gtest/gtest.h>

#include <set>

TEST(UnitTest, ComparesEqual) {
    bbcore::Unit a;
    bbcore::Unit b;

    EXPECT_TRUE(a == b);
    EXPECT_FALSE(a != b);
    EXPECT_FALSE(a < b);
    EXPECT_FALSE(a > b);
    EXPECT_TRUE(a <= b);
    EXPECT_TRUE(a >= b);
}

TEST(UnitTest, IsUsableAsMapValue) {
    std::set<bbcore::Unit> units;
    units.insert(bbcore::Unit{});
    units.insert(bbcore::Unit{});

    EXPECT_EQ(1u, units.size());
}
