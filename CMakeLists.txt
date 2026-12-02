cmake_minimum_required(VERSION 3.16 FATAL_ERROR)

project(Containers VERSION 0.1.0 LANGUAGES CXX)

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
# `containers` target stays as the umbrella that links all of them.
include(GNUInstallDirs)

function(containers_add_component name)
    add_library(containers_${name} INTERFACE)
    add_library(Containers::${name} ALIAS containers_${name})
    # EXPORT_NAME makes the installed target Containers::<name> instead of
    # Containers::containers_<name>.
    set_target_properties(containers_${name} PROPERTIES EXPORT_NAME ${name})
    target_include_directories(containers_${name} INTERFACE
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
endfunction()

# Config.hpp is the shared feature shim, so it travels with stdx.
containers_add_component(stdx)
containers_add_component(common)
containers_add_component(collections)
containers_add_component(concurrency)
containers_add_component(cli)
containers_add_component(config)

# Actual header dependencies: common is the dependency-free utility layer,
# SlotMap uses Optional, the queues use Optional, the CLI parser uses
# Any/Result/Config, and the config parser uses Result + common.
target_link_libraries(containers_collections INTERFACE containers_stdx)
target_link_libraries(containers_concurrency INTERFACE containers_stdx)
target_link_libraries(containers_cli INTERFACE containers_stdx)
target_link_libraries(containers_config INTERFACE containers_stdx containers_common)

# Umbrella target: keeps Containers::containers working for existing consumers.
add_library(containers INTERFACE)
add_library(Containers::containers ALIAS containers)
target_link_libraries(containers INTERFACE
    containers_stdx
    containers_common
    containers_collections
    containers_concurrency
    containers_cli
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
# Downstream projects find this package with find_package(Containers CONFIG) and
# link Containers::containers. The headers are header-only with no third-party
# runtime dependency.
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(CONTAINERS_CMAKE_INSTALL_DIR ${CMAKE_INSTALL_LIBDIR}/cmake/Containers)

install(TARGETS
    containers
    containers_stdx
    containers_common
    containers_collections
    containers_concurrency
    containers_cli
    EXPORT containersTargets)

# The config target is only meaningful when the component is enabled.
if(WITH_CONFIG)
    install(TARGETS containers_config EXPORT containersTargets)
endif()

install(DIRECTORY ${PROJECT_SOURCE_DIR}/include/containers
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

install(EXPORT containersTargets
    FILE ContainersTargets.cmake
    NAMESPACE Containers::
    DESTINATION ${CONTAINERS_CMAKE_INSTALL_DIR})

configure_package_config_file(
    cmake/ContainersConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/ContainersConfig.cmake
    INSTALL_DESTINATION ${CONTAINERS_CMAKE_INSTALL_DIR})

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/ContainersConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/ContainersConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/ContainersConfigVersion.cmake
    DESTINATION ${CONTAINERS_CMAKE_INSTALL_DIR})
