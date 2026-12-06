#include "cacheforge/capacity/capacity_manager.hpp"
#include "cacheforge/stats/cache_stats.hpp"
#include "cacheforge/ttl/reaper_thread.hpp"
#include "cacheforge/ttl/ttl_policy.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

namespace cacheforge {
namespace {

struct FakeClock {
    using rep = std::chrono::milliseconds::rep;
    using period = std::chrono::milliseconds::period;
    using duration = std::chrono::milliseconds;
    using time_point = std::chrono::time_point<FakeClock>;
    static constexpr bool is_steady = true;

    static inline time_point current_time{duration{0}};

    static time_point now() noexcept {
        return current_time;
    }

    static void advance(duration d) noexcept {
        current_time += d;
    }

    static void reset() noexcept {
        current_time = time_point{duration{0}};
    }
};

TEST(TTLPolicyTest, NoTTLGivesNulloptAndNeverExpires) {
    FakeClock::reset();
    const auto expiry = TTLPolicy<FakeClock>::compute_expiry(std::nullopt, std::nullopt);
    EXPECT_FALSE(expiry.has_value());
    EXPECT_FALSE(TTLPolicy<FakeClock>::is_expired(expiry));

    FakeClock::advance(std::chrono::hours(24));
    EXPECT_FALSE(TTLPolicy<FakeClock>::is_expired(expiry));
}

TEST(TTLPolicyTest, EntryTTLOverridesDefaultTTL) {
    FakeClock::reset();
    const auto expiry = TTLPolicy<FakeClock>::compute_expiry(
        std::chrono::milliseconds(50),
        std::chrono::milliseconds(200));
    ASSERT_TRUE(expiry.has_value());
    EXPECT_EQ(*expiry, FakeClock::time_point(std::chrono::milliseconds(50)));

    EXPECT_FALSE(TTLPolicy<FakeClock>::is_expired(expiry));
    FakeClock::advance(std::chrono::milliseconds(49));
    EXPECT_FALSE(TTLPolicy<FakeClock>::is_expired(expiry));

    FakeClock::advance(std::chrono::milliseconds(1));
    EXPECT_TRUE(TTLPolicy<FakeClock>::is_expired(expiry));
}

TEST(TTLPolicyTest, FallsBackToDefaultTTL) {
    FakeClock::reset();
    const auto expiry = TTLPolicy<FakeClock>::compute_expiry(
        std::nullopt,
        std::chrono::milliseconds(100));
    ASSERT_TRUE(expiry.has_value());
    EXPECT_EQ(*expiry, FakeClock::time_point(std::chrono::milliseconds(100)));

    FakeClock::advance(std::chrono::milliseconds(99));
    EXPECT_FALSE(TTLPolicy<FakeClock>::is_expired(expiry));
    FakeClock::advance(std::chrono::milliseconds(1));
    EXPECT_TRUE(TTLPolicy<FakeClock>::is_expired(expiry));
}

TEST(TTLPolicyTest, NonPositiveTTLExpiresImmediately) {
    FakeClock::reset();
    const auto zero_exp = TTLPolicy<FakeClock>::compute_expiry(std::chrono::milliseconds(0));
    ASSERT_TRUE(zero_exp.has_value());
    EXPECT_TRUE(TTLPolicy<FakeClock>::is_expired(zero_exp));

    const auto neg_exp = TTLPolicy<FakeClock>::compute_expiry(std::chrono::milliseconds(-10));
    ASSERT_TRUE(neg_exp.has_value());
    EXPECT_TRUE(TTLPolicy<FakeClock>::is_expired(neg_exp));
}

TEST(ReaperThreadTest, StopsCleanlyOnDestructionEvenWithLongInterval) {
    std::atomic<int> ticks{0};
    const auto start = std::chrono::steady_clock::now();
    {
        ReaperThread reaper(std::chrono::hours(1), [&ticks] {
            ticks.fetch_add(1, std::memory_order_relaxed);
        });
        EXPECT_TRUE(reaper.running());
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;
    EXPECT_LT(elapsed, std::chrono::seconds(2));
}

TEST(ReaperThreadTest, InvokesCallbackPeriodicallyAndStopsExplicitly) {
    std::atomic<int> ticks{0};
    ReaperThread reaper(std::chrono::milliseconds(5), [&ticks] {
        ticks.fetch_add(1, std::memory_order_relaxed);
    });

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (ticks.load(std::memory_order_relaxed) < 2 &&
           std::chrono::steady_clock::now() < deadline) {
        std::this_thread::yield();
    }
    EXPECT_GE(ticks.load(std::memory_order_relaxed), 2);

    reaper.stop();
    EXPECT_FALSE(reaper.running());
}

TEST(CapacityManagerTest, EntryCountEstimatorReturnsOne) {
    EntryCountEstimator est;
    EXPECT_EQ(est(42, std::string("hello")), 1U);
}

TEST(CapacityManagerTest, TracksUsageAndEvictionThresholds) {
    CapacityManager mgr(10);
    EXPECT_EQ(mgr.limit(), 10U);
    EXPECT_EQ(mgr.usage(), 0U);
    EXPECT_TRUE(mgr.can_fit(10));
    EXPECT_FALSE(mgr.can_fit(11));

    EXPECT_FALSE(mgr.needs_eviction(6));
    mgr.on_add(6);
    EXPECT_EQ(mgr.usage(), 6U);

    EXPECT_FALSE(mgr.needs_eviction(4));
    EXPECT_TRUE(mgr.needs_eviction(5));

    mgr.on_add(4);
    EXPECT_EQ(mgr.usage(), 10U);
    EXPECT_TRUE(mgr.needs_eviction(1));

    mgr.on_remove(3);
    EXPECT_EQ(mgr.usage(), 7U);
    EXPECT_FALSE(mgr.needs_eviction(3));

    mgr.on_remove(100);
    EXPECT_EQ(mgr.usage(), 0U);

    mgr.on_add(5);
    mgr.clear();
    EXPECT_EQ(mgr.usage(), 0U);
}

TEST(CacheStatsTest, RecordsCountersAndResets) {
    CacheStats stats;
    stats.record_hit();
    stats.record_hit();
    stats.record_hit();
    stats.record_miss();
    stats.record_eviction();
    stats.record_expiration();

    const auto snap = stats.snapshot();
    EXPECT_EQ(snap.hits, 3U);
    EXPECT_EQ(snap.misses, 1U);
    EXPECT_EQ(snap.evictions, 1U);
    EXPECT_EQ(snap.expirations, 1U);
    EXPECT_DOUBLE_EQ(snap.hit_rate(), 0.75);

    stats.reset();
    const auto zero_snap = stats.snapshot();
    EXPECT_EQ(zero_snap.hits, 0U);
    EXPECT_EQ(zero_snap.misses, 0U);
    EXPECT_EQ(zero_snap.evictions, 0U);
    EXPECT_EQ(zero_snap.expirations, 0U);
    EXPECT_DOUBLE_EQ(zero_snap.hit_rate(), 0.0);
}

TEST(CacheStatsTest, ConcurrentIncrementsAreExact) {
    CacheStats stats;
    constexpr int kThreads = 4;
    constexpr int kIters = 10000;

    std::vector<std::jthread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&stats] {
            for (int i = 0; i < kIters; ++i) {
                stats.record_hit();
                stats.record_miss();
                stats.record_eviction();
                stats.record_expiration();
            }
        });
    }
    threads.clear();

    const auto snap = stats.snapshot();
    const auto expected = static_cast<std::uint64_t>(kThreads) * kIters;
    EXPECT_EQ(snap.hits, expected);
    EXPECT_EQ(snap.misses, expected);
    EXPECT_EQ(snap.evictions, expected);
    EXPECT_EQ(snap.expirations, expected);
    EXPECT_DOUBLE_EQ(snap.hit_rate(), 0.5);
}

}  // namespace
}  // namespace cacheforge
