cmake_minimum_required(VERSION 3.16 FATAL_ERROR)

project(CSCore VERSION 0.1.0 LANGUAGES CXX)

# C++14 deliberately: every public header, test and benchmark targets the same
# C++14 baseline, so downstream projects on C++14 can adopt the library as-is.
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

set(PROJECT_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
set(INSTALL_ROOT ${PROJECT_ROOT}/install)

### Options
option(WITH_TESTING "Enable testing (googletest)" ON)
option(WITH_BENCHMARK "Enable benchmark (google benchmark)" ON)
option(WITH_CONFIG "Enable the config component (jsoncpp / yaml-cpp implementations)" OFF)
option(WITH_CONFIG_JSONCPP "Enable the jsoncpp implementation for config" OFF)
option(WITH_CONFIG_YAMLCPP "Enable the yaml-cpp implementation for config" OFF)

if(NOT DEFINED CMAKE_BUILD_TYPE)
    message(STATUS "No build type specified, defaulting to Release")
    set(CMAKE_BUILD_TYPE "Release")
endif()

if(CMAKE_INSTALL_PREFIX STREQUAL "" OR CMAKE_INSTALL_PREFIX STREQUAL "/usr/local"
   OR CMAKE_INSTALL_PREFIX MATCHES "^[A-Za-z]:/Program Files")
    set(CMAKE_INSTALL_PREFIX ${INSTALL_ROOT})
endif()

# The Clang GNU-style driver on Windows defaults to the static CRT while
# googletest is forced to the shared CRT, which makes lld-link reject the link
# with /failifmismatch. Pin every target (ours and FetchContent's) to the DLL
# runtime so the ABI matches across the whole build.
if(WIN32 AND CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NOT MSVC)
    add_compile_options(-fms-runtime-lib=dll)
    add_link_options(-fms-runtime-lib=dll)
endif()

### Custom cmake (pulls in googletest and google benchmark via FetchContent)
include("cmake/include.cmake")
include("cmake/Utils.cmake")

# The library is header-only. Each functional group gets its own INTERFACE
# target so downstream projects can depend on just the headers they use; the
# `cscore` target stays as the umbrella that links all of them.
include(GNUInstallDirs)

function(cscore_add_component name)
    add_library(cscore_${name} INTERFACE)
    add_library(CSCore::${name} ALIAS cscore_${name})
    # EXPORT_NAME makes the installed target CSCore::<name> instead of
    # CSCore::cscore_<name>.
    set_target_properties(cscore_${name} PROPERTIES EXPORT_NAME ${name})
    target_include_directories(cscore_${name} INTERFACE
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
endfunction()

# CompilerFeatures.hpp is the shared feature shim, so it travels with stdx.
cscore_add_component(stdx)
cscore_add_component(common)
cscore_add_component(collections)
cscore_add_component(concurrency)
cscore_add_component(cli)
cscore_add_component(config)

# Actual header dependencies: common is the dependency-free utility layer,
# SlotMap uses Optional, the queues use Optional, the CLI parser uses
# Any/Result/Config, and the config parser uses Result + common.
target_link_libraries(cscore_collections INTERFACE cscore_stdx)
target_link_libraries(cscore_concurrency INTERFACE cscore_stdx)
target_link_libraries(cscore_cli INTERFACE cscore_stdx)
target_link_libraries(cscore_config INTERFACE cscore_stdx cscore_common)

# Umbrella target: keeps CSCore::CSCore working for existing consumers.
add_library(cscore INTERFACE)
add_library(CSCore::CSCore ALIAS cscore)
set_target_properties(cscore PROPERTIES EXPORT_NAME CSCore)
target_link_libraries(cscore INTERFACE
    cscore_stdx
    cscore_common
    cscore_collections
    cscore_concurrency
    cscore_cli
)

if(WITH_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()

if(WITH_BENCHMARK)
    add_subdirectory(benchmarks)
endif()

### Install / package config
#
# Downstream projects find this package with find_package(CSCore CONFIG) and
# link CSCore::CSCore. The headers are header-only with no third-party
# runtime dependency.
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(CSCORE_CMAKE_INSTALL_DIR ${CMAKE_INSTALL_LIBDIR}/cmake/CSCore)

install(TARGETS
    cscore
    cscore_stdx
    cscore_common
    cscore_collections
    cscore_concurrency
    cscore_cli
    EXPORT CSCoreTargets)

# The config target is only meaningful when the component is enabled.
if(WITH_CONFIG)
    install(TARGETS cscore_config EXPORT CSCoreTargets)
endif()

install(DIRECTORY ${PROJECT_SOURCE_DIR}/include/cscore
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

install(EXPORT CSCoreTargets
    FILE CSCoreTargets.cmake
    NAMESPACE CSCore::
    DESTINATION ${CSCORE_CMAKE_INSTALL_DIR})

configure_package_config_file(
    cmake/CSCoreConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/CSCoreConfig.cmake
    INSTALL_DESTINATION ${CSCORE_CMAKE_INSTALL_DIR})

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/CSCoreConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/CSCoreConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/CSCoreConfigVersion.cmake
    DESTINATION ${CSCORE_CMAKE_INSTALL_DIR})
