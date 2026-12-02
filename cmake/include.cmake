if(WITH_TESTING)
    include("cmake/3rdparty/gtest.cmake")
endif()

if(WITH_BENCHMARK)
    include("cmake/3rdparty/gbenchmark.cmake")
endif()

if(WITH_CONFIG)
    # Built-in implementations are optional: a project that only registers its
    # own IConfig can enable WITH_CONFIG without either of them.
    if(WITH_CONFIG_JSONCPP)
        include("cmake/3rdparty/jsoncpp.cmake")
    endif()
    if(WITH_CONFIG_YAMLCPP)
        include("cmake/3rdparty/yamlcpp.cmake")
    endif()
elseif(WITH_CONFIG_JSONCPP OR WITH_CONFIG_YAMLCPP)
    message(WARNING
        "WITH_CONFIG_JSONCPP / WITH_CONFIG_YAMLCPP are ignored because WITH_CONFIG=OFF")
endif()

include("cmake/Summary.cmake")
