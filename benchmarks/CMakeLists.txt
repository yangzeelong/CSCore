# Collect every Benchmark*.cpp under benchmarks/ (including subdirectories).
file(GLOB_RECURSE ALL_BENCHMARK_SOURCES CONFIGURE_DEPENDS "Benchmark*.cpp")

if(NOT ALL_BENCHMARK_SOURCES)
    message(WARNING "No benchmark sources found - will not build benchmarks")
    return()
endif()

add_executable(bb-core-benchmarks benchmark_main.cpp ${ALL_BENCHMARK_SOURCES})
bb_core_enable_warnings(bb-core-benchmarks)
target_link_libraries(bb-core-benchmarks PRIVATE
    bb-core-stdx
    bb-core-collections
    bb-core-concurrency
    bb-core-encoding
    benchmark::benchmark)

add_test(NAME bb-core-benchmarks COMMAND bb-core-benchmarks)
