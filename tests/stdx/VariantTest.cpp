#include "bbcore/stdx/Variant.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using bbcore::BadVariantAccess;
using bbcore::InPlaceIndexT;
using bbcore::InPlaceTypeT;
using bbcore::Monostate;
using bbcore::Variant;
using bbcore::get;
using bbcore::getIf;
using bbcore::holdsAlternative;
using bbcore::makeOverloaded;
using bbcore::visit;

namespace {

struct LifetimeCounter {
    static int alive;
    int value;

    explicit LifetimeCounter(int v = 0) : value(v) { ++alive; }
    LifetimeCounter(const LifetimeCounter& other) : value(other.value) { ++alive; }
    LifetimeCounter(LifetimeCounter&& other) noexcept : value(other.value) {
        other.value = -1;
        ++alive;
    }
    LifetimeCounter& operator=(const LifetimeCounter& other) {
        value = other.value;
        return *this;
    }
    LifetimeCounter& operator=(LifetimeCounter&& other) noexcept {
        value = other.value;
        other.value = -1;
        return *this;
    }
    ~LifetimeCounter() { --alive; }

    bool operator==(const LifetimeCounter& rhs) const { return value == rhs.value; }
    bool operator<(const LifetimeCounter& rhs) const { return value < rhs.value; }
};

int LifetimeCounter::alive = 0;

struct NonDefault {
    int x;
    explicit NonDefault(int v) : x(v) {}
};

struct ThrowingType {
    ThrowingType() = default;
    ThrowingType(int x) {
        if (x != 0) {
            throw std::runtime_error("boom");
        }
    }
    ThrowingType(const ThrowingType&) { throw std::runtime_error("copy boom"); }
    ThrowingType(ThrowingType&&) = default;
    ThrowingType& operator=(const ThrowingType&) = default;
    ThrowingType& operator=(ThrowingType&&) = default;
};

}  // namespace

TEST(VariantTest, DefaultAndConvertingConstruction) {
    Variant<int, double, std::string> v;
    EXPECT_EQ(v.index(), 0u);
    EXPECT_FALSE(v.valuelessByException());
    EXPECT_TRUE(holdsAlternative<int>(v));
    EXPECT_EQ(get<int>(v), 0);
    EXPECT_EQ(get<0>(v), 0);

    Variant<int, double, std::string> vStr(std::string("hello"));
    EXPECT_EQ(vStr.index(), 2u);
    EXPECT_TRUE(holdsAlternative<std::string>(vStr));
    EXPECT_EQ(get<std::string>(vStr), "hello");

    Variant<int, double, std::string> vLiteral("world");
    EXPECT_TRUE(holdsAlternative<std::string>(vLiteral));
    EXPECT_EQ(get<std::string>(vLiteral), "world");

    Variant<Monostate, NonDefault> withMono;
    EXPECT_TRUE(holdsAlternative<Monostate>(withMono));
}

TEST(VariantTest, InPlaceAndEmplace) {
    Variant<int, std::string> v(InPlaceTypeT<std::string>{}, 4u, 'a');
    EXPECT_TRUE(holdsAlternative<std::string>(v));
    EXPECT_EQ(get<std::string>(v), "aaaa");

    Variant<int, std::string> v2(InPlaceIndexT<1>{}, "bbcore");
    EXPECT_EQ(get<1>(v2), "bbcore");

    std::string& ref = v2.emplace<std::string>(3u, 'z');
    EXPECT_EQ(ref, "zzz");
    EXPECT_EQ(get<std::string>(v2), "zzz");

    int& intRef = v2.emplace<0>(77);
    EXPECT_EQ(intRef, 77);
    EXPECT_TRUE(holdsAlternative<int>(v2));
}

TEST(VariantTest, AccessorsAndExceptions) {
    Variant<int, std::string> v(42);
    EXPECT_EQ(*getIf<int>(&v), 42);
    EXPECT_EQ(getIf<std::string>(&v), nullptr);
    EXPECT_EQ(getIf<int>(static_cast<Variant<int, std::string>*>(nullptr)), nullptr);

    const Variant<int, std::string>& cv = v;
    EXPECT_EQ(*getIf<0>(&cv), 42);
    EXPECT_EQ(getIf<1>(&cv), nullptr);
    EXPECT_THROW((void)get<std::string>(v), BadVariantAccess);
    EXPECT_THROW((void)get<1>(cv), BadVariantAccess);
}

TEST(VariantTest, CopyMoveAssignAndLifetime) {
    LifetimeCounter::alive = 0;
    {
        Variant<int, LifetimeCounter> a(LifetimeCounter(10));
        EXPECT_EQ(LifetimeCounter::alive, 1);

        Variant<int, LifetimeCounter> b(a);
        EXPECT_EQ(LifetimeCounter::alive, 2);
        EXPECT_EQ(get<LifetimeCounter>(b).value, 10);

        b = 5;
        EXPECT_EQ(LifetimeCounter::alive, 1);
        EXPECT_TRUE(holdsAlternative<int>(b));

        b = std::move(a);
        EXPECT_TRUE(holdsAlternative<LifetimeCounter>(b));
        EXPECT_EQ(get<LifetimeCounter>(b).value, 10);
        EXPECT_EQ(LifetimeCounter::alive, 2);

        b = LifetimeCounter(20);
        EXPECT_EQ(get<LifetimeCounter>(b).value, 20);
    }
    EXPECT_EQ(LifetimeCounter::alive, 0);
}

TEST(VariantTest, MoveOnlyAlternative) {
    using MoveOnlyVariant = Variant<int, std::unique_ptr<int>>;
    EXPECT_FALSE(std::is_copy_constructible<MoveOnlyVariant>::value);
    EXPECT_FALSE(std::is_copy_assignable<MoveOnlyVariant>::value);
    EXPECT_TRUE(std::is_nothrow_move_constructible<MoveOnlyVariant>::value);
    EXPECT_TRUE(std::is_nothrow_move_assignable<MoveOnlyVariant>::value);
    EXPECT_FALSE((std::is_constructible<MoveOnlyVariant, const std::unique_ptr<int>&>::value));
    EXPECT_FALSE((std::is_assignable<MoveOnlyVariant&, const std::unique_ptr<int>&>::value));

    MoveOnlyVariant v(std::unique_ptr<int>(new int(99)));
    EXPECT_TRUE(holdsAlternative<std::unique_ptr<int>>(v));
    EXPECT_EQ(*get<std::unique_ptr<int>>(v), 99);

    MoveOnlyVariant moved(std::move(v));
    EXPECT_EQ(*get<std::unique_ptr<int>>(moved), 99);

    auto extracted = get<std::unique_ptr<int>>(std::move(moved));
    ASSERT_NE(extracted, nullptr);
    EXPECT_EQ(*extracted, 99);

    // Must work inside std::vector across reallocations (exercises move_if_noexcept).
    std::vector<MoveOnlyVariant> vec;
    for (int i = 0; i < 16; ++i) {
        vec.emplace_back(std::unique_ptr<int>(new int(i)));
    }
    EXPECT_EQ(vec.size(), 16u);
    EXPECT_EQ(*get<std::unique_ptr<int>>(vec[15]), 15);
}

TEST(VariantTest, VisitAndOverloaded) {
    Variant<int, double, std::string> v(std::string("abc"));

    auto visitor = makeOverloaded(
        [](int x) { return std::to_string(x); },
        [](double d) { return std::to_string(static_cast<int>(d)); },
        [](const std::string& s) { return "str:" + s; });

    EXPECT_EQ(visit(visitor, v), "str:abc");

    v = 123;
    EXPECT_EQ(visit(visitor, v), "123");

    // Void-returning visitor with mutation
    visit(makeOverloaded(
              [](int& x) { x += 7; },
              [](double&) {},
              [](std::string&) {}),
          v);
    EXPECT_EQ(get<int>(v), 130);
}

TEST(VariantTest, SwapAndComparisons) {
    Variant<int, std::string> a(10);
    Variant<int, std::string> b(std::string("hi"));

    EXPECT_TRUE(a < b);
    EXPECT_TRUE(a != b);
    EXPECT_FALSE(a == b);

    a.swap(b);
    EXPECT_TRUE(holdsAlternative<std::string>(a));
    EXPECT_EQ(get<std::string>(a), "hi");
    EXPECT_TRUE(holdsAlternative<int>(b));
    EXPECT_EQ(get<int>(b), 10);

    Variant<int, std::string> c(std::string("hi"));
    EXPECT_TRUE(a == c);
    EXPECT_TRUE(a <= c);
    EXPECT_TRUE(a >= c);
}

TEST(VariantTest, ValuelessByException) {
    Variant<int, ThrowingType> v(1);
    EXPECT_THROW(v.emplace<ThrowingType>(42), std::runtime_error);
    EXPECT_TRUE(v.valuelessByException());
    EXPECT_EQ(v.index(), bbcore::kVariantNpos);
    EXPECT_THROW((void)get<int>(v), BadVariantAccess);
    EXPECT_THROW(
        visit(makeOverloaded([](int) {}, [](const ThrowingType&) {}), v), BadVariantAccess);

    // Recover from valueless state
    v = 7;
    EXPECT_FALSE(v.valuelessByException());
    EXPECT_EQ(get<int>(v), 7);
}
