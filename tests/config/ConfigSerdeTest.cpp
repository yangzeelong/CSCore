#if defined(BB_CONFIG_JSONCPP) || defined(BB_CONFIG_YAMLCPP)

#include <bbcore/config/ConfigParserFactory.hpp>

#include <gtest/gtest.h>

#include <string>

namespace {

#if defined(BB_CONFIG_JSONCPP)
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
constexpr bbcore::config::ConfigType kType = bbcore::config::ConfigType::Json;
#elif defined(BB_CONFIG_YAMLCPP)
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
constexpr bbcore::config::ConfigType kType = bbcore::config::ConfigType::Yaml;
#else
#error "define BB_CONFIG_JSONCPP or BB_CONFIG_YAMLCPP"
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

BB_CONFIG_SERDE(ServerConfig, name, port)
BB_CONFIG_SERDE(OptionalConfig, name, BB_OPT(missing))
BB_CONFIG_SERDE(RequiredConfig, name, missing)
BB_CONFIG_SERDE(InnerConfig, port)
BB_CONFIG_SERDE(OuterConfig, name, inner)
BB_CONFIG_SERDE(BigConfig, BB_OPT(f0), BB_OPT(f1), BB_OPT(f2), BB_OPT(f3), BB_OPT(f4),
                BB_OPT(f5), BB_OPT(f6), BB_OPT(f7), BB_OPT(f8), BB_OPT(f9), BB_OPT(f10),
                BB_OPT(f11), BB_OPT(f12), BB_OPT(f13), BB_OPT(f14), BB_OPT(f15), BB_OPT(f16),
                BB_OPT(f17), BB_OPT(f18), BB_OPT(f19), BB_OPT(f20), BB_OPT(f21), BB_OPT(f22),
                BB_OPT(f23), BB_OPT(f24), BB_OPT(f25), BB_OPT(f26), BB_OPT(f27), BB_OPT(f28),
                BB_OPT(f29), BB_OPT(f30), BB_OPT(f31))

TEST(ConfigSerdeTest, ParsesStruct) {
    bbcore::config::ConfigParser parser =
        bbcore::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto cfg = parser.get<ServerConfig>("");
    ASSERT_TRUE(cfg.isOk());
    EXPECT_EQ("bob", cfg.value().name);
    EXPECT_EQ(8080, cfg.value().port);
}

TEST(ConfigSerdeTest, WritesStruct) {
    bbcore::config::ConfigParser parser =
        bbcore::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    ServerConfig cfg;
    cfg.name = "alice";
    cfg.port = 9090;
    ASSERT_TRUE(parser.set<ServerConfig>("", cfg).isOk());
    EXPECT_EQ("alice", parser.getOr<std::string>("name", ""));
    EXPECT_EQ(9090, parser.getOr<int>("port", 0));
}

TEST(ConfigSerdeTest, OptionalFieldKeepsDefault) {
    bbcore::config::ConfigParser parser =
        bbcore::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto cfg = parser.get<OptionalConfig>("");
    ASSERT_TRUE(cfg.isOk());
    EXPECT_EQ("bob", cfg.value().name);
    EXPECT_EQ(0, cfg.value().missing);
}

TEST(ConfigSerdeTest, MissingRequiredFieldFails) {
    bbcore::config::ConfigParser parser =
        bbcore::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto cfg = parser.get<RequiredConfig>("");
    EXPECT_TRUE(cfg.isErr());
}

TEST(ConfigSerdeTest, Expands32Fields) {
    bbcore::config::ConfigParser parser =
        bbcore::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto cfg = parser.get<BigConfig>("");
    ASSERT_TRUE(cfg.isOk());
    EXPECT_EQ(0, cfg.value().f0);
    EXPECT_EQ(0, cfg.value().f31);
}

TEST(ConfigSerdeTest, ParsesNestedStruct) {
    bbcore::config::ConfigParser parser =
        bbcore::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kNested).isOk());

    auto cfg = parser.get<OuterConfig>("");
    ASSERT_TRUE(cfg.isOk());
    EXPECT_EQ("bob", cfg.value().name);
    EXPECT_EQ(9000, cfg.value().inner.port);
}

TEST(ConfigSerdeTest, OptionalFieldStillRejectsTypeMismatch) {
    bbcore::config::ConfigParser parser =
        bbcore::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kBadOptional).isOk());

    auto cfg = parser.get<OptionalConfig>("");
    ASSERT_TRUE(cfg.isErr());
    EXPECT_EQ(bbcore::config::ConfigStatus::Code::TypeMismatch, cfg.error().code);
}

#endif
