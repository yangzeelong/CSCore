#pragma once

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <memory>
#include <mutex>
#include <thread>
#include <type_traits>
#include <utility>

namespace bbcore {

struct NoStopStateT {
    explicit constexpr NoStopStateT() noexcept = default;
};

namespace detail {

struct StopCallbackNode {
    StopCallbackNode* m_prev = nullptr;
    StopCallbackNode* m_next = nullptr;
    void (*m_invoke)(StopCallbackNode*) = nullptr;
    bool m_inList = false;
    bool m_executing = false;
    bool m_completed = false;
    bool* m_destroyedFlag = nullptr;
    std::thread::id m_executingThread{};
};

class StopState {
public:
    StopState() noexcept : m_stopRequested(false), m_sourceCount(1) {}

    StopState(const StopState&) = delete;
    StopState& operator=(const StopState&) = delete;

    void addSource() noexcept { m_sourceCount.fetch_add(1, std::memory_order_relaxed); }

    void releaseSource() noexcept { m_sourceCount.fetch_sub(1, std::memory_order_release); }

    bool stopRequested() const noexcept {
        return m_stopRequested.load(std::memory_order_acquire);
    }

    bool stopPossible() const noexcept {
        return m_stopRequested.load(std::memory_order_acquire) ||
               m_sourceCount.load(std::memory_order_acquire) > 0;
    }

    bool requestStop() {
        std::unique_lock<std::mutex> lock(m_mutex);
        if (m_stopRequested.load(std::memory_order_relaxed)) {
            return false;
        }
        m_stopRequested.store(true, std::memory_order_release);

        while (m_head != nullptr) {
            StopCallbackNode* node = m_head;
            unlinkLocked(node);

            bool destroyedInCallback = false;
            node->m_executing = true;
            node->m_completed = false;
            node->m_executingThread = std::this_thread::get_id();
            node->m_destroyedFlag = &destroyedInCallback;

            lock.unlock();
            node->m_invoke(node);
            lock.lock();

            if (!destroyedInCallback) {
                node->m_destroyedFlag = nullptr;
                node->m_executing = false;
                node->m_completed = true;
                m_doneCv.notify_all();
            }
        }
        return true;
    }

    // Returns true if registered in the callback list, or false if stop was
    // already requested (in which case the callback is invoked immediately).
    bool registerCallback(StopCallbackNode* node) {
        std::unique_lock<std::mutex> lock(m_mutex);
        if (m_stopRequested.load(std::memory_order_acquire)) {
            lock.unlock();
            node->m_invoke(node);
            return false;
        }
        node->m_prev = nullptr;
        node->m_next = m_head;
        if (m_head != nullptr) {
            m_head->m_prev = node;
        }
        m_head = node;
        node->m_inList = true;
        return true;
    }

    void unregisterCallback(StopCallbackNode* node) noexcept {
        std::unique_lock<std::mutex> lock(m_mutex);
        if (node->m_inList) {
            unlinkLocked(node);
            return;
        }
        if (node->m_executing) {
            if (node->m_executingThread == std::this_thread::get_id()) {
                if (node->m_destroyedFlag != nullptr) {
                    *node->m_destroyedFlag = true;
                }
                return;
            }
            m_doneCv.wait(lock, [node]() { return node->m_completed; });
        }
    }

private:
    void unlinkLocked(StopCallbackNode* node) noexcept {
        if (node->m_prev != nullptr) {
            node->m_prev->m_next = node->m_next;
        } else {
            m_head = node->m_next;
        }
        if (node->m_next != nullptr) {
            node->m_next->m_prev = node->m_prev;
        }
        node->m_prev = nullptr;
        node->m_next = nullptr;
        node->m_inList = false;
    }

    std::atomic<bool> m_stopRequested;
    std::atomic<std::size_t> m_sourceCount;
    std::mutex m_mutex;
    std::condition_variable m_doneCv;
    StopCallbackNode* m_head = nullptr;
};

}  // namespace detail

class StopSource;

template <typename Callback>
class StopCallback;

// C++14 stand-in for C++20 std::stop_token: lightweight, copyable handle
// observing whether a StopSource has requested cancellation.
class StopToken {
public:
    StopToken() noexcept = default;
    StopToken(const StopToken&) noexcept = default;
    StopToken(StopToken&&) noexcept = default;
    StopToken& operator=(const StopToken&) noexcept = default;
    StopToken& operator=(StopToken&&) noexcept = default;
    ~StopToken() = default;

    bool stopRequested() const noexcept {
        return m_state != nullptr && m_state->stopRequested();
    }

    bool stopPossible() const noexcept {
        return m_state != nullptr && m_state->stopPossible();
    }

    void swap(StopToken& other) noexcept { m_state.swap(other.m_state); }

    friend bool operator==(const StopToken& lhs, const StopToken& rhs) noexcept {
        return lhs.m_state == rhs.m_state;
    }

    friend bool operator!=(const StopToken& lhs, const StopToken& rhs) noexcept {
        return lhs.m_state != rhs.m_state;
    }

private:
    friend class StopSource;
    template <typename Callback>
    friend class StopCallback;

    explicit StopToken(std::shared_ptr<detail::StopState> state) noexcept
        : m_state(std::move(state)) {}

    std::shared_ptr<detail::StopState> m_state;
};

// C++14 stand-in for C++20 std::stop_source: owns/shares cancellation state
// and triggers stop requests and registered callbacks.
class StopSource {
public:
    StopSource() : m_state(std::make_shared<detail::StopState>()) {}

    explicit StopSource(NoStopStateT) noexcept : m_state(nullptr) {}

    StopSource(const StopSource& other) noexcept : m_state(other.m_state) {
        if (m_state != nullptr) {
            m_state->addSource();
        }
    }

    StopSource(StopSource&& other) noexcept : m_state(std::move(other.m_state)) {}

    StopSource& operator=(const StopSource& other) noexcept {
        if (this != &other) {
            release();
            m_state = other.m_state;
            if (m_state != nullptr) {
                m_state->addSource();
            }
        }
        return *this;
    }

    StopSource& operator=(StopSource&& other) noexcept {
        if (this != &other) {
            release();
            m_state = std::move(other.m_state);
        }
        return *this;
    }

    ~StopSource() { release(); }

    StopToken getToken() const noexcept { return StopToken(m_state); }

    bool stopPossible() const noexcept { return m_state != nullptr; }

    bool stopRequested() const noexcept {
        return m_state != nullptr && m_state->stopRequested();
    }

    bool requestStop() { return m_state != nullptr && m_state->requestStop(); }

    void swap(StopSource& other) noexcept { m_state.swap(other.m_state); }

    friend bool operator==(const StopSource& lhs, const StopSource& rhs) noexcept {
        return lhs.m_state == rhs.m_state;
    }

    friend bool operator!=(const StopSource& lhs, const StopSource& rhs) noexcept {
        return lhs.m_state != rhs.m_state;
    }

private:
    void release() noexcept {
        if (m_state != nullptr) {
            m_state->releaseSource();
            m_state.reset();
        }
    }

    std::shared_ptr<detail::StopState> m_state;
};

// RAII callback registration for a StopToken. If stop was already requested,
// invokes the callback synchronously during construction; otherwise registers
// it and safely deregisters on destruction (waiting if concurrently running).
template <typename Callback>
class StopCallback : private detail::StopCallbackNode {
public:
    template <typename Fn,
              typename std::enable_if<std::is_constructible<Callback, Fn&&>::value, int>::type = 0>
    StopCallback(const StopToken& token, Fn&& callback)
        : m_state(token.m_state), m_callback(std::forward<Fn>(callback)) {
        init();
    }

    template <typename Fn,
              typename std::enable_if<std::is_constructible<Callback, Fn&&>::value, int>::type = 0>
    StopCallback(StopToken&& token, Fn&& callback)
        : m_state(std::move(token.m_state)), m_callback(std::forward<Fn>(callback)) {
        init();
    }

    StopCallback(const StopCallback&) = delete;
    StopCallback& operator=(const StopCallback&) = delete;
    StopCallback(StopCallback&&) = delete;
    StopCallback& operator=(StopCallback&&) = delete;

    ~StopCallback() {
        if (m_state != nullptr) {
            m_state->unregisterCallback(this);
        }
    }

private:
    static void invokeThunk(detail::StopCallbackNode* base) {
        auto* self = static_cast<StopCallback*>(base);
        self->m_callback();
    }

    void init() {
        if (m_state != nullptr && m_state->stopPossible()) {
            this->m_invoke = &invokeThunk;
            if (!m_state->registerCallback(this)) {
                m_state.reset();
            }
        } else {
            m_state.reset();
        }
    }

    std::shared_ptr<detail::StopState> m_state;
    Callback m_callback;
};

}  // namespace bbcore
