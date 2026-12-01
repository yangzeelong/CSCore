#if defined(CS_CONFIG_JSONCPP) || defined(CS_CONFIG_YAMLCPP)

#include <containers/config/ConfigParserFactory.hpp>

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace {

enum class Code { SUCCESS, FAILED };

struct Point {
    int x;
    int y;
};

} // namespace

namespace containers {
namespace config {

// Enum with aliases: 1 / ok / yes / true all mean SUCCESS.
template <>
struct ConfigValue<Code> {
    static Result<Code, std::string> parse(const std::string& text) {
        const std::string lower = common::toLower(text);
        if (lower == "1" || lower == "ok" || lower == "yes" || lower == "true") {
            return Result<Code, std::string>::Ok(Code::SUCCESS);
        }
        if (lower == "0" || lower == "no" || lower == "false") {
            return Result<Code, std::string>::Ok(Code::FAILED);
        }
        return Result<Code, std::string>::Err("expected a code, got '" + text + "'");
    }
    static std::string toString(Code value) {
        return value == Code::SUCCESS ? "SUCCESS" : "FAILED";
    }
    static ConfigNodeType type() { return ConfigNodeType::String; }
};

// Custom struct encoded as "x,y".
template <>
struct ConfigValue<Point> {
    static Result<Point, std::string> parse(const std::string& text) {
        const std::size_t comma = text.find(',');
        if (comma == std::string::npos) {
            return Result<Point, std::string>::Err("expected 'x,y', got '" + text + "'");
        }
        Result<int, std::string> x = ConfigValue<int>::parse(text.substr(0, comma));
        if (x.isErr()) {
            return Result<Point, std::string>::Err(x.error());
        }
        Result<int, std::string> y = ConfigValue<int>::parse(text.substr(comma + 1));
        if (y.isErr()) {
            return Result<Point, std::string>::Err(y.error());
        }
        return Result<Point, std::string>::Ok(Point{x.value(), y.value()});
    }
    static std::string toString(const Point& value) {
        return std::to_string(value.x) + "," + std::to_string(value.y);
    }
    static ConfigNodeType type() { return ConfigNodeType::String; }
};

} // namespace config
} // namespace containers

namespace {

#if defined(CS_CONFIG_JSONCPP)
const char* kSample = R"({
  "code": "ok",
  "point": "3,4",
  "bad": "maybe",
  "huge": 1e300,
  "tiny": 1e-100,
  "doubles": [1.234567890123456, 2.5]
})";
constexpr containers::config::ConfigType kType = containers::config::ConfigType::Json;
#elif defined(CS_CONFIG_YAMLCPP)
const char* kSample = R"(
code: ok
point: "3,4"
bad: maybe
huge: 1e300
tiny: 1e-100
doubles:
  - 1.234567890123456
  - 2.5
)";
constexpr containers::config::ConfigType kType = containers::config::ConfigType::Yaml;
#else
#error "define CS_CONFIG_JSONCPP or CS_CONFIG_YAMLCPP"
#endif

} // namespace

TEST(ConfigValueTest, EnumParsesAliases) {
    containers::config::ConfigParser parser =
        containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto code = parser.get<Code>("code");
    ASSERT_TRUE(code.isOk());
    EXPECT_EQ(Code::SUCCESS, code.value());
}

TEST(ConfigValueTest, EnumRejectsUnknown) {
    containers::config::ConfigParser parser =
        containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto code = parser.get<Code>("bad");
    EXPECT_TRUE(code.isErr());
}

TEST(ConfigValueTest, CustomStructParses) {
    containers::config::ConfigParser parser =
        containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto point = parser.get<Point>("point");
    ASSERT_TRUE(point.isOk());
    EXPECT_EQ(3, point.value().x);
    EXPECT_EQ(4, point.value().y);
}

TEST(ConfigValueTest, FloatingPointRoundTrips) {
    containers::config::ConfigParser parser =
        containers::config::ConfigParserFactory::create(kType);

    const double value = 1.234567890123456;
    ASSERT_TRUE(parser.set<double>("d", value).isOk());
    auto read = parser.get<double>("d");
    ASSERT_TRUE(read.isOk());
    EXPECT_DOUBLE_EQ(value, read.value());
}

TEST(ConfigValueTest, ArrayElementKeepsPrecision) {
    containers::config::ConfigParser parser =
        containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto doubles = parser.get<std::vector<double>>("doubles");
    ASSERT_TRUE(doubles.isOk());
    ASSERT_EQ(2u, doubles.value().size());
    EXPECT_DOUBLE_EQ(1.234567890123456, doubles.value()[0]);
    EXPECT_DOUBLE_EQ(2.5, doubles.value()[1]);
}

TEST(ConfigValueTest, RejectsValueOutsideTargetRange) {
    containers::config::ConfigParser parser =
        containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    // 1e300 fits double but overflows float.
    auto small = parser.get<float>("huge");
    EXPECT_TRUE(small.isErr());

    auto wide = parser.get<double>("huge");
    ASSERT_TRUE(wide.isOk());
    EXPECT_DOUBLE_EQ(1e300, wide.value());
}

TEST(ConfigValueTest, RejectsValueBelowTargetRange) {
    containers::config::ConfigParser parser =
        containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    // 1e-100 is nonzero but underflows float to 0.
    auto small = parser.get<float>("tiny");
    EXPECT_TRUE(small.isErr());

    auto wide = parser.get<double>("tiny");
    ASSERT_TRUE(wide.isOk());
    EXPECT_DOUBLE_EQ(1e-100, wide.value());
}

TEST(ConfigValueTest, RejectsNonFiniteOnWrite) {
    containers::config::ConfigParser parser =
        containers::config::ConfigParserFactory::create(kType);

    EXPECT_TRUE(parser.set<double>("nan", std::numeric_limits<double>::quiet_NaN()).isErr());
    EXPECT_TRUE(parser.set<double>("inf", std::numeric_limits<double>::infinity()).isErr());
    EXPECT_TRUE(parser.set<double>("ninf", -std::numeric_limits<double>::infinity()).isErr());

    // A rejected write must not leave a value behind.
    EXPECT_FALSE(parser.has("nan"));
    EXPECT_FALSE(parser.has("inf"));
    EXPECT_FALSE(parser.has("ninf"));
}

TEST(ConfigValueTest, RejectsNonFiniteArrayElementOnWrite) {
    containers::config::ConfigParser parser =
        containers::config::ConfigParserFactory::create(kType);

    std::vector<double> values;
    values.push_back(1.5);
    values.push_back(std::numeric_limits<double>::infinity());
    EXPECT_TRUE(parser.set<std::vector<double>>("nums", values).isErr());
    EXPECT_FALSE(parser.has("nums"));
}

#endif
