#pragma once

#include <chrono>
#include <optional>

namespace cacheforge {

/**
 * @brief Stateless/lightweight TTL policy parameterized by Clock.
 *
 * Parameterizing on Clock allows injecting a deterministic FakeClock in unit
 * tests so expiration tests run in 0 ms without flaky sleeps.
 */
template <typename Clock = std::chrono::steady_clock>
class TTLPolicy {
public:
    using ClockType = Clock;
    using Duration = typename Clock::duration;
    using TimePoint = typename Clock::time_point;

    /**
     * @brief Computes an absolute expiration timestamp from an optional per-entry
     *        TTL and an optional default TTL.
     *
     * @param entry_ttl   Per-entry TTL override, if provided.
     * @param default_ttl Cache-wide default TTL, used if entry_ttl is nullopt.
     * @return std::nullopt if neither TTL is set (entry never expires); otherwise
     *         the computed expiration TimePoint (clamped to TimePoint::max() on
     *         overflow, or Clock::now() for non-positive TTLs).
     */
    [[nodiscard]] static std::optional<TimePoint> compute_expiry(
        std::optional<Duration> entry_ttl,
        std::optional<Duration> default_ttl = std::nullopt) noexcept {
        const auto ttl = entry_ttl.has_value() ? entry_ttl : default_ttl;
        if (!ttl.has_value()) {
            return std::nullopt;
        }

        const auto now = Clock::now();
        if (*ttl <= Duration::zero()) {
            return now;
        }
        if (*ttl > TimePoint::max() - now) {
            return TimePoint::max();
        }
        return now + *ttl;
    }

    /**
     * @brief Checks whether an entry with the given expiration timestamp is expired.
     *
     * @param expires_at Expiration timestamp (nullopt means never expires).
     * @param now        Current time point to compare against (defaults to Clock::now()).
     * @return true if expires_at is set and now >= *expires_at; false otherwise.
     */
    [[nodiscard]] static bool is_expired(
        std::optional<TimePoint> expires_at,
        TimePoint now = Clock::now()) noexcept {
        return expires_at.has_value() && now >= *expires_at;
    }
};

}  // namespace cacheforge
