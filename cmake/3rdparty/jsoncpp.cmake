include(FetchContent)

FetchContent_Declare(jsoncpp
    URL https://github.com/open-source-parsers/jsoncpp/archive/refs/tags/1.9.5.zip)
set(JSONCPP_WITH_TESTS OFF CACHE BOOL "" FORCE)
set(JSONCPP_WITH_POST_BUILD_UNITTEST OFF CACHE BOOL "" FORCE)
set(JSONCPP_WITH_PKGCONFIG_SUPPORT OFF CACHE BOOL "" FORCE)
set(JSONCPP_WITH_CMAKE_PACKAGE OFF CACHE BOOL "" FORCE)
# jsoncpp 1.9.5 defaults all three library kinds to ON. On Windows the shared
# import library and the object library both emit lib/jsoncpp.lib, which makes
# ninja reject the build with "multiple rules generate". Keep only the static
# library so the dependency stays a build-time artifact.
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(BUILD_STATIC_LIBS ON CACHE BOOL "" FORCE)
set(BUILD_OBJECT_LIBS OFF CACHE BOOL "" FORCE)

# jsoncpp 1.9.5 has no option to skip its install rules. Add the dependency
# with EXCLUDE_FROM_ALL so its install rules are ignored instead of installing
# headers/libraries into the Containers prefix (and instead of cleaning them up
# afterwards, which could delete files owned by someone else).
FetchContent_GetProperties(jsoncpp)
if(NOT jsoncpp_POPULATED)
    FetchContent_Populate(jsoncpp)
    add_subdirectory(${jsoncpp_SOURCE_DIR} ${jsoncpp_BINARY_DIR} EXCLUDE_FROM_ALL)
endif()
