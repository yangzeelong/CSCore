#include "bbcore/concurrency/Sync.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <thread>
#include <vector>

using bbcore::Barrier;
using bbcore::CountingSemaphore;
using bbcore::Latch;

TEST(SyncTest, LatchCountDownAndArriveAndWait) {
    Latch zeroLatch(0);
    EXPECT_TRUE(zeroLatch.tryWait());
    zeroLatch.wait();

    constexpr int kWorkers = 4;
    Latch ready(kWorkers);
    Latch start(1);
    std::atomic<int> completed(0);

    std::vector<std::thread> threads;
    for (int i = 0; i < kWorkers; ++i) {
        threads.emplace_back([&]() {
            ready.countDown();
            start.wait();
            completed.fetch_add(1, std::memory_order_relaxed);
        });
    }

    ready.wait();
    EXPECT_TRUE(ready.tryWait());
    EXPECT_EQ(completed.load(), 0);

    start.countDown();
    for (auto& t : threads) {
        t.join();
    }
    EXPECT_EQ(completed.load(), kWorkers);

    // arriveAndWait with 2 participants
    Latch pairLatch(2);
    std::thread peer([&pairLatch]() { pairLatch.arriveAndWait(); });
    pairLatch.arriveAndWait();
    peer.join();
    EXPECT_TRUE(pairLatch.tryWait());
}

TEST(SyncTest, BarrierReusablePhasesAndDrop) {
    constexpr int kThreads = 4;
    constexpr int kRounds = 5;
    int phaseCompletions = 0;
    std::atomic<int> workSum(0);

    auto onComplete = [&phaseCompletions]() { ++phaseCompletions; };
    Barrier<decltype(onComplete)> barrier(kThreads, onComplete);

    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&, t]() {
            for (int r = 0; r < kRounds; ++r) {
                workSum.fetch_add(1, std::memory_order_relaxed);
                if (t == 0 && r == kRounds - 1) {
                    barrier.arriveAndDrop();
                } else {
                    barrier.arriveAndWait();
                }
            }
        });
    }

    for (auto& th : threads) {
        th.join();
    }

    EXPECT_EQ(phaseCompletions, kRounds);
    EXPECT_EQ(workSum.load(), kThreads * kRounds);

    // One thread dropped in the last round, so remaining expected count is kThreads - 1.
    std::vector<std::thread> remaining;
    for (int t = 0; t < kThreads - 1; ++t) {
        remaining.emplace_back([&barrier]() { barrier.arriveAndWait(); });
    }
    for (auto& th : remaining) {
        th.join();
    }
    EXPECT_EQ(phaseCompletions, kRounds + 1);
}

TEST(SyncTest, CountingSemaphoreConcurrencyLimitAndTimeouts) {
    CountingSemaphore sem(2);
    EXPECT_TRUE(sem.tryAcquire());
    EXPECT_TRUE(sem.tryAcquire());
    EXPECT_FALSE(sem.tryAcquire());

    EXPECT_FALSE(sem.tryAcquireFor(std::chrono::milliseconds(10)));
    EXPECT_FALSE(sem.tryAcquireUntil(
        std::chrono::steady_clock::now() + std::chrono::milliseconds(10)));

    sem.release(2);

    // Enforce max concurrency of 2 across 6 workers.
    std::atomic<int> active(0);
    std::atomic<int> maxObserved(0);
    std::vector<std::thread> workers;
    for (int i = 0; i < 6; ++i) {
        workers.emplace_back([&]() {
            for (int iter = 0; iter < 10; ++iter) {
                sem.acquire();
                int cur = active.fetch_add(1, std::memory_order_acq_rel) + 1;
                int prevMax = maxObserved.load(std::memory_order_relaxed);
                while (cur > prevMax && !maxObserved.compare_exchange_weak(prevMax, cur)) {
                }
                std::this_thread::yield();
                active.fetch_sub(1, std::memory_order_acq_rel);
                sem.release();
            }
        });
    }
    for (auto& w : workers) {
        w.join();
    }
    EXPECT_LE(maxObserved.load(), 2);
    EXPECT_EQ(active.load(), 0);
}
