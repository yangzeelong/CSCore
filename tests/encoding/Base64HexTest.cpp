#include "bbcore/encoding/Base64.hpp"
#include "bbcore/encoding/Hex.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

using namespace bbcore::encoding;

namespace {

std::string BytesToString(const std::vector<std::uint8_t>& bytes) {
    return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

}  // namespace

TEST(Base64HexTest, Base64Rfc4648Vectors) {
    EXPECT_EQ(base64Encode(""), "");
    EXPECT_EQ(base64Encode("f"), "Zg==");
    EXPECT_EQ(base64Encode("fo"), "Zm8=");
    EXPECT_EQ(base64Encode("foo"), "Zm9v");
    EXPECT_EQ(base64Encode("foob"), "Zm9vYg==");
    EXPECT_EQ(base64Encode("fooba"), "Zm9vYmE=");
    EXPECT_EQ(base64Encode("foobar"), "Zm9vYmFy");

    EXPECT_EQ(BytesToString(base64Decode("").unwrap()), "");
    EXPECT_EQ(BytesToString(base64Decode("Zg==").unwrap()), "f");
    EXPECT_EQ(BytesToString(base64Decode("Zm8=").unwrap()), "fo");
    EXPECT_EQ(BytesToString(base64Decode("Zm9vYmFy").unwrap()), "foobar");

    EXPECT_TRUE(base64Decode("abc").isErr());
    EXPECT_TRUE(base64Decode("Zm9!").isErr());
}

TEST(Base64HexTest, Base64UrlSafeRoundTrip) {
    const std::uint8_t raw[] = {0xFBu, 0xFFu, 0xFEu, 0x00u, 0x3Fu};
    const std::string encoded = base64EncodeUrl(raw, sizeof(raw));
    EXPECT_EQ(encoded.find('+'), std::string::npos);
    EXPECT_EQ(encoded.find('/'), std::string::npos);
    EXPECT_EQ(encoded.find('='), std::string::npos);

    auto decoded = base64DecodeUrl(encoded);
    ASSERT_TRUE(decoded.isOk());
    ASSERT_EQ(decoded.unwrap().size(), sizeof(raw));
    for (std::size_t i = 0; i < sizeof(raw); ++i) {
        EXPECT_EQ(decoded.unwrap()[i], raw[i]);
    }

    EXPECT_TRUE(base64DecodeUrl("a").isErr());
    EXPECT_TRUE(base64DecodeUrl("ab+c").isErr());
    EXPECT_TRUE(base64DecodeUrl("=").isErr());
    EXPECT_TRUE(base64DecodeUrl("==").isErr());
    EXPECT_TRUE(base64DecodeUrl("AAAA=").isErr());
    EXPECT_TRUE(base64DecodeUrl("Zg=").isErr());
    EXPECT_TRUE(base64DecodeUrl("Zm8==").isErr());
}

TEST(Base64HexTest, HexEncodeAndDecode) {
    const std::uint8_t raw[] = {0x00u, 0x0Au, 0xDEu, 0xADu, 0xBEu, 0xEFu};
    EXPECT_EQ(hexEncode(raw, sizeof(raw)), "000adeadbeef");
    EXPECT_EQ(hexEncodeUpper(raw, sizeof(raw)), "000ADEADBEEF");
    EXPECT_EQ(hexEncode("hi"), "6869");

    auto decoded = hexDecode("000aDeAdBeEf");
    ASSERT_TRUE(decoded.isOk());
    ASSERT_EQ(decoded.unwrap().size(), sizeof(raw));
    for (std::size_t i = 0; i < sizeof(raw); ++i) {
        EXPECT_EQ(decoded.unwrap()[i], raw[i]);
    }

    EXPECT_TRUE(hexDecode("abc").isErr());
    EXPECT_TRUE(hexDecode("zz").isErr());
}
