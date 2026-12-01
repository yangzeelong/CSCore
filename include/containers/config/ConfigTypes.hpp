#pragma once

// ConfigTypes.hpp — shared enums (ConfigType, ConfigNodeType) and ConfigStatus.

#include <string>

namespace containers {
namespace config {

enum class ConfigNodeType { String, Bool, Int, UInt, Double, Array };

// Built-in config implementations selectable at runtime.
enum class ConfigType { Json, Yaml };

// Registration name used by ConfigRegistry. ConfigType is a convenience for
// the built-in implementations; downstream ones register under their own name.
inline const char* toString(ConfigType type) {
    switch (type) {
        case ConfigType::Json:
            return "json";
        case ConfigType::Yaml:
            return "yaml";
    }
    return "";
}

// Result of a config operation. Ok means success; any other code carries the
// failure reason. Implementations return this instead of Result so they do not
// require Result plumbing.
struct ConfigStatus {
    enum class Code {
        Ok,
        FileNotFound,
        WriteError,
        ParseError,
        KeyNotFound,
        TypeMismatch,
        Unsupported
    };
    Code code = Code::Ok;
    std::string message;

    bool isOk() const { return code == Code::Ok; }
};

} // namespace config
} // namespace containers
