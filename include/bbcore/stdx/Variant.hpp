#pragma once

#include <cstddef>
#include <exception>
#include <new>
#include <type_traits>
#include <utility>

namespace bbcore {

enum : std::size_t { kVariantNpos = static_cast<std::size_t>(-1) };

struct Monostate {};

constexpr bool operator==(Monostate, Monostate) noexcept { return true; }
constexpr bool operator!=(Monostate, Monostate) noexcept { return false; }
constexpr bool operator<(Monostate, Monostate) noexcept { return false; }
constexpr bool operator<=(Monostate, Monostate) noexcept { return true; }
constexpr bool operator>(Monostate, Monostate) noexcept { return false; }
constexpr bool operator>=(Monostate, Monostate) noexcept { return true; }

class BadVariantAccess : public std::exception {
public:
    const char* what() const noexcept override { return "bbcore::BadVariantAccess"; }
};

template <typename T>
struct InPlaceTypeT {
    explicit constexpr InPlaceTypeT() noexcept = default;
};

template <std::size_t I>
struct InPlaceIndexT {
    explicit constexpr InPlaceIndexT() noexcept = default;
};

template <typename... Ts>
class Variant;

template <typename T>
struct VariantSize;

template <typename... Ts>
struct VariantSize<Variant<Ts...>> : std::integral_constant<std::size_t, sizeof...(Ts)> {};

template <typename T>
struct VariantSize<const T> : VariantSize<T> {};

template <std::size_t I, typename T>
struct VariantAlternative;

namespace detail {

template <std::size_t... Vs>
struct MaxValue;

template <std::size_t V>
struct MaxValue<V> : std::integral_constant<std::size_t, V> {};

template <std::size_t A, std::size_t B, std::size_t... Rest>
struct MaxValue<A, B, Rest...> : MaxValue<(A > B ? A : B), Rest...> {};

template <std::size_t I, typename... Ts>
struct TypeAt;

template <typename Head, typename... Tail>
struct TypeAt<0, Head, Tail...> {
    using type = Head;
};

template <std::size_t I, typename Head, typename... Tail>
struct TypeAt<I, Head, Tail...> : TypeAt<I - 1, Tail...> {};

template <typename T, typename... Ts>
struct TypeCount;

template <typename T>
struct TypeCount<T> : std::integral_constant<std::size_t, 0> {};

template <typename T, typename Head, typename... Tail>
struct TypeCount<T, Head, Tail...>
    : std::integral_constant<std::size_t,
                             (std::is_same<T, Head>::value ? 1u : 0u) +
                                 TypeCount<T, Tail...>::value> {};

template <typename... Ts>
struct AllUnique;

template <>
struct AllUnique<> : std::true_type {};

template <typename Head, typename... Tail>
struct AllUnique<Head, Tail...>
    : std::integral_constant<bool,
                             TypeCount<Head, Tail...>::value == 0 && AllUnique<Tail...>::value> {};

template <typename T, std::size_t I, typename... Ts>
struct TypeIndexImpl;

template <typename T, std::size_t I>
struct TypeIndexImpl<T, I> : std::integral_constant<std::size_t, kVariantNpos> {};

template <typename T, std::size_t I, typename Head, typename... Tail>
struct TypeIndexImpl<T, I, Head, Tail...>
    : std::conditional<std::is_same<T, Head>::value,
                       std::integral_constant<std::size_t, I>,
                       TypeIndexImpl<T, I + 1, Tail...>>::type {};

template <typename T, typename... Ts>
struct TypeIndex : TypeIndexImpl<T, 0, Ts...> {};

template <typename T>
struct IsVariant : std::false_type {};

template <typename... Ts>
struct IsVariant<Variant<Ts...>> : std::true_type {};

template <typename T>
struct IsInPlaceTag : std::false_type {};

template <typename T>
struct IsInPlaceTag<InPlaceTypeT<T>> : std::true_type {};

template <std::size_t I>
struct IsInPlaceTag<InPlaceIndexT<I>> : std::true_type {};

template <bool... Bs>
struct AllTrue;

template <>
struct AllTrue<> : std::true_type {};

template <bool Head, bool... Tail>
struct AllTrue<Head, Tail...>
    : std::integral_constant<bool, Head && AllTrue<Tail...>::value> {};

template <typename... Ts>
using AllCopyConstructible = AllTrue<std::is_copy_constructible<Ts>::value...>;

template <typename... Ts>
using AllMoveConstructible = AllTrue<std::is_move_constructible<Ts>::value...>;

template <typename... Ts>
using AllCopyAssignable =
    AllTrue<(std::is_copy_constructible<Ts>::value && std::is_copy_assignable<Ts>::value)...>;

template <typename... Ts>
using AllMoveAssignable =
    AllTrue<(std::is_move_constructible<Ts>::value && std::is_move_assignable<Ts>::value)...>;

template <typename... Ts>
using AllNothrowMoveConstructible = AllTrue<std::is_nothrow_move_constructible<Ts>::value...>;

template <typename... Ts>
using AllNothrowMoveAssignable = AllTrue<std::is_nothrow_move_assignable<Ts>::value...>;

// Overload resolution helper for converting construction/assignment.
template <std::size_t I, typename... Ts>
struct OverloadSet;

template <std::size_t I>
struct OverloadSet<I> {
    static void match();
};

template <std::size_t I, typename Head, typename... Tail>
struct OverloadSet<I, Head, Tail...> : OverloadSet<I + 1, Tail...> {
    using OverloadSet<I + 1, Tail...>::match;
    static std::integral_constant<std::size_t, I> match(Head);
};

template <typename U, typename... Ts>
struct BestAlternativeIndex {
private:
    using Decayed = typename std::decay<U>::type;
    static constexpr std::size_t kExact = TypeIndex<Decayed, Ts...>::value;

    template <typename Arg>
    static auto probe(int) -> decltype(OverloadSet<0, Ts...>::match(std::declval<Arg>()));

    template <typename Arg>
    static std::integral_constant<std::size_t, kVariantNpos> probe(...);

    using Probed = decltype(probe<U>(0));

public:
    static constexpr std::size_t value =
        (kExact != kVariantNpos) ? kExact : Probed::value;
};

template <typename U, std::size_t TargetIdx, typename... Ts>
struct CanConvertConstruct
    : std::is_constructible<typename TypeAt<TargetIdx, Ts...>::type, U> {};

template <typename U, typename... Ts>
struct CanConvertConstruct<U, kVariantNpos, Ts...> : std::false_type {};

template <typename U, std::size_t TargetIdx, typename... Ts>
struct CanConvertAssign
    : std::integral_constant<
          bool,
          std::is_constructible<typename TypeAt<TargetIdx, Ts...>::type, U>::value &&
              std::is_assignable<typename TypeAt<TargetIdx, Ts...>::type&, U>::value> {};

template <typename U, typename... Ts>
struct CanConvertAssign<U, kVariantNpos, Ts...> : std::false_type {};

template <std::size_t I, bool Done, typename... Ts>
struct VariantOpsImpl {
    static void destroy(std::size_t index, void* storage) noexcept {
        if (index == I) {
            using T = typename TypeAt<I, Ts...>::type;
            static_cast<T*>(storage)->~T();
        } else {
            VariantOpsImpl<I + 1, (I + 1 >= sizeof...(Ts)), Ts...>::destroy(index, storage);
        }
    }

    static void copyConstruct(std::size_t index, void* dst, const void* src) {
        if (index == I) {
            using T = typename TypeAt<I, Ts...>::type;
            ::new (dst) T(*static_cast<const T*>(src));
        } else {
            VariantOpsImpl<I + 1, (I + 1 >= sizeof...(Ts)), Ts...>::copyConstruct(index, dst, src);
        }
    }

    static void copyAssignSame(std::size_t index, void* dst, const void* src) {
        if (index == I) {
            using T = typename TypeAt<I, Ts...>::type;
            *static_cast<T*>(dst) = *static_cast<const T*>(src);
        } else {
            VariantOpsImpl<I + 1, (I + 1 >= sizeof...(Ts)), Ts...>::copyAssignSame(
                index, dst, src);
        }
    }

    static void moveConstruct(std::size_t index, void* dst, void* src) noexcept(
        AllNothrowMoveConstructible<Ts...>::value) {
        if (index == I) {
            using T = typename TypeAt<I, Ts...>::type;
            ::new (dst) T(std::move(*static_cast<T*>(src)));
        } else {
            VariantOpsImpl<I + 1, (I + 1 >= sizeof...(Ts)), Ts...>::moveConstruct(index, dst, src);
        }
    }

    static void moveAssignSame(std::size_t index, void* dst, void* src) noexcept(
        AllNothrowMoveAssignable<Ts...>::value) {
        if (index == I) {
            using T = typename TypeAt<I, Ts...>::type;
            *static_cast<T*>(dst) = std::move(*static_cast<T*>(src));
        } else {
            VariantOpsImpl<I + 1, (I + 1 >= sizeof...(Ts)), Ts...>::moveAssignSame(
                index, dst, src);
        }
    }

    static void swapSame(std::size_t index, void* a, void* b) {
        if (index == I) {
            using std::swap;
            using T = typename TypeAt<I, Ts...>::type;
            swap(*static_cast<T*>(a), *static_cast<T*>(b));
        } else {
            VariantOpsImpl<I + 1, (I + 1 >= sizeof...(Ts)), Ts...>::swapSame(index, a, b);
        }
    }

    static bool equalsSame(std::size_t index, const void* a, const void* b) {
        if (index == I) {
            using T = typename TypeAt<I, Ts...>::type;
            return *static_cast<const T*>(a) == *static_cast<const T*>(b);
        }
        return VariantOpsImpl<I + 1, (I + 1 >= sizeof...(Ts)), Ts...>::equalsSame(index, a, b);
    }

    static bool lessSame(std::size_t index, const void* a, const void* b) {
        if (index == I) {
            using T = typename TypeAt<I, Ts...>::type;
            return *static_cast<const T*>(a) < *static_cast<const T*>(b);
        }
        return VariantOpsImpl<I + 1, (I + 1 >= sizeof...(Ts)), Ts...>::lessSame(index, a, b);
    }
};

template <std::size_t I, typename... Ts>
struct VariantOpsImpl<I, true, Ts...> {
    static void destroy(std::size_t, void*) noexcept {}
    static void copyConstruct(std::size_t, void*, const void*) {}
    static void copyAssignSame(std::size_t, void*, const void*) {}
    static void moveConstruct(std::size_t, void*, void*) noexcept {}
    static void moveAssignSame(std::size_t, void*, void*) noexcept {}
    static void swapSame(std::size_t, void*, void*) {}
    static bool equalsSame(std::size_t, const void*, const void*) { return true; }
    static bool lessSame(std::size_t, const void*, const void*) { return false; }
};

template <std::size_t I, typename... Ts>
using VariantOps = VariantOpsImpl<I, (I >= sizeof...(Ts)), Ts...>;

template <typename Target, typename U>
inline typename std::enable_if<
    !std::is_nothrow_constructible<Target, U&&>::value &&
        std::is_nothrow_move_constructible<Target>::value,
    void>::type
emplaceConverted(void* storage, std::size_t& index, std::size_t targetIdx, void (*resetFn)(void*, std::size_t&), U&& value) {
    Target tmp(std::forward<U>(value));
    resetFn(storage, index);
    ::new (storage) Target(std::move(tmp));
    index = targetIdx;
}

template <typename Target, typename U>
inline typename std::enable_if<
    std::is_nothrow_constructible<Target, U&&>::value ||
        !std::is_nothrow_move_constructible<Target>::value,
    void>::type
emplaceConverted(void* storage, std::size_t& index, std::size_t targetIdx, void (*resetFn)(void*, std::size_t&), U&& value) {
    resetFn(storage, index);
    ::new (storage) Target(std::forward<U>(value));
    index = targetIdx;
}

// Storage & lifecycle base for Variant<Ts...>.
template <typename... Ts>
class VariantStorageBase {
protected:
    static constexpr std::size_t kMaxSize = MaxValue<sizeof(Ts)...>::value;
    static constexpr std::size_t kMaxAlign = MaxValue<alignof(Ts)...>::value;

    using Storage = typename std::aligned_storage<kMaxSize, kMaxAlign>::type;
    using Ops = VariantOps<0, Ts...>;

    Storage m_storage;
    std::size_t m_index;

    VariantStorageBase() noexcept : m_index(kVariantNpos) {}
    ~VariantStorageBase() noexcept { reset(); }

    void reset() noexcept {
        if (m_index != kVariantNpos) {
            Ops::destroy(m_index, &m_storage);
            m_index = kVariantNpos;
        }
    }

    static void resetStorage(void* storage, std::size_t& index) noexcept {
        if (index != kVariantNpos) {
            Ops::destroy(index, storage);
            index = kVariantNpos;
        }
    }

    void constructFromCopy(const VariantStorageBase& other) {
        if (other.m_index != kVariantNpos) {
            Ops::copyConstruct(other.m_index, &m_storage, &other.m_storage);
            m_index = other.m_index;
        }
    }

    void constructFromMove(VariantStorageBase&& other) noexcept(
        AllNothrowMoveConstructible<Ts...>::value) {
        if (other.m_index != kVariantNpos) {
            Ops::moveConstruct(other.m_index, &m_storage, &other.m_storage);
            m_index = other.m_index;
        }
    }

    void assignFromCopy(const VariantStorageBase& other) {
        if (this == &other) {
            return;
        }
        if (other.m_index == kVariantNpos) {
            reset();
            return;
        }
        if (m_index == other.m_index) {
            Ops::copyAssignSame(m_index, &m_storage, &other.m_storage);
        } else {
            reset();
            Ops::copyConstruct(other.m_index, &m_storage, &other.m_storage);
            m_index = other.m_index;
        }
    }

    void assignFromMove(VariantStorageBase&& other) noexcept(
        AllNothrowMoveConstructible<Ts...>::value && AllNothrowMoveAssignable<Ts...>::value) {
        if (this == &other) {
            return;
        }
        if (other.m_index == kVariantNpos) {
            reset();
            return;
        }
        if (m_index == other.m_index) {
            Ops::moveAssignSame(m_index, &m_storage, &other.m_storage);
        } else {
            reset();
            Ops::moveConstruct(other.m_index, &m_storage, &other.m_storage);
            m_index = other.m_index;
        }
    }
};

// Conditional special-member layers so std::is_copy_constructible,
// std::is_move_constructible, std::is_copy_assignable, std::is_move_assignable,
// and their nothrow counterparts accurately reflect Ts....
template <bool Enable, typename... Ts>
struct VariantCopyCtorBase : VariantStorageBase<Ts...> {
    using Base = VariantStorageBase<Ts...>;
    VariantCopyCtorBase() noexcept = default;
    VariantCopyCtorBase(const VariantCopyCtorBase&) = delete;
    VariantCopyCtorBase(VariantCopyCtorBase&&) noexcept = default;
    VariantCopyCtorBase& operator=(const VariantCopyCtorBase&) = default;
    VariantCopyCtorBase& operator=(VariantCopyCtorBase&&) noexcept = default;
};

template <typename... Ts>
struct VariantCopyCtorBase<true, Ts...> : VariantStorageBase<Ts...> {
    using Base = VariantStorageBase<Ts...>;
    VariantCopyCtorBase() noexcept = default;
    VariantCopyCtorBase(const VariantCopyCtorBase& other) : Base() {
        this->constructFromCopy(other);
    }
    VariantCopyCtorBase(VariantCopyCtorBase&&) noexcept = default;
    VariantCopyCtorBase& operator=(const VariantCopyCtorBase&) = default;
    VariantCopyCtorBase& operator=(VariantCopyCtorBase&&) noexcept = default;
};

template <bool Enable, typename... Ts>
struct VariantMoveCtorBase
    : VariantCopyCtorBase<AllCopyConstructible<Ts...>::value, Ts...> {
    using Base = VariantCopyCtorBase<AllCopyConstructible<Ts...>::value, Ts...>;
    VariantMoveCtorBase() noexcept = default;
    VariantMoveCtorBase(const VariantMoveCtorBase&) = default;
    VariantMoveCtorBase(VariantMoveCtorBase&&) = delete;
    VariantMoveCtorBase& operator=(const VariantMoveCtorBase&) = default;
    VariantMoveCtorBase& operator=(VariantMoveCtorBase&&) noexcept = default;
};

template <typename... Ts>
struct VariantMoveCtorBase<true, Ts...>
    : VariantCopyCtorBase<AllCopyConstructible<Ts...>::value, Ts...> {
    using Base = VariantCopyCtorBase<AllCopyConstructible<Ts...>::value, Ts...>;
    VariantMoveCtorBase() noexcept = default;
    VariantMoveCtorBase(const VariantMoveCtorBase&) = default;
    VariantMoveCtorBase(VariantMoveCtorBase&& other) noexcept(
        AllNothrowMoveConstructible<Ts...>::value)
        : Base() {
        this->constructFromMove(std::move(other));
    }
    VariantMoveCtorBase& operator=(const VariantMoveCtorBase&) = default;
    VariantMoveCtorBase& operator=(VariantMoveCtorBase&&) noexcept = default;
};

template <bool Enable, typename... Ts>
struct VariantCopyAssignBase
    : VariantMoveCtorBase<AllMoveConstructible<Ts...>::value, Ts...> {
    using Base = VariantMoveCtorBase<AllMoveConstructible<Ts...>::value, Ts...>;
    VariantCopyAssignBase() noexcept = default;
    VariantCopyAssignBase(const VariantCopyAssignBase&) = default;
    VariantCopyAssignBase(VariantCopyAssignBase&&) = default;
    VariantCopyAssignBase& operator=(const VariantCopyAssignBase&) = delete;
    VariantCopyAssignBase& operator=(VariantCopyAssignBase&&) = default;
};

template <typename... Ts>
struct VariantCopyAssignBase<true, Ts...>
    : VariantMoveCtorBase<AllMoveConstructible<Ts...>::value, Ts...> {
    using Base = VariantMoveCtorBase<AllMoveConstructible<Ts...>::value, Ts...>;
    VariantCopyAssignBase() noexcept = default;
    VariantCopyAssignBase(const VariantCopyAssignBase&) = default;
    VariantCopyAssignBase(VariantCopyAssignBase&&) = default;
    VariantCopyAssignBase& operator=(const VariantCopyAssignBase& other) {
        this->assignFromCopy(other);
        return *this;
    }
    VariantCopyAssignBase& operator=(VariantCopyAssignBase&&) = default;
};

template <bool Enable, typename... Ts>
struct VariantMoveAssignBase
    : VariantCopyAssignBase<AllCopyAssignable<Ts...>::value, Ts...> {
    using Base = VariantCopyAssignBase<AllCopyAssignable<Ts...>::value, Ts...>;
    VariantMoveAssignBase() noexcept = default;
    VariantMoveAssignBase(const VariantMoveAssignBase&) = default;
    VariantMoveAssignBase(VariantMoveAssignBase&&) = default;
    VariantMoveAssignBase& operator=(const VariantMoveAssignBase&) = default;
    VariantMoveAssignBase& operator=(VariantMoveAssignBase&&) = delete;
};

template <typename... Ts>
struct VariantMoveAssignBase<true, Ts...>
    : VariantCopyAssignBase<AllCopyAssignable<Ts...>::value, Ts...> {
    using Base = VariantCopyAssignBase<AllCopyAssignable<Ts...>::value, Ts...>;
    VariantMoveAssignBase() noexcept = default;
    VariantMoveAssignBase(const VariantMoveAssignBase&) = default;
    VariantMoveAssignBase(VariantMoveAssignBase&&) = default;
    VariantMoveAssignBase& operator=(const VariantMoveAssignBase&) = default;
    VariantMoveAssignBase& operator=(VariantMoveAssignBase&& other) noexcept(
        AllNothrowMoveConstructible<Ts...>::value && AllNothrowMoveAssignable<Ts...>::value) {
        this->assignFromMove(std::move(other));
        return *this;
    }
};

template <typename R, std::size_t I, std::size_t N>
struct VisitDispatch {
    template <typename Visitor, typename VariantRef>
    static R apply(std::size_t index, Visitor&& visitor, VariantRef&& variant) {
        if (index == I) {
            return std::forward<Visitor>(visitor)(
                std::forward<VariantRef>(variant).template uncheckedGet<I>());
        }
        return VisitDispatch<R, I + 1, N>::apply(
            index, std::forward<Visitor>(visitor), std::forward<VariantRef>(variant));
    }
};

template <typename R, std::size_t N>
struct VisitDispatch<R, N, N> {
    template <typename Visitor, typename VariantRef>
    static R apply(std::size_t, Visitor&&, VariantRef&&) {
        throw BadVariantAccess();
    }
};

}  // namespace detail

template <std::size_t I, typename... Ts>
struct VariantAlternative<I, Variant<Ts...>> {
    using type = typename detail::TypeAt<I, Ts...>::type;
};

template <std::size_t I, typename T>
struct VariantAlternative<I, const T> {
    using type = const typename VariantAlternative<I, T>::type;
};

// C++14 stand-in for std::variant<Ts...>: a type-safe tagged union over a
// unique list of alternative types. Supports move-only types, in-place
// construction, exception-safe reassignment, and visitation.
template <typename... Ts>
class Variant
    : private detail::VariantMoveAssignBase<detail::AllMoveAssignable<Ts...>::value, Ts...> {
    static_assert(sizeof...(Ts) > 0, "Variant requires at least one alternative type");
    static_assert(detail::AllUnique<Ts...>::value,
                  "Variant alternative types must be unique");

    using Base = detail::VariantMoveAssignBase<detail::AllMoveAssignable<Ts...>::value, Ts...>;
    using Ops = detail::VariantOps<0, Ts...>;
    using FirstType = typename detail::TypeAt<0, Ts...>::type;

public:
    template <typename T0 = FirstType,
              typename std::enable_if<std::is_default_constructible<T0>::value, int>::type = 0>
    Variant() noexcept(std::is_nothrow_default_constructible<T0>::value) : Base() {
        ::new (&this->m_storage) T0();
        this->m_index = 0;
    }

    ~Variant() noexcept = default;

    Variant(const Variant&) = default;
    Variant(Variant&&) = default;
    Variant& operator=(const Variant&) = default;
    Variant& operator=(Variant&&) = default;

    template <typename U,
              typename Decayed = typename std::decay<U>::type,
              std::size_t TargetIdx = detail::BestAlternativeIndex<U&&, Ts...>::value,
              typename std::enable_if<
                  !detail::IsVariant<Decayed>::value &&
                      !detail::IsInPlaceTag<Decayed>::value &&
                      detail::CanConvertConstruct<U&&, TargetIdx, Ts...>::value,
                  int>::type = 0>
    Variant(U&& value) : Base() {
        using Target = typename detail::TypeAt<TargetIdx, Ts...>::type;
        ::new (&this->m_storage) Target(std::forward<U>(value));
        this->m_index = TargetIdx;
    }

    template <typename T,
              typename... Args,
              std::size_t I = detail::TypeIndex<T, Ts...>::value,
              typename std::enable_if<I != kVariantNpos &&
                                          std::is_constructible<T, Args...>::value,
                                      int>::type = 0>
    explicit Variant(InPlaceTypeT<T>, Args&&... args) : Base() {
        ::new (&this->m_storage) T(std::forward<Args>(args)...);
        this->m_index = I;
    }

    template <std::size_t I,
              typename... Args,
              typename T = typename detail::TypeAt<I, Ts...>::type,
              typename std::enable_if<std::is_constructible<T, Args...>::value, int>::type = 0>
    explicit Variant(InPlaceIndexT<I>, Args&&... args) : Base() {
        ::new (&this->m_storage) T(std::forward<Args>(args)...);
        this->m_index = I;
    }

    template <typename U,
              typename Decayed = typename std::decay<U>::type,
              std::size_t TargetIdx = detail::BestAlternativeIndex<U&&, Ts...>::value,
              typename std::enable_if<
                  !detail::IsVariant<Decayed>::value &&
                      !detail::IsInPlaceTag<Decayed>::value &&
                      detail::CanConvertAssign<U&&, TargetIdx, Ts...>::value,
                  int>::type = 0>
    Variant& operator=(U&& value) {
        using Target = typename detail::TypeAt<TargetIdx, Ts...>::type;
        if (this->m_index == TargetIdx) {
            *reinterpret_cast<Target*>(&this->m_storage) = std::forward<U>(value);
        } else {
            detail::emplaceConverted<Target>(
                &this->m_storage,
                this->m_index,
                TargetIdx,
                &Base::resetStorage,
                std::forward<U>(value));
        }
        return *this;
    }

    template <std::size_t I,
              typename... Args,
              typename T = typename detail::TypeAt<I, Ts...>::type>
    T& emplace(Args&&... args) {
        this->reset();
        T* ptr = ::new (&this->m_storage) T(std::forward<Args>(args)...);
        this->m_index = I;
        return *ptr;
    }

    template <typename T,
              typename... Args,
              std::size_t I = detail::TypeIndex<T, Ts...>::value,
              typename std::enable_if<I != kVariantNpos, int>::type = 0>
    T& emplace(Args&&... args) {
        return emplace<I>(std::forward<Args>(args)...);
    }

    void swap(Variant& other) {
        if (this == &other) {
            return;
        }
        if (valuelessByException() && other.valuelessByException()) {
            return;
        }
        if (this->m_index == other.m_index) {
            Ops::swapSame(this->m_index, &this->m_storage, &other.m_storage);
            return;
        }
        Variant tmp(std::move(other));
        other = std::move(*this);
        *this = std::move(tmp);
    }

    constexpr std::size_t index() const noexcept { return this->m_index; }
    constexpr bool valuelessByException() const noexcept { return this->m_index == kVariantNpos; }

    template <std::size_t I>
    typename detail::TypeAt<I, Ts...>::type& uncheckedGet() & noexcept {
        using T = typename detail::TypeAt<I, Ts...>::type;
        return *reinterpret_cast<T*>(&this->m_storage);
    }

    template <std::size_t I>
    const typename detail::TypeAt<I, Ts...>::type& uncheckedGet() const& noexcept {
        using T = typename detail::TypeAt<I, Ts...>::type;
        return *reinterpret_cast<const T*>(&this->m_storage);
    }

    template <std::size_t I>
    typename detail::TypeAt<I, Ts...>::type&& uncheckedGet() && noexcept {
        using T = typename detail::TypeAt<I, Ts...>::type;
        return std::move(*reinterpret_cast<T*>(&this->m_storage));
    }

    template <std::size_t I>
    const typename detail::TypeAt<I, Ts...>::type&& uncheckedGet() const&& noexcept {
        using T = typename detail::TypeAt<I, Ts...>::type;
        return std::move(*reinterpret_cast<const T*>(&this->m_storage));
    }

    friend bool operator==(const Variant& lhs, const Variant& rhs) {
        if (lhs.m_index != rhs.m_index) {
            return false;
        }
        if (lhs.valuelessByException()) {
            return true;
        }
        return Ops::equalsSame(lhs.m_index, &lhs.m_storage, &rhs.m_storage);
    }

    friend bool operator!=(const Variant& lhs, const Variant& rhs) { return !(lhs == rhs); }

    friend bool operator<(const Variant& lhs, const Variant& rhs) {
        if (rhs.valuelessByException()) {
            return false;
        }
        if (lhs.valuelessByException()) {
            return true;
        }
        if (lhs.m_index != rhs.m_index) {
            return lhs.m_index < rhs.m_index;
        }
        return Ops::lessSame(lhs.m_index, &lhs.m_storage, &rhs.m_storage);
    }

    friend bool operator<=(const Variant& lhs, const Variant& rhs) { return !(rhs < lhs); }
    friend bool operator>(const Variant& lhs, const Variant& rhs) { return rhs < lhs; }
    friend bool operator>=(const Variant& lhs, const Variant& rhs) { return !(lhs < rhs); }
};

template <typename T, typename... Ts>
constexpr bool holdsAlternative(const Variant<Ts...>& variant) noexcept {
    static_assert(detail::TypeIndex<T, Ts...>::value != kVariantNpos,
                  "T is not an alternative of Variant");
    return variant.index() == detail::TypeIndex<T, Ts...>::value;
}

template <std::size_t I, typename... Ts>
inline typename VariantAlternative<I, Variant<Ts...>>::type& get(Variant<Ts...>& variant) {
    if (variant.index() != I) {
        throw BadVariantAccess();
    }
    return variant.template uncheckedGet<I>();
}

template <std::size_t I, typename... Ts>
inline const typename VariantAlternative<I, Variant<Ts...>>::type& get(
    const Variant<Ts...>& variant) {
    if (variant.index() != I) {
        throw BadVariantAccess();
    }
    return variant.template uncheckedGet<I>();
}

template <std::size_t I, typename... Ts>
inline typename VariantAlternative<I, Variant<Ts...>>::type&& get(Variant<Ts...>&& variant) {
    if (variant.index() != I) {
        throw BadVariantAccess();
    }
    return std::move(variant).template uncheckedGet<I>();
}

template <std::size_t I, typename... Ts>
inline const typename VariantAlternative<I, Variant<Ts...>>::type&& get(
    const Variant<Ts...>&& variant) {
    if (variant.index() != I) {
        throw BadVariantAccess();
    }
    return std::move(variant).template uncheckedGet<I>();
}

template <typename T, typename... Ts>
inline T& get(Variant<Ts...>& variant) {
    constexpr std::size_t I = detail::TypeIndex<T, Ts...>::value;
    static_assert(I != kVariantNpos, "T is not an alternative of Variant");
    return get<I>(variant);
}

template <typename T, typename... Ts>
inline const T& get(const Variant<Ts...>& variant) {
    constexpr std::size_t I = detail::TypeIndex<T, Ts...>::value;
    static_assert(I != kVariantNpos, "T is not an alternative of Variant");
    return get<I>(variant);
}

template <typename T, typename... Ts>
inline T&& get(Variant<Ts...>&& variant) {
    constexpr std::size_t I = detail::TypeIndex<T, Ts...>::value;
    static_assert(I != kVariantNpos, "T is not an alternative of Variant");
    return get<I>(std::move(variant));
}

template <typename T, typename... Ts>
inline const T&& get(const Variant<Ts...>&& variant) {
    constexpr std::size_t I = detail::TypeIndex<T, Ts...>::value;
    static_assert(I != kVariantNpos, "T is not an alternative of Variant");
    return get<I>(std::move(variant));
}

template <std::size_t I, typename... Ts>
inline typename VariantAlternative<I, Variant<Ts...>>::type* getIf(
    Variant<Ts...>* variant) noexcept {
    if (variant == nullptr || variant->index() != I) {
        return nullptr;
    }
    return &variant->template uncheckedGet<I>();
}

template <std::size_t I, typename... Ts>
inline const typename VariantAlternative<I, Variant<Ts...>>::type* getIf(
    const Variant<Ts...>* variant) noexcept {
    if (variant == nullptr || variant->index() != I) {
        return nullptr;
    }
    return &variant->template uncheckedGet<I>();
}

template <typename T, typename... Ts>
inline T* getIf(Variant<Ts...>* variant) noexcept {
    constexpr std::size_t I = detail::TypeIndex<T, Ts...>::value;
    static_assert(I != kVariantNpos, "T is not an alternative of Variant");
    return getIf<I>(variant);
}

template <typename T, typename... Ts>
inline const T* getIf(const Variant<Ts...>* variant) noexcept {
    constexpr std::size_t I = detail::TypeIndex<T, Ts...>::value;
    static_assert(I != kVariantNpos, "T is not an alternative of Variant");
    return getIf<I>(variant);
}

template <typename Visitor, typename VariantRef>
inline auto visit(Visitor&& visitor, VariantRef&& variant)
    -> decltype(std::forward<Visitor>(visitor)(
        std::forward<VariantRef>(variant).template uncheckedGet<0>())) {
    using BareVariant = typename std::decay<VariantRef>::type;
    using ReturnType = decltype(std::forward<Visitor>(visitor)(
        std::forward<VariantRef>(variant).template uncheckedGet<0>()));
    if (variant.valuelessByException()) {
        throw BadVariantAccess();
    }
    return detail::VisitDispatch<ReturnType, 0, VariantSize<BareVariant>::value>::apply(
        variant.index(), std::forward<Visitor>(visitor), std::forward<VariantRef>(variant));
}

// C++14 helper to combine multiple lambdas into a single visitor for `visit`.
template <typename... Fs>
struct Overloaded;

template <typename F>
struct Overloaded<F> : F {
    explicit Overloaded(F f) : F(std::move(f)) {}
    using F::operator();
};

template <typename F, typename... Rest>
struct Overloaded<F, Rest...> : F, Overloaded<Rest...> {
    Overloaded(F f, Rest... rest) : F(std::move(f)), Overloaded<Rest...>(std::move(rest)...) {}
    using F::operator();
    using Overloaded<Rest...>::operator();
};

template <typename... Fs>
inline Overloaded<typename std::decay<Fs>::type...> makeOverloaded(Fs&&... fs) {
    return Overloaded<typename std::decay<Fs>::type...>(std::forward<Fs>(fs)...);
}

template <typename... Ts>
inline void swap(Variant<Ts...>& lhs, Variant<Ts...>& rhs) {
    lhs.swap(rhs);
}

}  // namespace bbcore
