#include "cacheforge/concepts.hpp"
#include "cacheforge/storage/kv_store.hpp"
#include "cacheforge/types.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <memory>
#include <optional>
#include <string>

namespace {

struct DummyPolicy {
    void on_insert(const std::string&) {}
    void on_access(const std::string&) {}
    void on_erase(const std::string&) {}
    [[nodiscard]] std::optional<std::string> evict_candidate() const { return std::nullopt; }
    void clear() {}
};

struct DummyWeightEstimator {
    [[nodiscard]] std::size_t operator()(const std::string&, const int&) const { return 1; }
};

struct FakeClock {
    using duration = std::chrono::steady_clock::duration;
    using time_point = std::chrono::steady_clock::time_point;
    static time_point now() { return time_point{}; }
};

struct NonHashable {};

// Compile-time concept checks
static_assert(cacheforge::HashableKey<int>);
static_assert(cacheforge::HashableKey<std::string>);
static_assert(!cacheforge::HashableKey<NonHashable>);

static_assert(cacheforge::MovableValue<int>);
static_assert(cacheforge::MovableValue<std::unique_ptr<int>>);

static_assert(cacheforge::EvictionPolicy<DummyPolicy, std::string>);
static_assert(cacheforge::WeightEstimator<DummyWeightEstimator, std::string, int>);
static_assert(cacheforge::ClockLike<std::chrono::steady_clock>);
static_assert(cacheforge::ClockLike<FakeClock>);

TEST(FoundationSmokeTest, TypesAndSnapshotDefaults) {
    cacheforge::CacheConfig cfg;
    EXPECT_EQ(cfg.capacity, 1024U);
    EXPECT_EQ(cfg.num_shards, 16U);
    EXPECT_FALSE(cfg.default_ttl.has_value());
    EXPECT_FALSE(cfg.reap_interval.has_value());

    cacheforge::CacheStatsSnapshot snap;
    EXPECT_DOUBLE_EQ(snap.hit_rate(), 0.0);

    snap.hits = 3;
    snap.misses = 1;
    EXPECT_DOUBLE_EQ(snap.hit_rate(), 0.75);
}

TEST(FoundationSmokeTest, KeyValueStoreCrudAndMoveOnly) {
    cacheforge::KeyValueStore<std::string, std::unique_ptr<int>> store;
    EXPECT_TRUE(store.empty());
    EXPECT_EQ(store.size(), 0U);

    EXPECT_TRUE(store.upsert("a", {std::make_unique<int>(42), std::nullopt, 4}));
    EXPECT_EQ(store.size(), 1U);
    EXPECT_TRUE(store.contains("a"));

    auto* entry = store.find("a");
    ASSERT_NE(entry, nullptr);
    EXPECT_EQ(*entry->value, 42);
    EXPECT_EQ(entry->weight, 4U);

    // Overwrite existing key returns false
    EXPECT_FALSE(store.upsert("a", {std::make_unique<int>(99), std::nullopt, 8}));
    EXPECT_EQ(store.size(), 1U);
    EXPECT_EQ(*store.find("a")->value, 99);

    EXPECT_TRUE(store.erase("a"));
    EXPECT_FALSE(store.erase("a"));
    EXPECT_EQ(store.find("a"), nullptr);
    EXPECT_TRUE(store.empty());
}

TEST(FoundationSmokeTest, KeyValueStoreForEachExpired) {
    cacheforge::KeyValueStore<int, std::string> store;
    const auto t0 = cacheforge::TimePoint{};
    const auto t1 = t0 + std::chrono::seconds(10);
    const auto t2 = t0 + std::chrono::seconds(20);

    store.upsert(1, {"expired", t1, 1});
    store.upsert(2, {"valid", t2, 1});
    store.upsert(3, {"no_ttl", std::nullopt, 1});

    int expired_count = 0;
    store.for_each_expired(t1, [&](int key, const auto& entry) {
        EXPECT_EQ(key, 1);
        EXPECT_EQ(entry.value, "expired");
        ++expired_count;
    });
    EXPECT_EQ(expired_count, 1);

    store.clear();
    EXPECT_TRUE(store.empty());
}

}  // namespace
