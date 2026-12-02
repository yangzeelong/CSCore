# Collect every Benchmark*.cpp under benchmarks/ (including subdirectories).
file(GLOB_RECURSE ALL_BENCHMARK_SOURCES CONFIGURE_DEPENDS "Benchmark*.cpp")

if(NOT ALL_BENCHMARK_SOURCES)
    message(WARNING "No benchmark sources found - will not build benchmarks")
    return()
endif()

add_executable(cscore_benchmarks benchmark_main.cpp ${ALL_BENCHMARK_SOURCES})
cscore_enable_warnings(cscore_benchmarks)
target_link_libraries(cscore_benchmarks PRIVATE
    cscore_stdx
    cscore_collections
    cscore_concurrency
    benchmark::benchmark)

add_test(NAME cscore_benchmarks COMMAND cscore_benchmarks)
