#include "bbcore/stdx/FunctionRef.hpp"

#include <benchmark/benchmark.h>

#include <cstdint>
#include <functional>

namespace {

int InvokeRef(bbcore::FunctionRef<int(int)> fn, int x) { return fn(x); }

int InvokeStdFunction(const std::function<int(int)>& fn, int x) { return fn(x); }

}  // namespace

static void BM_FunctionRefCapture(benchmark::State& state) {
    int a = 3;
    int b = 7;
    int c = 11;
    int d = 13;
    int acc = 0;

    for (auto _ : state) {
        acc += InvokeRef([a, b, c, d](int x) { return (x * a + b) ^ (c + d); }, acc & 255);
        benchmark::DoNotOptimize(acc);
    }
}
BENCHMARK(BM_FunctionRefCapture);

static void BM_StdFunctionCapture(benchmark::State& state) {
    int a = 3;
    int b = 7;
    int c = 11;
    int d = 13;
    int acc = 0;

    for (auto _ : state) {
        acc += InvokeStdFunction([a, b, c, d](int x) { return (x * a + b) ^ (c + d); }, acc & 255);
        benchmark::DoNotOptimize(acc);
    }
}
BENCHMARK(BM_StdFunctionCapture);
