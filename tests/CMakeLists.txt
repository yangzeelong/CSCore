file(GLOB_RECURSE CUR_TEST_SOURCES CONFIGURE_DEPENDS "**Test.cpp")
# Config tests have dedicated targets below because they need optional implementations.
list(FILTER CUR_TEST_SOURCES EXCLUDE REGEX "/config/")

if(NOT CUR_TEST_SOURCES)
    message(WARNING "No test sources found - will not build unit tests")
    return()
endif()

add_executable(containers_tests gtest_main.cpp ${CUR_TEST_SOURCES})
containers_enable_warnings(containers_tests)
target_link_libraries(containers_tests PRIVATE
    containers_stdx
    containers_collections
    containers_concurrency
    containers_cli
    GTest::gtest)

add_test(NAME containers_tests COMMAND containers_tests)

if(WITH_CONFIG)
    # No built-in macro: proves a downstream IConfig works on its own.
    add_executable(containers_config_tests_custom config/ConfigParserTest.cpp gtest_main.cpp)
    containers_enable_warnings(containers_config_tests_custom)
    target_link_libraries(containers_config_tests_custom PRIVATE
        containers_config GTest::gtest)
    add_test(NAME containers_config_tests_custom COMMAND containers_config_tests_custom)
endif()

set(CONFIG_TEST_SOURCES
    config/ConfigParserTest.cpp
    config/ConfigValueTest.cpp
    config/ConfigSerdeTest.cpp)

if(WITH_CONFIG_JSONCPP)
    add_executable(containers_config_tests_json ${CONFIG_TEST_SOURCES} gtest_main.cpp)
    containers_enable_warnings(containers_config_tests_json)
    target_compile_definitions(containers_config_tests_json PRIVATE CS_CONFIG_JSONCPP)
    target_link_libraries(containers_config_tests_json PRIVATE
        containers_config jsoncpp_static GTest::gtest)
    add_test(NAME containers_config_tests_json COMMAND containers_config_tests_json)
endif()

if(WITH_CONFIG_YAMLCPP)
    add_executable(containers_config_tests_yaml ${CONFIG_TEST_SOURCES} gtest_main.cpp)
    containers_enable_warnings(containers_config_tests_yaml)
    target_compile_definitions(containers_config_tests_yaml PRIVATE CS_CONFIG_YAMLCPP)
    target_link_libraries(containers_config_tests_yaml PRIVATE
        containers_config yaml-cpp::yaml-cpp GTest::gtest)
    add_test(NAME containers_config_tests_yaml COMMAND containers_config_tests_yaml)
endif()

if(WITH_CONFIG_JSONCPP AND WITH_CONFIG_YAMLCPP)
    # Both implementations in one binary: proves one application can use both.
    add_executable(containers_config_tests_both ${CONFIG_TEST_SOURCES} gtest_main.cpp)
    containers_enable_warnings(containers_config_tests_both)
    target_compile_definitions(containers_config_tests_both PRIVATE
        CS_CONFIG_JSONCPP CS_CONFIG_YAMLCPP)
    target_link_libraries(containers_config_tests_both PRIVATE
        containers_config jsoncpp_static yaml-cpp::yaml-cpp GTest::gtest)
    add_test(NAME containers_config_tests_both COMMAND containers_config_tests_both)
endif()
