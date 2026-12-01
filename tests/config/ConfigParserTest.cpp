#include <containers/config/ConfigParserFactory.hpp>

#include <gtest/gtest.h>

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace {

struct Clazz {
    std::string yyy;
};

} // namespace

namespace containers {
namespace config {

// Downstream customization point: teach the parser about Clazz.
template <>
struct ConfigValue<Clazz> {
    static Result<Clazz, std::string> parse(const std::string& text) {
        return Result<Clazz, std::string>::Ok(Clazz{text});
    }
    static std::string toString(const Clazz& value) { return value.yyy; }
    static ConfigNodeType type() { return ConfigNodeType::String; }
};

} // namespace config
} // namespace containers

namespace {

using containers::Result;
using containers::config::ConfigNodeType;
using containers::config::ConfigParser;
using containers::config::ConfigParserFactory;
using containers::config::IConfig;
using containers::config::ConfigStatus;

// A downstream-style config: it proves a custom implementation can be
// registered and used even when no built-in one is compiled in.
class MemoryConfig : public IConfig {
public:
    ConfigStatus parseFile(const std::string&) { return ConfigStatus{}; }

    ConfigStatus parseString(const std::string& text) {
        std::size_t pos = 0;
        while (pos < text.size()) {
            std::size_t end = text.find('\n', pos);
            if (end == std::string::npos) {
                end = text.size();
            }
            const std::string line = text.substr(pos, end - pos);
            const std::size_t eq = line.find('=');
            if (eq != std::string::npos) {
                m_values[line.substr(0, eq)] = line.substr(eq + 1);
            }
            pos = end + 1;
        }
        return ConfigStatus{};
    }

    bool has(const std::string& key) const { return m_values.find(key) != m_values.end(); }

    ConfigStatus getString(const std::string& key, std::string& out) const {
        std::map<std::string, std::string>::const_iterator found = m_values.find(key);
        if (found == m_values.end()) {
            return ConfigStatus{ConfigStatus::Code::KeyNotFound, "key not found: '" + key + "'"};
        }
        out = found->second;
        return ConfigStatus{};
    }

    ConfigStatus getArray(const std::string& key, std::vector<std::string>&) const {
        return ConfigStatus{ConfigStatus::Code::TypeMismatch, "key is not an array: '" + key + "'"};
    }

    ConfigStatus setScalar(const std::string& key, ConfigNodeType, const std::string& text) {
        m_values[key] = text;
        return ConfigStatus{};
    }

    ConfigStatus setArray(
        const std::string&, const std::vector<std::pair<ConfigNodeType, std::string>>&) {
        return ConfigStatus{};
    }

    ConfigStatus save(const std::string&) const { return ConfigStatus{}; }

private:
    std::map<std::string, std::string> m_values;
};

CS_CONFIG_REGISTER("memory", MemoryConfig)

} // namespace

TEST(ConfigParserTest, CustomConfigCanBeRegistered) {
    ConfigParser parser = ConfigParserFactory::create("memory");
    ASSERT_TRUE(parser.parseString("port=8080\nname=bob\n").isOk());
    EXPECT_EQ(8080, parser.getOr<int>("port", 0));
    EXPECT_EQ(std::string("bob"), parser.getOr<std::string>("name", ""));
    EXPECT_TRUE(parser.has("port"));
    EXPECT_FALSE(parser.has("missing"));
}

#if defined(CS_CONFIG_JSONCPP) || defined(CS_CONFIG_YAMLCPP)

namespace {

#if defined(CS_CONFIG_JSONCPP)
const char* kSample = R"({
  "a": { "b": 42 },
  "list": [1, 2, 3],
  "name": "bob",
  "port": 8080
})";
const char* kInvalid = "{ invalid json";
const char* kFileExtension = "json";
constexpr containers::config::ConfigType kType = containers::config::ConfigType::Json;
#elif defined(CS_CONFIG_YAMLCPP)
const char* kSample = R"(
a:
  b: 42
list:
  - 1
  - 2
  - 3
name: bob
port: 8080
)";
const char* kInvalid = "a: [1, 2";
const char* kFileExtension = "yaml";
constexpr containers::config::ConfigType kType = containers::config::ConfigType::Yaml;
#else
#error "define CS_CONFIG_JSONCPP or CS_CONFIG_YAMLCPP"
#endif

void setEnv(const char* name, const char* value) {
#ifdef _WIN32
    _putenv_s(name, value);
#else
    setenv(name, value, 1);
#endif
}

void unsetEnv(const char* name) {
#ifdef _WIN32
    _putenv_s(name, "");
#else
    unsetenv(name);
#endif
}

std::string tempPath(const char* suffix) {
    return std::string("config_test_tmp_") + suffix + "_" +
           std::to_string(static_cast<unsigned long long>(std::time(nullptr))) + "." +
           kFileExtension;
}

} // namespace

TEST(ConfigParserTest, ParsesNestedValue) {
    containers::config::ConfigParser parser = containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto value = parser.get<int>("a.b");
    ASSERT_TRUE(value.isOk());
    EXPECT_EQ(42, value.value());
}

TEST(ConfigParserTest, ParsesArrays) {
    containers::config::ConfigParser parser = containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto list = parser.get<std::vector<int>>("list");
    ASSERT_TRUE(list.isOk());
    EXPECT_EQ(std::vector<int>({1, 2, 3}), list.value());
}

TEST(ConfigParserTest, ReadsArrayElementByIndex) {
    containers::config::ConfigParser parser = containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto second = parser.get<int>("list", 1);
    ASSERT_TRUE(second.isOk());
    EXPECT_EQ(2, second.value());

    auto outOfRange = parser.get<int>("list", 99);
    EXPECT_TRUE(outOfRange.isErr());
}

TEST(ConfigParserTest, CustomTypeFromScalar) {
    containers::config::ConfigParser parser = containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto clazz = parser.get<Clazz>("name");
    ASSERT_TRUE(clazz.isOk());
    EXPECT_EQ("bob", clazz.value().yyy);
}

TEST(ConfigParserTest, ReportsMissingKey) {
    containers::config::ConfigParser parser = containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto missing = parser.get<int>("missing");
    ASSERT_TRUE(missing.isErr());
    EXPECT_EQ(containers::config::ConfigStatus::Code::KeyNotFound, missing.error().code);
}

TEST(ConfigParserTest, GetOrFallsBack) {
    containers::config::ConfigParser parser = containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    EXPECT_EQ(8080, parser.getOr<int>("missing", 8080));
    EXPECT_EQ(8080, parser.getOr<int>("port", 0));
}

TEST(ConfigParserTest, ReportsTypeMismatch) {
    containers::config::ConfigParser parser = containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto value = parser.get<int>("name");
    ASSERT_TRUE(value.isErr());
    EXPECT_EQ(containers::config::ConfigStatus::Code::TypeMismatch, value.error().code);
}

TEST(ConfigParserTest, EnvFirstOverridesFile) {
    containers::config::ConfigParser parser = containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    setEnv("CS_CONFIG_TEST_PORT", "9090");
    auto fromEnv = parser.getEnvFirst<int>("CS_CONFIG_TEST_PORT", "port");
    ASSERT_TRUE(fromEnv.isOk());
    EXPECT_EQ(9090, fromEnv.value());

    unsetEnv("CS_CONFIG_TEST_PORT");
    auto fromFile = parser.getEnvFirst<int>("CS_CONFIG_TEST_PORT", "port");
    ASSERT_TRUE(fromFile.isOk());
    EXPECT_EQ(8080, fromFile.value());
}

TEST(ConfigParserTest, HasChecksNestedPath) {
    containers::config::ConfigParser parser = containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    EXPECT_TRUE(parser.has("a.b"));
    EXPECT_FALSE(parser.has("missing"));
}

TEST(ConfigParserTest, BothImplementationsAvailable) {
#if defined(CS_CONFIG_JSONCPP) && defined(CS_CONFIG_YAMLCPP)
    containers::config::ConfigParser jsonParser =
        containers::config::ConfigParserFactory::create(containers::config::ConfigType::Json);
    containers::config::ConfigParser yamlParser =
        containers::config::ConfigParserFactory::create(containers::config::ConfigType::Yaml);
    EXPECT_TRUE(jsonParser.parseString("{\"a\": 1}").isOk());
    EXPECT_TRUE(yamlParser.parseString("a: 1\n").isOk());
#endif
}

TEST(ConfigParserTest, SetAndSaveRoundTrips) {
    containers::config::ConfigParser parser = containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());
    ASSERT_TRUE(parser.set<int>("port", 9090).isOk());

    const std::string path = tempPath("roundtrip");
    ASSERT_TRUE(parser.save(path).isOk());

    containers::config::ConfigParser reloaded = containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(reloaded.parseFile(path).isOk());
    auto value = reloaded.get<int>("port");
    ASSERT_TRUE(value.isOk());
    EXPECT_EQ(9090, value.value());

    EXPECT_EQ(0, ::remove(path.c_str()));
}

TEST(ConfigParserTest, SetCreatesMissingKeys) {
    containers::config::ConfigParser parser = containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    ASSERT_TRUE(parser.set<int>("brandNew", 7).isOk());
    EXPECT_EQ(7, parser.getOr<int>("brandNew", 0));

    ASSERT_TRUE(parser.set<std::string>("nested.deep", "x").isOk());
    EXPECT_EQ(std::string("x"), parser.getOr<std::string>("nested.deep", ""));
}

TEST(ConfigParserTest, SetBeforeParseCreatesDocument) {
    containers::config::ConfigParser parser = containers::config::ConfigParserFactory::create(kType);

    ASSERT_TRUE(parser.set<int>("port", 1234).isOk());
    EXPECT_EQ(1234, parser.getOr<int>("port", 0));
}

TEST(ConfigParserTest, SetVectorRoundTrips) {
    containers::config::ConfigParser parser = containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    ASSERT_TRUE(parser.set<std::vector<int>>("nums", std::vector<int>{4, 5, 6}).isOk());
    auto nums = parser.get<std::vector<int>>("nums");
    ASSERT_TRUE(nums.isOk());
    EXPECT_EQ(std::vector<int>({4, 5, 6}), nums.value());
}

TEST(ConfigParserTest, ElementAccessRejectsNonArray) {
    containers::config::ConfigParser parser = containers::config::ConfigParserFactory::create(kType);
    ASSERT_TRUE(parser.parseString(kSample).isOk());

    auto value = parser.get<int>("name", 0);
    ASSERT_TRUE(value.isErr());
    EXPECT_EQ(containers::config::ConfigStatus::Code::TypeMismatch, value.error().code);
}

TEST(ConfigParserTest, ReportsFileNotFound) {
    containers::config::ConfigParser parser = containers::config::ConfigParserFactory::create(kType);
    auto result = parser.parseFile("definitely_missing_config_file");
    ASSERT_TRUE(result.isErr());
    EXPECT_EQ(containers::config::ConfigStatus::Code::FileNotFound, result.error().code);
}

TEST(ConfigParserTest, ReportsParseError) {
    containers::config::ConfigParser parser = containers::config::ConfigParserFactory::create(kType);
    auto result = parser.parseString(kInvalid);
    ASSERT_TRUE(result.isErr());
    EXPECT_EQ(containers::config::ConfigStatus::Code::ParseError, result.error().code);
}

#endif
