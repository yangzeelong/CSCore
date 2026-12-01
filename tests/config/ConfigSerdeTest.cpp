#if defined(CS_CONFIG_JSONCPP) || defined(CS_CONFIG_YAMLCPP)

#include <containers/config/ConfigParserFactory.hpp>

#include <gtest/gtest.h>

#include <string>

namespace {

#if defined(CS_CONFIG_JSONCPP)
const char* kSample = R"({
  "name": "bob",
  "port": 8080
})";
const char* kBadOptional = R"({
  "name": "bob",
  "missing": "abc"
})";
const char* kNested = R"({
  "name": "bob",
  "inner": { "port": 9000 }
})";
constexpr containers::config::ConfigType kType = containers::config::ConfigType::Json;
#elif defined(CS_CONFIG_YAMLCPP)
const char* kSample = R"(
name: bob
port: 8080
)";
const char* kBadOptional = R"(
name: bob
missing: abc
)";
const char* kNested = R"(
name: bob
inner:
  port: 9000
)";
constexpr containers::config::ConfigType kType = containers::config::ConfigType::Yaml;
#else
#error "define CS_CONFIG_JSONCPP or CS_CONFIG_YAMLCPP"
#endif

struct InnerConfig {
    int port;
};

struct OuterConfig {
    std::string name;
    InnerConfig inner;
};

struct ServerConfig {
    std::string name;
    int port;
};

struct OptionalConfig {
    std::string name;
    int missing;
};

struct RequiredConfig {
    std::string name;
    std::string missing;
};

struct BigConfig {
    int f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15,
        f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29, f30, f31;
};

} // namespace

CS_CONFIG_SERDE(ServerConfig, name, port)
CS_CONFIG_SERDE(OptionalConfig, name, CS_OPT(missing))
CS_CONFIG_SERDE(RequiredConfig, name, missing)
CS_CONFIG_SERDE(InnerConfig, port)
CS_CONFIG_SERDE(OuterConfig, name, inner)
CS_CONFIG_SERDE(BigConfig, CS_OPT(f0), CS_OPT(f1), CS_OPT(f2), CS_OPT(f3), CS_OPT(f4),
                CS_OPT(f5), CS_OPT(f6), CS_OPT(f7), CS_OPT(f8), CS_OPT(f9), CS_OPT(f10),
                CS_OPT(f11), CS_OPT(f12), CS_OPT(f13), CS_OPT(f14), CS_OPT(f15), CS_OPT(f16),
                CS_OPT(f17), CS_OPT(f18), CS_OPT(f19), CS_OPT(f20), CS_OPT(f21), CS_OPT(f22),
                CS_OPT(f23), CS_OPT(f24), CS_OPT(f25), CS_OPT(f26), CS_OPT(f27), CS_OPT(f28),
                CS_OPT(f29), CS_OPT(f30), CS_OPT(f31))

TEST(ConfigSerdeTest, ParsesStruct) {
    containers::config::ConfigParser parser =
        containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto cfg = parser.get<ServerConfig>("");
    ASSERT_TRUE(cfg.isOk());
    EXPECT_EQ("bob", cfg.value().name);
    EXPECT_EQ(8080, cfg.value().port);
}

TEST(ConfigSerdeTest, WritesStruct) {
    containers::config::ConfigParser parser =
        containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    ServerConfig cfg;
    cfg.name = "alice";
    cfg.port = 9090;
    ASSERT_TRUE(parser.set<ServerConfig>("", cfg).isOk());
    EXPECT_EQ("alice", parser.getOr<std::string>("name", ""));
    EXPECT_EQ(9090, parser.getOr<int>("port", 0));
}

TEST(ConfigSerdeTest, OptionalFieldKeepsDefault) {
    containers::config::ConfigParser parser =
        containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto cfg = parser.get<OptionalConfig>("");
    ASSERT_TRUE(cfg.isOk());
    EXPECT_EQ("bob", cfg.value().name);
    EXPECT_EQ(0, cfg.value().missing);
}

TEST(ConfigSerdeTest, MissingRequiredFieldFails) {
    containers::config::ConfigParser parser =
        containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto cfg = parser.get<RequiredConfig>("");
    EXPECT_TRUE(cfg.isErr());
}

TEST(ConfigSerdeTest, Expands32Fields) {
    containers::config::ConfigParser parser =
        containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto cfg = parser.get<BigConfig>("");
    ASSERT_TRUE(cfg.isOk());
    EXPECT_EQ(0, cfg.value().f0);
    EXPECT_EQ(0, cfg.value().f31);
}

TEST(ConfigSerdeTest, ParsesNestedStruct) {
    containers::config::ConfigParser parser =
        containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kNested).isOk());

    auto cfg = parser.get<OuterConfig>("");
    ASSERT_TRUE(cfg.isOk());
    EXPECT_EQ("bob", cfg.value().name);
    EXPECT_EQ(9000, cfg.value().inner.port);
}

TEST(ConfigSerdeTest, OptionalFieldStillRejectsTypeMismatch) {
    containers::config::ConfigParser parser =
        containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kBadOptional).isOk());

    auto cfg = parser.get<OptionalConfig>("");
    ASSERT_TRUE(cfg.isErr());
    EXPECT_EQ(containers::config::ConfigStatus::Code::TypeMismatch, cfg.error().code);
}

#endif
