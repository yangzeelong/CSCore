#pragma once

// ConfigSerde.hpp — struct field-by-field parsing via CS_CONFIG_SERDE.

#include <string>
#include <type_traits>
#include <utility>

#include "containers/common/MacroExpand.hpp"
#include "containers/config/ConfigTypes.hpp"
#include "containers/stdx/Result.hpp"

namespace containers {
namespace config {

class ConfigParser;

// Specialize ConfigSerde<T> (via CS_CONFIG_SERDE) to let ConfigParser::get<T>/
// set<T> read and write a struct field by field. The primary template is empty,
// so HasConfigSerde<T> is false for types that were not registered.
template <typename T>
struct ConfigSerde {
    // Not specialized: no parse/write.
};

} // namespace config
} // namespace containers

// =========================================================
// Field markers
// =========================================================

// Fields are required by default; wrap optional fields with CS_OPT.
#define CS_REQ(x) (x, true)
#define CS_OPT(x) (x, false)

// =========================================================
// Paren detection (bare field name vs CS_OPT(x) tuple)
// =========================================================

#define CS_EXPAND(x) x
#define CS_IS_PAREN(x) CS_IS_PAREN_CHECK(CS_IS_PAREN_PROBE x)
#define CS_IS_PAREN_PROBE(...) ~, 1
#define CS_IS_PAREN_CHECK(...) CS_IS_PAREN_CHECK_N(__VA_ARGS__, 0)
#define CS_IS_PAREN_CHECK_N(x, n, ...) n

#define CS_IF(cond) CS_IF_IMPL(cond)
#define CS_IF_IMPL(cond) CS_IF_IMPL2(cond)
#define CS_IF_IMPL2(cond) CS_IF_##cond
#define CS_IF_1(t, f) t
#define CS_IF_0(t, f) f

// =========================================================
// Field accessors
// =========================================================

#define CS_FIELD_NAME(x) CS_IF(CS_IS_PAREN(x))(CS_FIELD_NAME_TUPLE, CS_FIELD_NAME_BARE)(x)
#define CS_FIELD_NAME_TUPLE(x) CS_FIELD_NAME_TUPLE_IMPL x
#define CS_FIELD_NAME_TUPLE_IMPL(var, required) #var
#define CS_FIELD_NAME_BARE(x) #x

#define CS_FIELD_VAR(x) CS_IF(CS_IS_PAREN(x))(CS_FIELD_VAR_TUPLE, CS_FIELD_VAR_BARE)(x)
#define CS_FIELD_VAR_TUPLE(x) CS_FIELD_VAR_TUPLE_IMPL x
#define CS_FIELD_VAR_TUPLE_IMPL(var, required) var
#define CS_FIELD_VAR_BARE(x) x

#define CS_FIELD_REQUIRED(x) \
    CS_IF(CS_IS_PAREN(x))(CS_FIELD_REQUIRED_TUPLE, CS_FIELD_REQUIRED_BARE)(x)
#define CS_FIELD_REQUIRED_TUPLE(x) CS_FIELD_REQUIRED_TUPLE_IMPL x
#define CS_FIELD_REQUIRED_TUPLE_IMPL(var, required) required
#define CS_FIELD_REQUIRED_BARE(x) true

// =========================================================
// Field processors
// =========================================================

#define CS_PARSE_FIELD(x)                                                                         \
    {                                                                                             \
        const std::string csFieldName = CS_FIELD_NAME(x);                                         \
        const std::string csFieldPath = prefix.empty() ? csFieldName : prefix + "." + csFieldName; \
        auto csFieldResult = parser.get<decltype(obj.CS_FIELD_VAR(x))>(csFieldPath);              \
        if (csFieldResult.isOk()) {                                                               \
            obj.CS_FIELD_VAR(x) = csFieldResult.value();                                          \
        } else if (CS_FIELD_REQUIRED(x) ||                                                        \
                   csFieldResult.error().code !=                                                 \
                       ::containers::config::ConfigStatus::Code::KeyNotFound) {                    \
            return ::containers::Result<decltype(obj),                                               \
                                        ::containers::config::ConfigStatus>::Err(                    \
                csFieldResult.error());                                                           \
        }                                                                                         \
    }

#define CS_WRITE_FIELD(x)                                                                         \
    {                                                                                             \
        const std::string csFieldName = CS_FIELD_NAME(x);                                         \
        const std::string csFieldPath = prefix.empty() ? csFieldName : prefix + "." + csFieldName; \
        auto csFieldResult = parser.set<std::decay<decltype(obj.CS_FIELD_VAR(x))>::type>(         \
            csFieldPath, obj.CS_FIELD_VAR(x));                                                    \
        if (!csFieldResult.isOk()) {                                                              \
            return ::containers::Result<void, ::containers::config::ConfigStatus>::Err(           \
                csFieldResult.error());                                                           \
        }                                                                                         \
    }

// =========================================================
// Registration macro
// =========================================================

// Registers a struct for field-by-field config parsing. Fields are required by
// default; wrap optional fields with CS_OPT.
//   CS_CONFIG_SERDE(ServerConfig, host, port, CS_OPT(tls))
#define CS_CONFIG_SERDE(Type, ...)                                                                \
    template <>                                                                                   \
    struct ::containers::config::ConfigSerde<Type> {                                              \
        static ::containers::Result<Type, ::containers::config::ConfigStatus> parse(              \
            const ::containers::config::ConfigParser& parser, const std::string& prefix) {        \
            Type obj{};                                                                           \
            CS_PASTE(CS_PARSE_FIELD, __VA_ARGS__)                                                 \
            return ::containers::Result<Type, ::containers::config::ConfigStatus>::Ok(            \
                std::move(obj));                                                                  \
        }                                                                                         \
        static ::containers::Result<void, ::containers::config::ConfigStatus> write(              \
            ::containers::config::ConfigParser& parser, const std::string& prefix,                \
            const Type& obj) {                                                                    \
            CS_PASTE(CS_WRITE_FIELD, __VA_ARGS__)                                                 \
            return ::containers::Result<void, ::containers::config::ConfigStatus>::Ok();         \
        }                                                                                         \
    };
