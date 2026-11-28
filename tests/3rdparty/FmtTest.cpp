#include <containers/3rdparty/fmt.hpp>

#include <gtest/gtest.h>

#include <string>

TEST(FmtTest, FormatsBasicValues) {
    EXPECT_EQ("42 3.14 0007", fmt::format("{} {:.2f} {:04d}", 42, 3.14159, 7));
}

TEST(FmtTest, FormatsStringsWithAlignment) {
    EXPECT_EQ("    ab", fmt::format("{:>6}", std::string("ab")));
}

TEST(FmtTest, KeepsThePinnedUpstreamVersion) {
    EXPECT_EQ(120201, FMT_VERSION);
}
