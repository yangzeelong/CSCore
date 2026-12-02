file(GLOB_RECURSE CUR_TEST_SOURCES CONFIGURE_DEPENDS "**Test.cpp")
# Config tests have dedicated targets below because they need optional implementations.
list(FILTER CUR_TEST_SOURCES EXCLUDE REGEX "/config/")

if(NOT CUR_TEST_SOURCES)
    message(WARNING "No test sources found - will not build unit tests")
    return()
endif()

add_executable(cscore_tests gtest_main.cpp ${CUR_TEST_SOURCES})
cscore_enable_warnings(cscore_tests)
target_link_libraries(cscore_tests PRIVATE
    cscore_stdx
    cscore_collections
    cscore_concurrency
    cscore_cli
    GTest::gtest)

add_test(NAME cscore_tests COMMAND cscore_tests)

if(WITH_CONFIG)
    # No built-in macro: proves a downstream IConfig works on its own.
    add_executable(cscore_config_tests_custom config/ConfigParserTest.cpp gtest_main.cpp)
    cscore_enable_warnings(cscore_config_tests_custom)
    target_link_libraries(cscore_config_tests_custom PRIVATE
        cscore_config GTest::gtest)
    add_test(NAME cscore_config_tests_custom COMMAND cscore_config_tests_custom)
endif()

set(CONFIG_TEST_SOURCES
    config/ConfigParserTest.cpp
    config/ConfigValueTest.cpp
    config/ConfigSerdeTest.cpp)

if(WITH_CONFIG_JSONCPP)
    add_executable(cscore_config_tests_json ${CONFIG_TEST_SOURCES} gtest_main.cpp)
    cscore_enable_warnings(cscore_config_tests_json)
    target_compile_definitions(cscore_config_tests_json PRIVATE CS_CONFIG_JSONCPP)
    target_link_libraries(cscore_config_tests_json PRIVATE
        cscore_config jsoncpp_static GTest::gtest)
    add_test(NAME cscore_config_tests_json COMMAND cscore_config_tests_json)
endif()

if(WITH_CONFIG_YAMLCPP)
    add_executable(cscore_config_tests_yaml ${CONFIG_TEST_SOURCES} gtest_main.cpp)
    cscore_enable_warnings(cscore_config_tests_yaml)
    target_compile_definitions(cscore_config_tests_yaml PRIVATE CS_CONFIG_YAMLCPP)
    target_link_libraries(cscore_config_tests_yaml PRIVATE
        cscore_config yaml-cpp::yaml-cpp GTest::gtest)
    add_test(NAME cscore_config_tests_yaml COMMAND cscore_config_tests_yaml)
endif()

if(WITH_CONFIG_JSONCPP AND WITH_CONFIG_YAMLCPP)
    # Both implementations in one binary: proves one application can use both.
    add_executable(cscore_config_tests_both ${CONFIG_TEST_SOURCES} gtest_main.cpp)
    cscore_enable_warnings(cscore_config_tests_both)
    target_compile_definitions(cscore_config_tests_both PRIVATE
        CS_CONFIG_JSONCPP CS_CONFIG_YAMLCPP)
    target_link_libraries(cscore_config_tests_both PRIVATE
        cscore_config jsoncpp_static yaml-cpp::yaml-cpp GTest::gtest)
    add_test(NAME cscore_config_tests_both COMMAND cscore_config_tests_both)
endif()
