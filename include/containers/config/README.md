# config/ — 配置解析

格式无关的配置解析：jsoncpp / yaml-cpp 双实现，运行时选择；下游可注册自定义实现；结构体可按字段解析。

## 类图

```mermaid
classDiagram
    class ConfigParserFactory {
        +create(ConfigType) ConfigParser
        +create(string) ConfigParser
    }
    class ConfigParser {
        +parseFile(path) Result
        +parseString(text) Result
        +get~T~(key) Result
        +get~T~(key, index) Result
        +set~T~(key, value) Result
        +save(path) Result
    }
    class IConfig {
        <<interface>>
        +parseFile(path) ConfigStatus
        +parseString(text) ConfigStatus
        +has(key) bool
        +getString(key, out) ConfigStatus
        +getArray(key, out) ConfigStatus
        +setScalar(key, type, text) ConfigStatus
        +setArray(key, items) ConfigStatus
        +save(path) ConfigStatus
    }
    class JsonConfig
    class YamlConfig
    class ConfigRegistry {
        +registerConfig(name, factory)
        +create(name) IConfig
    }
    class ConfigSerde~T~ {
        +parse(parser, prefix) Result
        +write(parser, prefix, obj) Result
    }
    class ConfigValue~T~ {
        +parse(text) Result
        +toString(value) string
        +type() ConfigNodeType
    }
    class ConfigStatus {
        +Code code
        +string message
        +isOk() bool
    }

    ConfigParserFactory --> ConfigRegistry : uses
    ConfigParserFactory --> ConfigParser : creates
    ConfigParser --> IConfig : holds
    JsonConfig --|> IConfig
    YamlConfig --|> IConfig
    ConfigParser ..> ConfigSerde : struct types
    ConfigParser ..> ConfigValue : scalar types
    IConfig ..> ConfigStatus : returns
```

## 类职责

| 类 | 文件 | 职责 |
| --- | --- | --- |
| `ConfigParserFactory` | `ConfigParserFactory.hpp` | 对外入口，`create(ConfigType)` / `create(name)` 返回 `ConfigParser` |
| `ConfigParser` | `detail/ConfigParser.hpp` | 内部 facade，`get<T>` / `set<T>` / `parseFile` / `save`；用户通过 `auto` 接收 |
| `IConfig` | `IConfig.hpp` | 配置接口，jsoncpp / yaml-cpp / 自定义实现实现它 |
| `ConfigRegistry` | `ConfigRegistry.hpp` | 实现注册表（name → factory，加锁）+ `CS_CONFIG_REGISTER` 宏 |
| `JsonConfig` | `detail/JsonConfig.hpp` | jsoncpp 实现 |
| `YamlConfig` | `detail/YamlConfig.hpp` | yaml-cpp 实现 |
| `ConfigValue<T>` | `ConfigValue.hpp` | 单值转换（string ↔ T），特化点 |
| `ConfigSerde<T>` | `ConfigSerde.hpp` | 结构体字段解析，`CS_CONFIG_SERDE` 宏生成特化 |
| `ConfigStatus` | `ConfigTypes.hpp` | 操作结果（`Ok` / 错误码 + 消息） |

## 使用

### 内置实现

```cpp
#include <containers/config/ConfigParserFactory.hpp>

auto parser = containers::config::ConfigParserFactory::create(
    containers::config::ConfigType::Json);
parser.parseString(R"({"port": 8080})");
int port = parser.getOr<int>("port", 0);
```

### 自定义实现

```cpp
#include <containers/config/ConfigParserFactory.hpp>

class MyTomlConfig : public containers::config::IConfig {
    // 实现 8 个纯虚方法
};

CS_CONFIG_REGISTER("toml", MyTomlConfig)

auto parser = containers::config::ConfigParserFactory::create("toml");
```

### 结构体解析

```cpp
struct ServerConfig {
    std::string host;
    int port;
    bool tls;
};

CS_CONFIG_SERDE(ServerConfig, host, port, CS_OPT(tls))

auto cfg = parser.get<ServerConfig>("server");
parser.set<ServerConfig>("server", cfg);
```

字段默认必选，`CS_OPT(x)` 标记可选；最多 32 个字段。

## 文件结构

```
config/
├── ConfigTypes.hpp          枚举 + ConfigStatus
├── ConfigValue.hpp          ConfigValue<T> 特化
├── IConfig.hpp              配置接口
├── ConfigRegistry.hpp       注册表 + 注册宏
├── ConfigParserFactory.hpp  对外入口
├── ConfigSerde.hpp          结构体注册
└── detail/
    ├── ConfigParser.hpp     内部 facade
    ├── KeyPath.hpp          点路径分割
    ├── JsonConfig.hpp       jsoncpp 实现
    └── YamlConfig.hpp       yaml-cpp 实现
```
