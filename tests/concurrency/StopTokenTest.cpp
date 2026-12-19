#include "bbcore/concurrency/StopToken.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <thread>

using bbcore::NoStopStateT;
using bbcore::StopCallback;
using bbcore::StopSource;
using bbcore::StopToken;

TEST(StopTokenTest, DefaultAndNoStopState) {
    StopToken emptyToken;
    EXPECT_FALSE(emptyToken.stopPossible());
    EXPECT_FALSE(emptyToken.stopRequested());

    StopSource noState(NoStopStateT{});
    EXPECT_FALSE(noState.stopPossible());
    EXPECT_FALSE(noState.stopRequested());
    EXPECT_FALSE(noState.requestStop());
    EXPECT_FALSE(noState.getToken().stopPossible());
}

TEST(StopTokenTest, RequestStopAndSourceLifetime) {
    StopToken token;
    {
        StopSource source;
        token = source.getToken();
        EXPECT_TRUE(token.stopPossible());
        EXPECT_FALSE(token.stopRequested());
    }
    // All StopSources destroyed without requesting stop -> stop is no longer possible.
    EXPECT_FALSE(token.stopPossible());
    EXPECT_FALSE(token.stopRequested());

    StopSource source;
    StopToken t1 = source.getToken();
    StopToken t2 = t1;
    EXPECT_EQ(t1, t2);
    EXPECT_TRUE(source.requestStop());
    EXPECT_FALSE(source.requestStop());  // Idempotent
    EXPECT_TRUE(t1.stopRequested());
    EXPECT_TRUE(t2.stopRequested());
}

TEST(StopTokenTest, CallbackRegistrationAndImmediateInvocation) {
    StopSource source;
    StopToken token = source.getToken();

    int hits = 0;
    {
        StopCallback<std::function<void()>> cb(token, [&hits]() { ++hits; });
        EXPECT_EQ(hits, 0);
    }
    // Unregistered before stop -> must not run.
    EXPECT_TRUE(source.requestStop());
    EXPECT_EQ(hits, 0);

    // Registering after stop already requested -> runs synchronously right away.
    StopCallback<std::function<void()>> immediate(token, [&hits]() { hits += 10; });
    EXPECT_EQ(hits, 10);
}

TEST(StopTokenTest, MultipleCallbacksAndSelfDestruction) {
    StopSource source;
    StopToken token = source.getToken();

    int count = 0;
    StopCallback<std::function<void()>> cb1(token, [&count]() { ++count; });

    using CbType = StopCallback<std::function<void()>>;
    std::unique_ptr<CbType> selfDestroying;
    selfDestroying.reset(new CbType(token, [&count, &selfDestroying]() {
        ++count;
        selfDestroying.reset();  // Must not deadlock or use-after-free
    }));

    EXPECT_TRUE(source.requestStop());
    EXPECT_EQ(count, 2);
    EXPECT_EQ(selfDestroying, nullptr);
}

TEST(StopTokenTest, ConcurrentUnregisterWaitsForRunningCallback) {
    StopSource source;
    StopToken token = source.getToken();

    std::atomic<bool> callbackStarted(false);
    std::atomic<bool> callbackFinished(false);

    using CbType = StopCallback<std::function<void()>>;
    auto cb = std::unique_ptr<CbType>(new CbType(token, [&]() {
        callbackStarted.store(true, std::memory_order_release);
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        callbackFinished.store(true, std::memory_order_release);
    }));

    std::thread stopper([&source]() { source.requestStop(); });

    while (!callbackStarted.load(std::memory_order_acquire)) {
        std::this_thread::yield();
    }
    // Destroying cb from another thread while its callback is mid-flight must
    // block until the callback finishes.
    cb.reset();
    EXPECT_TRUE(callbackFinished.load(std::memory_order_acquire));

    stopper.join();
}
