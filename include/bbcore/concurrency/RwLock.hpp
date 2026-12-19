#pragma once

#include "bbcore/CompilerFeatures.hpp"
#include "bbcore/stdx/Optional.hpp"

#include <cassert>
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <type_traits>
#include <utility>

namespace bbcore {

namespace detail {

// Writer-preferring reader-writer lock built on C++14 std::mutex +
// std::condition_variable so waiting writers are not starved by steady readers.
class RwLockCore {
public:
    RwLockCore() noexcept = default;
    RwLockCore(const RwLockCore&) = delete;
    RwLockCore& operator=(const RwLockCore&) = delete;

    void lockShared() {
        std::unique_lock<std::mutex> lock(m_mutex);
        m_readCv.wait(lock, [this]() { return !m_writerActive && m_waitingWriters == 0; });
        ++m_activeReaders;
    }

    bool tryLockShared() {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_writerActive || m_waitingWriters > 0) {
            return false;
        }
        ++m_activeReaders;
        return true;
    }

    void unlockShared() {
        std::unique_lock<std::mutex> lock(m_mutex);
        assert(m_activeReaders > 0);
        --m_activeReaders;
        if (m_activeReaders == 0 && m_waitingWriters > 0) {
            m_writeCv.notify_one();
        }
    }

    void lockExclusive() {
        std::unique_lock<std::mutex> lock(m_mutex);
        ++m_waitingWriters;
        m_writeCv.wait(lock, [this]() { return !m_writerActive && m_activeReaders == 0; });
        --m_waitingWriters;
        m_writerActive = true;
    }

    bool tryLockExclusive() {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_writerActive || m_activeReaders > 0) {
            return false;
        }
        m_writerActive = true;
        return true;
    }

    void unlockExclusive() {
        std::unique_lock<std::mutex> lock(m_mutex);
        assert(m_writerActive);
        m_writerActive = false;
        if (m_waitingWriters > 0) {
            m_writeCv.notify_one();
        } else {
            m_readCv.notify_all();
        }
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_readCv;
    std::condition_variable m_writeCv;
    std::size_t m_activeReaders = 0;
    std::size_t m_waitingWriters = 0;
    bool m_writerActive = false;
};

}  // namespace detail

template <typename T>
class ReadGuard {
public:
    ReadGuard(detail::RwLockCore* core, const T* data) noexcept : m_core(core), m_data(data) {}

    ReadGuard(const ReadGuard&) = delete;
    ReadGuard& operator=(const ReadGuard&) = delete;

    ReadGuard(ReadGuard&& other) noexcept : m_core(other.m_core), m_data(other.m_data) {
        other.m_core = nullptr;
        other.m_data = nullptr;
    }

    ReadGuard& operator=(ReadGuard&& other) noexcept {
        if (this != &other) {
            unlock();
            m_core = other.m_core;
            m_data = other.m_data;
            other.m_core = nullptr;
            other.m_data = nullptr;
        }
        return *this;
    }

    ~ReadGuard() { unlock(); }

    const T& operator*() const noexcept {
        assert(m_core != nullptr && m_data != nullptr);
        return *m_data;
    }

    const T* operator->() const noexcept {
        assert(m_core != nullptr && m_data != nullptr);
        return m_data;
    }

    const T& get() const noexcept {
        assert(m_core != nullptr && m_data != nullptr);
        return *m_data;
    }

    bool ownsLock() const noexcept { return m_core != nullptr; }
    explicit operator bool() const noexcept { return ownsLock(); }

    void unlock() {
        if (m_core != nullptr) {
            detail::RwLockCore* core = m_core;
            m_core = nullptr;
            m_data = nullptr;
            core->unlockShared();
        }
    }

private:
    detail::RwLockCore* m_core;
    const T* m_data;
};

template <typename T>
class WriteGuard {
public:
    WriteGuard(detail::RwLockCore* core, T* data) noexcept : m_core(core), m_data(data) {}

    WriteGuard(const WriteGuard&) = delete;
    WriteGuard& operator=(const WriteGuard&) = delete;

    WriteGuard(WriteGuard&& other) noexcept : m_core(other.m_core), m_data(other.m_data) {
        other.m_core = nullptr;
        other.m_data = nullptr;
    }

    WriteGuard& operator=(WriteGuard&& other) noexcept {
        if (this != &other) {
            unlock();
            m_core = other.m_core;
            m_data = other.m_data;
            other.m_core = nullptr;
            other.m_data = nullptr;
        }
        return *this;
    }

    ~WriteGuard() { unlock(); }

    T& operator*() const noexcept {
        assert(m_core != nullptr && m_data != nullptr);
        return *m_data;
    }

    T* operator->() const noexcept {
        assert(m_core != nullptr && m_data != nullptr);
        return m_data;
    }

    T& get() const noexcept {
        assert(m_core != nullptr && m_data != nullptr);
        return *m_data;
    }

    bool ownsLock() const noexcept { return m_core != nullptr; }
    explicit operator bool() const noexcept { return ownsLock(); }

    void unlock() {
        if (m_core != nullptr) {
            detail::RwLockCore* core = m_core;
            m_core = nullptr;
            m_data = nullptr;
            core->unlockExclusive();
        }
    }

private:
    detail::RwLockCore* m_core;
    T* m_data;
};

// Rust-inspired data-owning reader-writer lock: allows many concurrent readers
// (ReadGuard<T>) or one exclusive writer (WriteGuard<T>).
template <typename T>
class RwLock {
public:
    template <typename U = T,
              typename std::enable_if<std::is_default_constructible<U>::value, int>::type = 0>
    RwLock() : m_core(), m_data() {}

    template <typename First,
              typename... Rest,
              typename std::enable_if<
                  !std::is_same<typename std::decay<First>::type, RwLock>::value &&
                      std::is_constructible<T, First&&, Rest&&...>::value,
                  int>::type = 0>
    explicit RwLock(First&& first, Rest&&... rest)
        : m_core(), m_data(std::forward<First>(first), std::forward<Rest>(rest)...) {}

    RwLock(const RwLock&) = delete;
    RwLock& operator=(const RwLock&) = delete;
    RwLock(RwLock&&) = delete;
    RwLock& operator=(RwLock&&) = delete;

    BB_NODISCARD ReadGuard<T> read() const {
        m_core.lockShared();
        return ReadGuard<T>(&m_core, &m_data);
    }

    BB_NODISCARD ::Optional<ReadGuard<T>> tryRead() const {
        if (!m_core.tryLockShared()) {
            return nullOpt;
        }
        return ::Optional<ReadGuard<T>>(ReadGuard<T>(&m_core, &m_data));
    }

    BB_NODISCARD WriteGuard<T> write() {
        m_core.lockExclusive();
        return WriteGuard<T>(&m_core, &m_data);
    }

    BB_NODISCARD ::Optional<WriteGuard<T>> tryWrite() {
        if (!m_core.tryLockExclusive()) {
            return nullOpt;
        }
        return ::Optional<WriteGuard<T>>(WriteGuard<T>(&m_core, &m_data));
    }

    template <typename Fn>
    auto withRead(Fn&& fn) const -> decltype(fn(std::declval<const T&>())) {
        ReadGuard<T> guard = read();
        return std::forward<Fn>(fn)(*guard);
    }

    template <typename Fn>
    auto withWrite(Fn&& fn) -> decltype(fn(std::declval<T&>())) {
        WriteGuard<T> guard = write();
        return std::forward<Fn>(fn)(*guard);
    }

private:
    mutable detail::RwLockCore m_core;
    T m_data;
};

}  // namespace bbcore
