#include "bbcore/stdx/FunctionRef.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <type_traits>
#include <vector>

using bbcore::FunctionRef;

namespace {

int FreeAdd(int a, int b) { return a + b; }

void FreeAccumulate(int& out, int delta) { out += delta; }

struct StatefulAdder {
    int base = 0;
    int operator()(int x) {
        base += x;
        return base;
    }
};

struct ConstOnlyMultiplier {
    int factor = 3;
    int operator()(int x) const { return x * factor; }
};

int ApplyInt(int x, FunctionRef<int(int)> fn) { return fn(x); }

int ApplyConstInt(int x, FunctionRef<int(int) const> fn) { return fn(x); }

void ForEach(const std::vector<int>& values, FunctionRef<void(int)> visitor) {
    for (int v : values) {
        visitor(v);
    }
}

}  // namespace

TEST(FunctionRefTest, SizeAndTrivialCopy) {
    EXPECT_EQ(sizeof(FunctionRef<void()>), 2u * sizeof(void*));
    EXPECT_EQ(sizeof(FunctionRef<int(int, int)>), 2u * sizeof(void*));
    EXPECT_TRUE((std::is_trivially_copyable<FunctionRef<int(int)>>::value));
}

TEST(FunctionRefTest, EmptyAndNullptr) {
    FunctionRef<int(int, int)> empty;
    EXPECT_FALSE(static_cast<bool>(empty));
    EXPECT_TRUE(empty == nullptr);
    EXPECT_TRUE(nullptr == empty);
    EXPECT_FALSE(empty != nullptr);

    FunctionRef<int(int, int)> nullRef(nullptr);
    EXPECT_FALSE(static_cast<bool>(nullRef));

    int (*nullFn)(int, int) = nullptr;
    FunctionRef<int(int, int)> fromNullPtr(nullFn);
    EXPECT_FALSE(static_cast<bool>(fromNullPtr));

    FunctionRef<int(int, int)> bound(&FreeAdd);
    EXPECT_TRUE(static_cast<bool>(bound));
    EXPECT_TRUE(bound != nullptr);
    bound = nullptr;
    EXPECT_FALSE(static_cast<bool>(bound));
}

TEST(FunctionRefTest, FreeFunctionAndVoidReturn) {
    FunctionRef<int(int, int)> add(&FreeAdd);
    EXPECT_EQ(add(3, 4), 7);

    // Non-void function bound to void-returning FunctionRef ignores return value.
    FunctionRef<void(int, int)> ignored(&FreeAdd);
    ignored(1, 2);

    int total = 10;
    FunctionRef<void(int&, int)> acc(&FreeAccumulate);
    acc(total, 5);
    EXPECT_EQ(total, 15);
}

TEST(FunctionRefTest, LambdasAndStatefulFunctors) {
    int factor = 5;
    EXPECT_EQ(ApplyInt(6, [factor](int x) { return x * factor; }), 30);

    // Mutable lambda
    int count = 0;
    auto mutableLambda = [count](int x) mutable {
        count += x;
        return count;
    };
    FunctionRef<int(int)> mutRef(mutableLambda);
    EXPECT_EQ(mutRef(3), 3);
    EXPECT_EQ(mutRef(4), 7);

    StatefulAdder adder{10};
    EXPECT_EQ(ApplyInt(5, adder), 15);
    EXPECT_EQ(adder.base, 15);

    std::vector<int> values = {1, 2, 3, 4};
    int sum = 0;
    ForEach(values, [&sum](int v) { sum += v; });
    EXPECT_EQ(sum, 10);
}

TEST(FunctionRefTest, MoveOnlyArgumentAndCapture) {
    auto ptr = std::unique_ptr<int>(new int(42));
    auto reader = [&ptr](std::unique_ptr<int> extra) { return *ptr + *extra; };
    FunctionRef<int(std::unique_ptr<int>)> ref(reader);
    EXPECT_EQ(ref(std::unique_ptr<int>(new int(8))), 50);
}

TEST(FunctionRefTest, ConstQualifiedSignature) {
    const ConstOnlyMultiplier mult{4};
    EXPECT_EQ(ApplyConstInt(7, mult), 28);
    EXPECT_EQ(ApplyConstInt(7, [](int x) { return x + 1; }), 8);

    // Non-const-only functor must NOT be accepted by const FunctionRef.
    EXPECT_FALSE((std::is_constructible<FunctionRef<int(int) const>, StatefulAdder&>::value));
    EXPECT_TRUE((std::is_constructible<FunctionRef<int(int)>, StatefulAdder&>::value));
    EXPECT_TRUE((std::is_constructible<FunctionRef<int(int) const>, const ConstOnlyMultiplier&>::value));
}

TEST(FunctionRefTest, CopyPreservesTarget) {
    int offset = 100;
    auto lambda = [offset](int x) { return x + offset; };
    FunctionRef<int(int)> a(lambda);
    FunctionRef<int(int)> b = a;
    EXPECT_EQ(b(23), 123);
}
