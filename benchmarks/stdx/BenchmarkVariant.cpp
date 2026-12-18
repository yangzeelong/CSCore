#include "bbcore/stdx/Variant.hpp"

#include <benchmark/benchmark.h>

#include <cstdint>
#include <string>

static void BM_VariantVisitInt(benchmark::State& state) {
    bbcore::Variant<int, double, std::string> v(42);
    auto visitor = bbcore::makeOverloaded(
        [](int x) { return static_cast<std::int64_t>(x + 1); },
        [](double d) { return static_cast<std::int64_t>(d); },
        [](const std::string& s) { return static_cast<std::int64_t>(s.size()); });

    for (auto _ : state) {
        std::int64_t res = bbcore::visit(visitor, v);
        benchmark::DoNotOptimize(res);
    }
}
BENCHMARK(BM_VariantVisitInt);

static void BM_VariantSwitchAlternative(benchmark::State& state) {
    bbcore::Variant<int, double, std::int64_t> v(1);
    int i = 0;

    for (auto _ : state) {
        if ((i & 1) == 0) {
            v = static_cast<double>(i);
        } else {
            v = static_cast<std::int64_t>(i);
        }
        ++i;
        std::size_t idx = v.index();
        benchmark::DoNotOptimize(idx);
    }
}
BENCHMARK(BM_VariantSwitchAlternative);
