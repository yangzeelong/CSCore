#pragma once

// ConfigParserFactory.hpp — public entry point; creates a ConfigParser for a
// built-in ConfigType or any registered name.

#include <memory>
#include <stdexcept>
#include <string>

#include "containers/config/ConfigRegistry.hpp"
#include "containers/config/ConfigTypes.hpp"
#include "containers/config/detail/ConfigParser.hpp"

// Pull in the built-in implementations that are enabled for this build.
// Downstream projects that only use their own IConfig can leave both macros
// undefined and include this header without pulling in jsoncpp/yaml-cpp.
#if defined(CS_CONFIG_JSONCPP)
#include "containers/config/detail/JsonConfig.hpp"
#endif
#if defined(CS_CONFIG_YAMLCPP)
#include "containers/config/detail/YamlConfig.hpp"
#endif

namespace containers {
namespace config {

namespace detail {

// Registers the built-in implementations on first use. Doing it here (instead
// of relying on static objects in the backend headers) keeps registration from
// depending on static-initialization order, and keeps a static-linked backend
// translation unit from being discarded by the linker.
inline bool registerBuiltinConfigs() {
#if defined(CS_CONFIG_JSONCPP)
    ConfigRegistry::registerConfig("json", []() {
        return std::unique_ptr<IConfig>(new JsonConfig());
    });
#endif
#if defined(CS_CONFIG_YAMLCPP)
    ConfigRegistry::registerConfig("yaml", []() {
        return std::unique_ptr<IConfig>(new YamlConfig());
    });
#endif
    return true;
}

inline void ensureBuiltinConfigs() {
    // Function-local static: initialized exactly once, thread-safe in C++11.
    static const bool registered = registerBuiltinConfigs();
    (void)registered;
}

} // namespace detail

// Public entry point: creates a ConfigParser for a built-in ConfigType or any
// registered name. Throws std::invalid_argument when the name is not
// registered, which is treated as a configuration error in the caller's code.
class ConfigParserFactory {
public:
    static ConfigParser create(ConfigType type) { return create(std::string(toString(type))); }

    static ConfigParser create(const std::string& name) {
        detail::ensureBuiltinConfigs();
        std::unique_ptr<IConfig> config = ConfigRegistry::create(name);
        if (!config) {
            throw std::invalid_argument("config type is not registered: " + name);
        }
        return ConfigParser(std::move(config));
    }
};

} // namespace config
} // namespace containers
