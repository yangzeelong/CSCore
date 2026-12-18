#include "bbcore/stdx/Span.hpp"

#include "bbcore/collections/SmallVec.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

using bbcore::Span;
using bbcore::asBytes;
using bbcore::asWritableBytes;
using bbcore::makeSpan;

namespace {

struct Base {
    int x = 0;
};
struct Derived : Base {
    int y = 0;
};

int SumConstSpan(Span<const int> values) {
    int total = 0;
    for (int v : values) {
        total += v;
    }
    return total;
}

}  // namespace

TEST(SpanTest, DefaultEmpty) {
    Span<int> s;
    EXPECT_EQ(s.data(), nullptr);
    EXPECT_EQ(s.size(), 0u);
    EXPECT_EQ(s.sizeBytes(), 0u);
    EXPECT_TRUE(s.empty());
    EXPECT_EQ(s.begin(), s.end());
}

TEST(SpanTest, ConstructFromPointersAndArrays) {
    int raw[4] = {10, 20, 30, 40};
    Span<int> fromPtr(raw, 4);
    EXPECT_EQ(fromPtr.size(), 4u);
    EXPECT_EQ(fromPtr.sizeBytes(), 4u * sizeof(int));
    EXPECT_EQ(fromPtr.front(), 10);
    EXPECT_EQ(fromPtr.back(), 40);

    Span<int> fromRange(raw + 1, raw + 3);
    ASSERT_EQ(fromRange.size(), 2u);
    EXPECT_EQ(fromRange[0], 20);
    EXPECT_EQ(fromRange[1], 30);

    // Literal 0 must unambiguously match (pointer, size_type) rather than (pointer, pointer).
    Span<int> zeroFromRaw(raw, 0);
    EXPECT_TRUE(zeroFromRaw.empty());
    EXPECT_EQ(zeroFromRaw.data(), raw);

    Span<int> zeroFromNull(nullptr, 0);
    EXPECT_TRUE(zeroFromNull.empty());
    EXPECT_EQ(zeroFromNull.data(), nullptr);

    Span<const int> constFromRange(raw, raw + 4);
    EXPECT_EQ(constFromRange.size(), 4u);

    Span<int> fromCArray(raw);
    EXPECT_EQ(fromCArray.size(), 4u);
    fromCArray[2] = 99;
    EXPECT_EQ(raw[2], 99);

    std::array<int, 3> stdArr = {{1, 2, 3}};
    Span<int> fromStdArr(stdArr);
    EXPECT_EQ(fromStdArr.size(), 3u);
    EXPECT_EQ(fromStdArr[1], 2);

    const std::array<int, 3> constStdArr = {{4, 5, 6}};
    Span<const int> fromConstStdArr(constStdArr);
    EXPECT_EQ(fromConstStdArr.size(), 3u);
    EXPECT_EQ(fromConstStdArr[2], 6);
}

TEST(SpanTest, ConstructFromContainersAndConstConversion) {
    std::vector<int> vec = {1, 2, 3, 4};
    Span<int> mutableSpan(vec);
    EXPECT_EQ(mutableSpan.size(), 4u);
    mutableSpan[0] = 42;
    EXPECT_EQ(vec[0], 42);

    // Span<T> -> Span<const T>
    Span<const int> constSpan = mutableSpan;
    EXPECT_EQ(constSpan.data(), vec.data());
    EXPECT_EQ(constSpan.size(), 4u);

    // const vector -> Span<const int>
    const std::vector<int> constVec = {5, 6, 7};
    EXPECT_EQ(SumConstSpan(constVec), 18);

    // Temporary vector binds to Span<const int> parameter
    EXPECT_EQ(SumConstSpan(std::vector<int>{1, 2, 3}), 6);

    // Works seamlessly with bbcore::SmallVec
    bbcore::SmallVec<int, 4> sv;
    sv.push_back(7);
    sv.push_back(8);
    EXPECT_EQ(SumConstSpan(sv), 15);
}

TEST(SpanTest, RejectsDerivedToBaseArraySlicing) {
    EXPECT_FALSE((std::is_convertible<Span<Derived>, Span<Base>>::value));
    EXPECT_FALSE((std::is_convertible<Span<const int>, Span<int>>::value));
    EXPECT_TRUE((std::is_convertible<Span<int>, Span<const int>>::value));
}

TEST(SpanTest, SubspansAndBounds) {
    std::vector<int> vec = {0, 1, 2, 3, 4, 5};
    Span<int> s(vec);

    Span<int> head = s.first(2);
    ASSERT_EQ(head.size(), 2u);
    EXPECT_EQ(head[0], 0);
    EXPECT_EQ(head[1], 1);

    Span<int> tail = s.last(2);
    ASSERT_EQ(tail.size(), 2u);
    EXPECT_EQ(tail[0], 4);
    EXPECT_EQ(tail[1], 5);

    Span<int> mid = s.subspan(2, 3);
    ASSERT_EQ(mid.size(), 3u);
    EXPECT_EQ(mid[0], 2);
    EXPECT_EQ(mid[2], 4);

    Span<int> rest = s.subspan(4);
    ASSERT_EQ(rest.size(), 2u);
    EXPECT_EQ(rest[0], 4);
    EXPECT_EQ(rest[1], 5);

    Span<int> emptyEnd = s.subspan(6);
    EXPECT_TRUE(emptyEnd.empty());

    EXPECT_EQ(s.at(3), 3);
    EXPECT_THROW((void)s.at(6), std::out_of_range);
}

TEST(SpanTest, ReverseIteration) {
    std::vector<int> vec = {1, 2, 3};
    Span<int> s(vec);
    std::vector<int> reversed(s.rbegin(), s.rend());
    ASSERT_EQ(reversed.size(), 3u);
    EXPECT_EQ(reversed[0], 3);
    EXPECT_EQ(reversed[1], 2);
    EXPECT_EQ(reversed[2], 1);
}

TEST(SpanTest, AsBytesAndWritableBytes) {
    std::uint32_t words[2] = {0x11223344u, 0x55667788u};
    Span<std::uint32_t> s(words);

    Span<const std::uint8_t> roBytes = asBytes(s);
    EXPECT_EQ(roBytes.size(), 8u);
    EXPECT_EQ(roBytes.data(), reinterpret_cast<const std::uint8_t*>(words));

    Span<std::uint8_t> rwBytes = asWritableBytes(s);
    EXPECT_EQ(rwBytes.size(), 8u);
    rwBytes[0] = 0xAAu;
    EXPECT_EQ(roBytes[0], 0xAAu);
}

TEST(SpanTest, MakeSpanHelpers) {
    int arr[3] = {3, 4, 5};
    auto s1 = makeSpan(arr);
    EXPECT_EQ(s1.size(), 3u);

    auto s2 = makeSpan(arr, 2);
    EXPECT_EQ(s2.size(), 2u);

    auto s3 = makeSpan(arr, arr + 3);
    EXPECT_EQ(s3.size(), 3u);

    std::vector<int> vec = {9, 8};
    auto s4 = makeSpan(vec);
    EXPECT_EQ(s4.size(), 2u);

    const std::vector<int> cvec = {7, 6};
    auto s5 = makeSpan(cvec);
    EXPECT_TRUE((std::is_same<decltype(s5), Span<const int>>::value));
    EXPECT_EQ(s5.size(), 2u);

    std::array<int, 2> stdArr = {{1, 2}};
    auto s6 = makeSpan(stdArr);
    EXPECT_EQ(s6.size(), 2u);

    const std::array<int, 2> cStdArr = {{3, 4}};
    auto s7 = makeSpan(cStdArr);
    EXPECT_TRUE((std::is_same<decltype(s7), Span<const int>>::value));
    EXPECT_EQ(s7.size(), 2u);
}
