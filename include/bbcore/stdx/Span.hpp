#pragma once

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <type_traits>

namespace bbcore {

template <typename T>
class Span;

namespace detail {

template <typename T>
struct IsSpan : std::false_type {};

template <typename T>
struct IsSpan<Span<T>> : std::true_type {};

template <typename T>
struct IsStdArray : std::false_type {};

template <typename T, std::size_t N>
struct IsStdArray<std::array<T, N>> : std::true_type {};

// Mirrors C++20 std::span's element pointer qualification check:
// allows T* -> const T*, rejects Derived* -> Base* to prevent array slicing.
template <typename From, typename To>
struct IsQualificationConversion
    : std::is_convertible<From (*)[1], To (*)[1]> {};

template <typename Container, typename Element, typename = void>
struct IsCompatibleContainer : std::false_type {};

template <typename Container, typename Element>
struct IsCompatibleContainer<
    Container,
    Element,
    typename std::enable_if<
        !IsSpan<typename std::decay<Container>::type>::value &&
        !IsStdArray<typename std::decay<Container>::type>::value &&
        !std::is_array<typename std::remove_reference<Container>::type>::value &&
        std::is_pointer<decltype(std::declval<Container&>().data())>::value &&
        !std::is_void<typename std::remove_pointer<decltype(std::declval<Container&>().data())>::type>::value &&
        std::is_convertible<decltype(std::declval<Container&>().size()), std::size_t>::value &&
        IsQualificationConversion<
            typename std::remove_pointer<decltype(std::declval<Container&>().data())>::type,
            Element>::value>::type> : std::true_type {};

}  // namespace detail

// C++14 dynamic-extent stand-in for std::span<T>: a non-owning, copyable view
// over a contiguous sequence of objects. It never allocates and never copies
// elements; the caller must keep the underlying storage alive.
template <typename T>
class Span {
public:
    using element_type = T;
    using value_type = typename std::remove_cv<T>::type;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    using pointer = T*;
    using const_pointer = const T*;
    using reference = T&;
    using const_reference = const T&;
    using iterator = T*;
    using reverse_iterator = std::reverse_iterator<iterator>;

    // Enum constant so C++14 debug builds never require an out-of-class
    // definition when npos is odr-used.
    enum : size_type { npos = static_cast<size_type>(-1) };

    constexpr Span() noexcept : m_data(nullptr), m_size(0) {}

    constexpr Span(pointer ptr, size_type count) noexcept
        : m_data(ptr), m_size(count) {}

    template <typename End,
              typename std::enable_if<std::is_convertible<End, pointer>::value &&
                                          !std::is_integral<End>::value,
                                      int>::type = 0>
    constexpr Span(pointer first, End last) noexcept
        : m_data(first), m_size(static_cast<size_type>(static_cast<pointer>(last) - first)) {}

    template <size_type N>
    constexpr Span(element_type (&arr)[N]) noexcept : m_data(arr), m_size(N) {}

    template <typename U,
              size_type N,
              typename std::enable_if<detail::IsQualificationConversion<U, T>::value, int>::type = 0>
    Span(std::array<U, N>& arr) noexcept : m_data(arr.data()), m_size(N) {}

    template <typename U,
              size_type N,
              typename std::enable_if<detail::IsQualificationConversion<const U, T>::value, int>::type = 0>
    Span(const std::array<U, N>& arr) noexcept : m_data(arr.data()), m_size(N) {}

    template <typename U,
              typename std::enable_if<detail::IsQualificationConversion<U, T>::value, int>::type = 0>
    constexpr Span(const Span<U>& other) noexcept
        : m_data(other.data()), m_size(other.size()) {}

    template <typename Container,
              typename std::enable_if<detail::IsCompatibleContainer<Container, T>::value, int>::type = 0>
    Span(Container& container) noexcept(noexcept(container.data()) && noexcept(container.size()))
        : m_data(container.data()), m_size(static_cast<size_type>(container.size())) {}

    template <typename Container,
              typename std::enable_if<std::is_const<T>::value &&
                                          detail::IsCompatibleContainer<const Container, T>::value,
                                      int>::type = 0>
    Span(const Container& container) noexcept(noexcept(container.data()) && noexcept(container.size()))
        : m_data(container.data()), m_size(static_cast<size_type>(container.size())) {}

    constexpr Span(const Span&) noexcept = default;
    Span& operator=(const Span&) noexcept = default;

    constexpr pointer data() const noexcept { return m_data; }
    constexpr size_type size() const noexcept { return m_size; }
    constexpr size_type sizeBytes() const noexcept { return m_size * sizeof(element_type); }
    constexpr bool empty() const noexcept { return m_size == 0; }

    constexpr iterator begin() const noexcept { return m_data; }
    constexpr iterator end() const noexcept { return m_data + m_size; }
    reverse_iterator rbegin() const noexcept { return reverse_iterator(end()); }
    reverse_iterator rend() const noexcept { return reverse_iterator(begin()); }

    reference operator[](size_type index) const noexcept {
        assert(index < m_size);
        return m_data[index];
    }

    reference at(size_type index) const {
        if (index >= m_size) {
            throw std::out_of_range("Span::at: index out of range");
        }
        return m_data[index];
    }

    reference front() const noexcept {
        assert(!empty());
        return m_data[0];
    }

    reference back() const noexcept {
        assert(!empty());
        return m_data[m_size - 1];
    }

    Span first(size_type count) const noexcept {
        assert(count <= m_size);
        return Span(m_data, count);
    }

    Span last(size_type count) const noexcept {
        assert(count <= m_size);
        return Span(m_data + (m_size - count), count);
    }

    Span subspan(size_type offset, size_type count = npos) const noexcept {
        assert(offset <= m_size);
        const size_type remaining = m_size - offset;
        const size_type length = (count == npos) ? remaining : count;
        assert(length <= remaining);
        return Span(m_data + offset, length);
    }

private:
    pointer m_data;
    size_type m_size;
};

template <typename T>
inline Span<const std::uint8_t> asBytes(Span<T> span) noexcept {
    return Span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(span.data()), span.sizeBytes());
}

template <typename T, typename std::enable_if<!std::is_const<T>::value, int>::type = 0>
inline Span<std::uint8_t> asWritableBytes(Span<T> span) noexcept {
    return Span<std::uint8_t>(
        reinterpret_cast<std::uint8_t*>(span.data()), span.sizeBytes());
}

template <typename T>
constexpr Span<T> makeSpan(T* ptr, std::size_t count) noexcept {
    return Span<T>(ptr, count);
}

template <typename T>
constexpr Span<T> makeSpan(T* first, T* last) noexcept {
    return Span<T>(first, last);
}

template <typename T, std::size_t N>
constexpr Span<T> makeSpan(T (&arr)[N]) noexcept {
    return Span<T>(arr);
}

template <typename T, std::size_t N>
inline Span<T> makeSpan(std::array<T, N>& arr) noexcept {
    return Span<T>(arr);
}

template <typename T, std::size_t N>
inline Span<const T> makeSpan(const std::array<T, N>& arr) noexcept {
    return Span<const T>(arr);
}

template <typename Container,
          typename Elem = typename std::remove_pointer<decltype(std::declval<Container&>().data())>::type,
          typename std::enable_if<detail::IsCompatibleContainer<Container, Elem>::value, int>::type = 0>
inline Span<Elem> makeSpan(Container& container) noexcept(noexcept(container.data()) &&
                                                          noexcept(container.size())) {
    return Span<Elem>(container);
}

template <typename Container,
          typename Elem = typename std::remove_pointer<decltype(std::declval<const Container&>().data())>::type,
          typename std::enable_if<detail::IsCompatibleContainer<const Container, Elem>::value, int>::type = 0>
inline Span<Elem> makeSpan(const Container& container) noexcept(noexcept(container.data()) &&
                                                                noexcept(container.size())) {
    return Span<Elem>(container);
}

}  // namespace bbcore
