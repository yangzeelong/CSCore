#include "bbcore/concurrency/Mutex.hpp"
#include "bbcore/concurrency/RwLock.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <string>
#include <thread>
#include <vector>

using bbcore::Mutex;
using bbcore::RwLock;

TEST(MutexTest, BasicLockTryLockAndWithLock) {
    Mutex<std::string> shared("init");

    {
        auto guard = shared.lock();
        EXPECT_TRUE(guard.ownsLock());
        EXPECT_EQ(*guard, "init");
        guard->append("-ok");
        EXPECT_EQ(guard.get(), "init-ok");

        auto busy = shared.tryLock();
        EXPECT_FALSE(busy.hasValue());

        guard.unlock();
        EXPECT_FALSE(guard.ownsLock());
    }

    auto acquired = shared.tryLock();
    ASSERT_TRUE(acquired.hasValue());
    EXPECT_EQ(*acquired.value(), "init-ok");
    acquired.value().unlock();

    const std::size_t len = shared.withLock([](std::string& s) {
        s.push_back('!');
        return s.size();
    });
    EXPECT_EQ(len, 8u);

    const Mutex<std::string>& constRef = shared;
    EXPECT_EQ(constRef.withLock([](const std::string& s) { return s; }), "init-ok!");
}

TEST(MutexTest, MultiThreadContention) {
    Mutex<int> counter(0);
    static constexpr int kThreads = 4;
    static constexpr int kIters = 5000;

    std::vector<std::thread> workers;
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&counter]() {
            for (int i = 0; i < kIters; ++i) {
                auto guard = counter.lock();
                ++(*guard);
            }
        });
    }
    for (auto& w : workers) {
        w.join();
    }

    EXPECT_EQ(*counter.lock(), kThreads * kIters);
}

TEST(RwLockTest, ConcurrentReadersAndExclusiveWriter) {
    RwLock<int> state(10);

    // Multiple readers can hold the lock simultaneously.
    {
        auto r1 = state.read();
        auto r2 = state.tryRead();
        ASSERT_TRUE(r2.hasValue());
        EXPECT_EQ(*r1, 10);
        EXPECT_EQ(*r2.value(), 10);

        // Writer cannot acquire while readers are active.
        auto w = state.tryWrite();
        EXPECT_FALSE(w.hasValue());
    }

    // Writer succeeds once all readers release.
    {
        auto w = state.tryWrite();
        ASSERT_TRUE(w.hasValue());
        *w.value() = 42;

        EXPECT_FALSE(state.tryRead().hasValue());
        EXPECT_FALSE(state.tryWrite().hasValue());
    }

    EXPECT_EQ(state.withRead([](const int& v) { return v; }), 42);
    state.withWrite([](int& v) { v += 8; });
    EXPECT_EQ(*state.read(), 50);
}

TEST(RwLockTest, MultiThreadReadersAndWriters) {
    RwLock<std::vector<int>> data;
    std::atomic<bool> done(false);
    std::atomic<int> readOps(0);

    std::vector<std::thread> readers;
    for (int r = 0; r < 3; ++r) {
        readers.emplace_back([&data, &done, &readOps]() {
            while (!done.load(std::memory_order_acquire)) {
                auto guard = data.read();
                if (!guard->empty()) {
                    // Elements are strictly sequential.
                    EXPECT_EQ(guard->back(), static_cast<int>(guard->size()));
                }
                readOps.fetch_add(1, std::memory_order_relaxed);
            }
        });
    }

    std::thread writer([&data, &done]() {
        for (int i = 1; i <= 500; ++i) {
            auto guard = data.write();
            guard->push_back(i);
        }
        done.store(true, std::memory_order_release);
    });

    writer.join();
    for (auto& r : readers) {
        r.join();
    }

    EXPECT_EQ(data.read()->size(), 500u);
    EXPECT_GT(readOps.load(), 0);
}
