#include <gtest/gtest.h>

#include <string>

#include "cacheforge/policy/lfu_policy.hpp"
#include "cacheforge/policy/lru_policy.hpp"

namespace cacheforge::testing {

TEST(LRUPolicyTest, EmptyPolicyHasNoEvictCandidate) {
    LRUPolicy<int> policy;
    EXPECT_TRUE(policy.empty());
    EXPECT_EQ(policy.size(), 0u);
    EXPECT_EQ(policy.evict_candidate(), std::nullopt);
}

TEST(LRUPolicyTest, EvictsLeastRecentlyInsertedWhenNoAccesses) {
    LRUPolicy<int> policy;
    policy.on_insert(1);
    policy.on_insert(2);
    policy.on_insert(3);

    EXPECT_EQ(policy.size(), 3u);
    EXPECT_EQ(policy.evict_candidate(), 1);

    policy.on_erase(1);
    EXPECT_EQ(policy.evict_candidate(), 2);

    policy.on_erase(2);
    EXPECT_EQ(policy.evict_candidate(), 3);

    policy.on_erase(3);
    EXPECT_TRUE(policy.empty());
    EXPECT_EQ(policy.evict_candidate(), std::nullopt);
}

TEST(LRUPolicyTest, OnAccessPromotesToMRU) {
    LRUPolicy<int> policy;
    policy.on_insert(1);
    policy.on_insert(2);
    policy.on_insert(3);

    // Access 1 -> order becomes [1, 3, 2] (MRU -> LRU)
    policy.on_access(1);
    EXPECT_EQ(policy.evict_candidate(), 2);

    // Access 2 -> order becomes [2, 1, 3]
    policy.on_access(2);
    EXPECT_EQ(policy.evict_candidate(), 3);

    // Access 2 again (already MRU) -> order stays [2, 1, 3]
    policy.on_access(2);
    EXPECT_EQ(policy.evict_candidate(), 3);
}

TEST(LRUPolicyTest, ReinsertExistingKeyPromotesWithoutDuplicating) {
    LRUPolicy<std::string> policy;
    policy.on_insert("a");
    policy.on_insert("b");
    policy.on_insert("a");

    EXPECT_EQ(policy.size(), 2u);
    EXPECT_EQ(policy.evict_candidate(), "b");
}

TEST(LRUPolicyTest, MissingKeyAccessAndEraseAreNoOps) {
    LRUPolicy<int> policy;
    policy.on_insert(10);
    policy.on_access(99);
    policy.on_erase(99);

    EXPECT_EQ(policy.size(), 1u);
    EXPECT_TRUE(policy.contains(10));
    EXPECT_EQ(policy.evict_candidate(), 10);
}

TEST(LRUPolicyTest, ClearResetsState) {
    LRUPolicy<int> policy;
    policy.on_insert(1);
    policy.on_insert(2);
    policy.clear();

    EXPECT_TRUE(policy.empty());
    EXPECT_EQ(policy.size(), 0u);
    EXPECT_EQ(policy.evict_candidate(), std::nullopt);
}

TEST(LFUPolicyTest, EmptyPolicyHasNoEvictCandidate) {
    LFUPolicy<int> policy;
    EXPECT_TRUE(policy.empty());
    EXPECT_EQ(policy.size(), 0u);
    EXPECT_EQ(policy.min_frequency(), 0u);
    EXPECT_EQ(policy.evict_candidate(), std::nullopt);
}

TEST(LFUPolicyTest, EvictsLeastFrequentlyUsedKey) {
    LFUPolicy<int> policy;
    policy.on_insert(1);
    policy.on_insert(2);
    policy.on_insert(3);

    // Promote 1 (freq 3) and 2 (freq 2); 3 stays at freq 1.
    policy.on_access(1);
    policy.on_access(1);
    policy.on_access(2);

    EXPECT_EQ(policy.min_frequency(), 1u);
    EXPECT_EQ(policy.evict_candidate(), 3);
}

TEST(LFUPolicyTest, TieBreaksByLRUWithinSameFrequencyBucket) {
    LFUPolicy<int> policy;
    policy.on_insert(1);
    policy.on_insert(2);
    policy.on_insert(3);

    // All have freq 1; LRU order is 1 (oldest), 2, 3 (newest).
    EXPECT_EQ(policy.evict_candidate(), 1);

    // Access all once -> all move to freq 2 in order: 1, then 2, then 3.
    // So in freq=2 bucket: front=3 (MRU), middle=2, back=1 (LRU).
    policy.on_access(1);
    policy.on_access(2);
    policy.on_access(3);

    EXPECT_EQ(policy.min_frequency(), 2u);
    EXPECT_EQ(policy.evict_candidate(), 1);

    // Access 1 again -> 1 moves to freq 3; freq 2 now has [3, 2] -> LRU is 2.
    policy.on_access(1);
    EXPECT_EQ(policy.min_frequency(), 2u);
    EXPECT_EQ(policy.evict_candidate(), 2);
}

TEST(LFUPolicyTest, NewInsertResetsMinFrequencyToOne) {
    LFUPolicy<std::string> policy;
    policy.on_insert("hot");
    policy.on_access("hot");
    policy.on_access("hot");
    EXPECT_EQ(policy.min_frequency(), 3u);

    policy.on_insert("cold");
    EXPECT_EQ(policy.min_frequency(), 1u);
    EXPECT_EQ(policy.evict_candidate(), "cold");
}

TEST(LFUPolicyTest, ReinsertExistingKeyIncrementsFrequency) {
    LFUPolicy<int> policy;
    policy.on_insert(1);
    policy.on_insert(2);
    policy.on_insert(1);  // Promotes 1 to freq 2.

    EXPECT_EQ(policy.size(), 2u);
    EXPECT_EQ(policy.min_frequency(), 1u);
    EXPECT_EQ(policy.evict_candidate(), 2);
}

TEST(LFUPolicyTest, EraseLastMinFreqKeyAdvancesMinFreqToNextBucket) {
    LFUPolicy<int> policy;
    policy.on_insert(1);
    policy.on_insert(2);
    policy.on_access(2);
    policy.on_access(2);  // key 2 has freq 3; key 1 has freq 1.

    EXPECT_EQ(policy.min_frequency(), 1u);
    policy.on_erase(1);  // Only key at min_freq_=1 is erased.

    EXPECT_EQ(policy.size(), 1u);
    EXPECT_EQ(policy.min_frequency(), 3u);
    EXPECT_EQ(policy.evict_candidate(), 2);

    policy.on_erase(2);
    EXPECT_TRUE(policy.empty());
    EXPECT_EQ(policy.min_frequency(), 0u);
    EXPECT_EQ(policy.evict_candidate(), std::nullopt);
}

TEST(LFUPolicyTest, MissingKeyAccessAndEraseAreNoOps) {
    LFUPolicy<int> policy;
    policy.on_insert(42);
    policy.on_access(999);
    policy.on_erase(999);

    EXPECT_EQ(policy.size(), 1u);
    EXPECT_EQ(policy.min_frequency(), 1u);
    EXPECT_EQ(policy.evict_candidate(), 42);
}

TEST(LFUPolicyTest, ClearResetsState) {
    LFUPolicy<int> policy;
    policy.on_insert(1);
    policy.on_access(1);
    policy.clear();

    EXPECT_TRUE(policy.empty());
    EXPECT_EQ(policy.size(), 0u);
    EXPECT_EQ(policy.min_frequency(), 0u);
    EXPECT_EQ(policy.evict_candidate(), std::nullopt);
}

}  // namespace cacheforge::testing
