#pragma once

#include <cassert>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <utility>

namespace bbcore {

namespace detail {

struct NoopCompletion {
    void operator()() const noexcept {}
};

}  // namespace detail

// C++14 stand-in for C++20 std::latch: single-use downward counter that lets
// threads block until the counter reaches zero.
class Latch {
public:
    explicit Latch(std::ptrdiff_t expected) : m_count(expected) { assert(expected >= 0); }

    Latch(const Latch&) = delete;
    Latch& operator=(const Latch&) = delete;
    Latch(Latch&&) = delete;
    Latch& operator=(Latch&&) = delete;

    void countDown(std::ptrdiff_t n = 1) {
        std::unique_lock<std::mutex> lock(m_mutex);
        assert(n >= 0 && n <= m_count);
        m_count -= n;
        if (m_count == 0) {
            m_cv.notify_all();
        }
    }

    bool tryWait() const noexcept {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_count == 0;
    }

    void wait() const {
        std::unique_lock<std::mutex> lock(m_mutex);
        m_cv.wait(lock, [this]() { return m_count == 0; });
    }

    void arriveAndWait(std::ptrdiff_t n = 1) {
        std::unique_lock<std::mutex> lock(m_mutex);
        assert(n >= 0 && n <= m_count);
        m_count -= n;
        if (m_count == 0) {
            m_cv.notify_all();
            return;
        }
        m_cv.wait(lock, [this]() { return m_count == 0; });
    }

private:
    mutable std::mutex m_mutex;
    mutable std::condition_variable m_cv;
    std::ptrdiff_t m_count;
};

// C++14 stand-in for C++20 std::barrier: reusable phase synchronization
// barrier with an optional completion callback invoked once per completed phase.
template <typename CompletionFn = detail::NoopCompletion>
class Barrier {
public:
    class ArrivalToken {
    public:
        ArrivalToken(const ArrivalToken&) = delete;
        ArrivalToken& operator=(const ArrivalToken&) = delete;
        ArrivalToken(ArrivalToken&&) noexcept = default;
        ArrivalToken& operator=(ArrivalToken&&) noexcept = default;

    private:
        friend class Barrier;
        explicit ArrivalToken(std::size_t phase) noexcept : m_phase(phase) {}
        std::size_t m_phase;
    };

    explicit Barrier(std::ptrdiff_t expected, CompletionFn onCompletion = CompletionFn())
        : m_expected(expected),
          m_remaining(expected),
          m_phase(0),
          m_onCompletion(std::move(onCompletion)) {
        assert(expected >= 0);
    }

    Barrier(const Barrier&) = delete;
    Barrier& operator=(const Barrier&) = delete;
    Barrier(Barrier&&) = delete;
    Barrier& operator=(Barrier&&) = delete;

    ArrivalToken arrive(std::ptrdiff_t n = 1) {
        std::unique_lock<std::mutex> lock(m_mutex);
        const std::size_t currentPhase = m_phase;
        assert(n > 0 && n <= m_remaining);
        m_remaining -= n;
        if (m_remaining == 0) {
            completePhaseLocked();
        }
        return ArrivalToken(currentPhase);
    }

    void wait(ArrivalToken&& token) const {
        std::unique_lock<std::mutex> lock(m_mutex);
        const std::size_t targetPhase = token.m_phase;
        m_cv.wait(lock, [this, targetPhase]() { return m_phase != targetPhase; });
    }

    void arriveAndWait() {
        std::unique_lock<std::mutex> lock(m_mutex);
        const std::size_t currentPhase = m_phase;
        assert(m_remaining > 0);
        --m_remaining;
        if (m_remaining == 0) {
            completePhaseLocked();
            return;
        }
        m_cv.wait(lock, [this, currentPhase]() { return m_phase != currentPhase; });
    }

    void arriveAndDrop() {
        std::unique_lock<std::mutex> lock(m_mutex);
        assert(m_expected > 0 && m_remaining > 0);
        --m_expected;
        --m_remaining;
        if (m_remaining == 0) {
            completePhaseLocked();
        }
    }

private:
    void completePhaseLocked() {
        m_onCompletion();
        m_remaining = m_expected;
        ++m_phase;
        m_cv.notify_all();
    }

    mutable std::mutex m_mutex;
    mutable std::condition_variable m_cv;
    std::ptrdiff_t m_expected;
    std::ptrdiff_t m_remaining;
    std::size_t m_phase;
    CompletionFn m_onCompletion;
};

// C++14 stand-in for C++20 std::counting_semaphore: lightweight counting
// semaphore supporting blocking acquire, tryAcquire, and timed waits.
class CountingSemaphore {
public:
    explicit CountingSemaphore(std::ptrdiff_t desired) : m_count(desired) {
        assert(desired >= 0);
    }

    CountingSemaphore(const CountingSemaphore&) = delete;
    CountingSemaphore& operator=(const CountingSemaphore&) = delete;
    CountingSemaphore(CountingSemaphore&&) = delete;
    CountingSemaphore& operator=(CountingSemaphore&&) = delete;

    void release(std::ptrdiff_t update = 1) {
        std::unique_lock<std::mutex> lock(m_mutex);
        assert(update >= 0);
        if (update == 0) {
            return;
        }
        m_count += update;
        if (update == 1) {
            m_cv.notify_one();
        } else {
            m_cv.notify_all();
        }
    }

    void acquire() {
        std::unique_lock<std::mutex> lock(m_mutex);
        m_cv.wait(lock, [this]() { return m_count > 0; });
        --m_count;
    }

    bool tryAcquire() {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_count > 0) {
            --m_count;
            return true;
        }
        return false;
    }

    template <typename Rep, typename Period>
    bool tryAcquireFor(const std::chrono::duration<Rep, Period>& relTime) {
        std::unique_lock<std::mutex> lock(m_mutex);
        if (!m_cv.wait_for(lock, relTime, [this]() { return m_count > 0; })) {
            return false;
        }
        --m_count;
        return true;
    }

    template <typename Clock, typename Duration>
    bool tryAcquireUntil(const std::chrono::time_point<Clock, Duration>& absTime) {
        std::unique_lock<std::mutex> lock(m_mutex);
        if (!m_cv.wait_until(lock, absTime, [this]() { return m_count > 0; })) {
            return false;
        }
        --m_count;
        return true;
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::ptrdiff_t m_count;
};

}  // namespace bbcore
