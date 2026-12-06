#pragma once

#include "cacheforge/concepts.hpp"
#include "cacheforge/types.hpp"

#include <concepts>
#include <cstddef>
#include <optional>
#include <unordered_map>
#include <utility>

namespace cacheforge {

/// Stored cache entry holding the value, optional expiration timestamp, and weight.
template <MovableValue V, typename TimePointT = TimePoint>
struct CacheEntry {
    V value;
    std::optional<TimePointT> expires_at{std::nullopt};
    std::size_t weight{1};
};

/// Generic hash-map-backed key-value store with O(1) average lookup, upsert, and erase.
template <HashableKey K, MovableValue V, typename TimePointT = TimePoint>
class KeyValueStore {
public:
    using Entry = CacheEntry<V, TimePointT>;

    KeyValueStore() = default;

    [[nodiscard]] Entry* find(const K& key) {
        auto it = entries_.find(key);
        return it == entries_.end() ? nullptr : &it->second;
    }

    [[nodiscard]] const Entry* find(const K& key) const {
        auto it = entries_.find(key);
        return it == entries_.end() ? nullptr : &it->second;
    }

    /// Inserts or overwrites an entry. Returns true if a new key was inserted, false if updated.
    bool upsert(K key, Entry entry) {
        auto [it, inserted] = entries_.insert_or_assign(std::move(key), std::move(entry));
        (void)it;
        return inserted;
    }

    /// Erases an entry by key. Returns true if the key was present and removed.
    bool erase(const K& key) {
        return entries_.erase(key) > 0;
    }

    [[nodiscard]] bool contains(const K& key) const {
        return entries_.contains(key);
    }

    void clear() noexcept {
        entries_.clear();
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return entries_.size();
    }

    [[nodiscard]] bool empty() const noexcept {
        return entries_.empty();
    }

    /// Iterates over all entries whose expires_at is set and <= now.
    template <typename Callback>
    void for_each_expired(const TimePointT& now, Callback&& cb) const {
        for (const auto& [key, entry] : entries_) {
            if (entry.expires_at.has_value() && *entry.expires_at <= now) {
                if constexpr (std::invocable<Callback&, const K&, const Entry&>) {
                    cb(key, entry);
                } else {
                    cb(key);
                }
            }
        }
    }

private:
    std::unordered_map<K, Entry> entries_;
};

}  // namespace cacheforge
