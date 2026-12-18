#include "bbcore/stdx/Span.hpp"

#include <benchmark/benchmark.h>

#include <cstddef>
#include <cstdint>
#include <numeric>
#include <vector>

namespace {

std::int64_t SumSpan(bbcore::Span<const int> values) {
    std::int64_t acc = 0;
    for (int v : values) {
        acc += v;
    }
    return acc;
}

}  // namespace

static void BM_SpanIterate(benchmark::State& state) {
    std::vector<int> data(static_cast<std::size_t>(state.range(0)));
    std::iota(data.begin(), data.end(), 1);
    const bbcore::Span<const int> view(data);

    for (auto _ : state) {
        std::int64_t sum = SumSpan(view);
        benchmark::DoNotOptimize(sum);
    }
}
BENCHMARK(BM_SpanIterate)->Arg(64)->Arg(1024);

static void BM_SpanSubspan(benchmark::State& state) {
    std::vector<int> data(1024, 7);
    const bbcore::Span<const int> view(data);

    for (auto _ : state) {
        auto slice = view.subspan(128, 256).first(64).last(16);
        benchmark::DoNotOptimize(slice);
    }
}
BENCHMARK(BM_SpanSubspan);
