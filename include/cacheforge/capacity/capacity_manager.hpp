#pragma once

#include <concepts>
#include <cstddef>
#include <string>

namespace cacheforge {

/**
 * @brief Default zero-overhead weight estimator counting each entry as 1.
 */
struct EntryCountEstimator {
    template <typename K, typename V>
    [[nodiscard]] constexpr std::size_t operator()(const K&, const V&) const noexcept {
        return 1;
    }
};

/**
 * @brief Example byte-weight estimator for memory-bounded caches.
 */
struct ByteSizeEstimator {
    template <typename K, typename V>
    [[nodiscard]] constexpr std::size_t operator()(const K& key, const V& value) const noexcept {
        return element_size(key) + element_size(value);
    }

private:
    template <typename T>
    [[nodiscard]] static constexpr std::size_t element_size(const T& item) noexcept {
        if constexpr (requires { item.size(); } && std::same_as<T, std::string>) {
            return sizeof(T) + item.capacity();
        } else {
            return sizeof(T);
        }
    }
};

/**
 * @brief Tracks current cache usage against a configured capacity limit in O(1).
 */
class CapacityManager {
public:
    explicit constexpr CapacityManager(std::size_t max_capacity) noexcept
        : max_capacity_(max_capacity) {}

    /**
     * @brief Returns true if a single item of the given weight can ever fit.
     */
    [[nodiscard]] constexpr bool can_fit(std::size_t weight) const noexcept {
        return weight <= max_capacity_;
    }

    /**
     * @brief Returns true if adding incoming_weight would exceed max_capacity_.
     */
    [[nodiscard]] constexpr bool needs_eviction(std::size_t incoming_weight) const noexcept {
        return incoming_weight > max_capacity_ || current_usage_ > max_capacity_ - incoming_weight;
    }

    /**
     * @brief Accounts for an added entry's weight.
     */
    constexpr void on_add(std::size_t weight) noexcept {
        current_usage_ += weight;
    }

    /**
     * @brief Accounts for a removed entry's weight (saturating at 0).
     */
    constexpr void on_remove(std::size_t weight) noexcept {
        current_usage_ = (weight >= current_usage_) ? 0 : (current_usage_ - weight);
    }

    [[nodiscard]] constexpr std::size_t usage() const noexcept {
        return current_usage_;
    }

    [[nodiscard]] constexpr std::size_t limit() const noexcept {
        return max_capacity_;
    }

    constexpr void clear() noexcept {
        current_usage_ = 0;
    }

private:
    std::size_t max_capacity_;
    std::size_t current_usage_{0};
};

}  // namespace cacheforge
