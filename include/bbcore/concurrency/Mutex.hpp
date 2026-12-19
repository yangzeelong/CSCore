#pragma once

#include "bbcore/CompilerFeatures.hpp"
#include "bbcore/stdx/Optional.hpp"

#include <cassert>
#include <mutex>
#include <type_traits>
#include <utility>

namespace bbcore {

template <typename T>
class Mutex;

// RAII guard returned by Mutex<T>::lock() / tryLock().
// Holds the lock for its lifetime and exposes the protected value through
// pointer-like accessors.
template <typename T>
class MutexGuard {
public:
    MutexGuard(std::unique_lock<std::mutex> lock, T* data) noexcept
        : m_lock(std::move(lock)), m_data(data) {}

    MutexGuard(const MutexGuard&) = delete;
    MutexGuard& operator=(const MutexGuard&) = delete;

    MutexGuard(MutexGuard&& other) noexcept
        : m_lock(std::move(other.m_lock)), m_data(other.m_data) {
        other.m_data = nullptr;
    }

    MutexGuard& operator=(MutexGuard&& other) noexcept {
        if (this != &other) {
            m_lock = std::move(other.m_lock);
            m_data = other.m_data;
            other.m_data = nullptr;
        }
        return *this;
    }

    ~MutexGuard() = default;

    T& operator*() const noexcept {
        assert(m_data != nullptr && m_lock.owns_lock());
        return *m_data;
    }

    T* operator->() const noexcept {
        assert(m_data != nullptr && m_lock.owns_lock());
        return m_data;
    }

    T& get() const noexcept {
        assert(m_data != nullptr && m_lock.owns_lock());
        return *m_data;
    }

    bool ownsLock() const noexcept { return m_data != nullptr && m_lock.owns_lock(); }

    explicit operator bool() const noexcept { return ownsLock(); }

    void unlock() {
        if (m_lock.owns_lock()) {
            m_data = nullptr;
            m_lock.unlock();
        }
    }

private:
    std::unique_lock<std::mutex> m_lock;
    T* m_data;
};

// Rust-inspired data-owning mutex: pairs a std::mutex with the protected value
// T so callers can only reach T while holding a MutexGuard.
template <typename T>
class Mutex {
public:
    template <typename U = T,
              typename std::enable_if<std::is_default_constructible<U>::value, int>::type = 0>
    Mutex() : m_mutex(), m_data() {}

    template <typename First,
              typename... Rest,
              typename std::enable_if<
                  !std::is_same<typename std::decay<First>::type, Mutex>::value &&
                      std::is_constructible<T, First&&, Rest&&...>::value,
                  int>::type = 0>
    explicit Mutex(First&& first, Rest&&... rest)
        : m_mutex(), m_data(std::forward<First>(first), std::forward<Rest>(rest)...) {}

    Mutex(const Mutex&) = delete;
    Mutex& operator=(const Mutex&) = delete;
    Mutex(Mutex&&) = delete;
    Mutex& operator=(Mutex&&) = delete;

    BB_NODISCARD MutexGuard<T> lock() {
        std::unique_lock<std::mutex> guard(m_mutex);
        return MutexGuard<T>(std::move(guard), &m_data);
    }

    BB_NODISCARD MutexGuard<const T> lock() const {
        std::unique_lock<std::mutex> guard(m_mutex);
        return MutexGuard<const T>(std::move(guard), &m_data);
    }

    BB_NODISCARD ::Optional<MutexGuard<T>> tryLock() {
        std::unique_lock<std::mutex> guard(m_mutex, std::try_to_lock);
        if (!guard.owns_lock()) {
            return nullOpt;
        }
        return ::Optional<MutexGuard<T>>(MutexGuard<T>(std::move(guard), &m_data));
    }

    BB_NODISCARD ::Optional<MutexGuard<const T>> tryLock() const {
        std::unique_lock<std::mutex> guard(m_mutex, std::try_to_lock);
        if (!guard.owns_lock()) {
            return nullOpt;
        }
        return ::Optional<MutexGuard<const T>>(MutexGuard<const T>(std::move(guard), &m_data));
    }

    template <typename Fn>
    auto withLock(Fn&& fn) -> decltype(fn(std::declval<T&>())) {
        MutexGuard<T> guard = lock();
        return std::forward<Fn>(fn)(*guard);
    }

    template <typename Fn>
    auto withLock(Fn&& fn) const -> decltype(fn(std::declval<const T&>())) {
        MutexGuard<const T> guard = lock();
        return std::forward<Fn>(fn)(*guard);
    }

private:
    mutable std::mutex m_mutex;
    T m_data;
};

}  // namespace bbcore
