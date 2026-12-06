#include "cacheforge/cache.hpp"

#include <chrono>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <variant>

#ifdef __EMSCRIPTEN__
#include <emscripten/bind.h>
#endif

namespace {

using LruEngine = cacheforge::LRUCache<std::string, std::string>;
using LfuEngine = cacheforge::LFUCache<std::string, std::string>;

class WasmCacheController {
public:
    WasmCacheController(const std::string& policy, std::size_t capacity) {
        reset(policy, capacity);
    }

    void reset(const std::string& policy, std::size_t capacity) {
        cacheforge::CacheConfig cfg{
            .capacity = capacity == 0 ? 1 : capacity,
            .num_shards = 1,  // Single shard so global LRU/LFU eviction order is exact in the demo.
            .default_ttl = std::nullopt,
            .reap_interval = std::nullopt,
        };
        if (policy == "lfu") {
            engine_ = std::make_unique<LfuEngine>(cfg);
            policy_ = "lfu";
        } else {
            engine_ = std::make_unique<LruEngine>(cfg);
            policy_ = "lru";
        }
    }

    bool put(const std::string& key, const std::string& value, double ttl_ms) {
        std::optional<cacheforge::Duration> ttl;
        if (ttl_ms > 0) {
            ttl = std::chrono::milliseconds(static_cast<long long>(ttl_ms));
        }
        return std::visit([&](auto& cache_ptr) {
            return cache_ptr->put(key, value, ttl);
        }, engine_);
    }

    std::string get(const std::string& key) {
        auto val = std::visit([&](auto& cache_ptr) {
            return cache_ptr->get(key);
        }, engine_);
        return val.has_value() ? *val : "__MISS__";
    }

    bool erase(const std::string& key) {
        return std::visit([&](auto& cache_ptr) {
            return cache_ptr->erase(key);
        }, engine_);
    }

    std::size_t purge_expired() {
        return std::visit([](auto& cache_ptr) {
            return cache_ptr->purge_expired();
        }, engine_);
    }

    void clear() {
        std::visit([](auto& cache_ptr) {
            cache_ptr->clear();
        }, engine_);
    }

    std::string stats_json() const {
        const auto s = std::visit([](const auto& cache_ptr) {
            return cache_ptr->stats();
        }, engine_);
        const auto cap = std::visit([](const auto& cache_ptr) {
            return cache_ptr->capacity();
        }, engine_);
        return "{\"policy\":\"" + policy_ + "\","
               "\"hits\":" + std::to_string(s.hits) + ","
               "\"misses\":" + std::to_string(s.misses) + ","
               "\"evictions\":" + std::to_string(s.evictions) + ","
               "\"expirations\":" + std::to_string(s.expirations) + ","
               "\"size\":" + std::to_string(s.current_size) + ","
               "\"capacity\":" + std::to_string(cap) + ","
               "\"hit_rate\":" + std::to_string(s.hit_rate()) + "}";
    }

private:
    std::string policy_{"lru"};
    std::variant<std::unique_ptr<LruEngine>, std::unique_ptr<LfuEngine>> engine_;
};

}  // namespace

#ifdef __EMSCRIPTEN__
EMSCRIPTEN_BINDINGS(cacheforge_wasm) {
    emscripten::class_<WasmCacheController>("CacheForgeWasm")
        .constructor<std::string, std::size_t>()
        .function("reset", &WasmCacheController::reset)
        .function("put", &WasmCacheController::put)
        .function("get", &WasmCacheController::get)
        .function("erase", &WasmCacheController::erase)
        .function("purgeExpired", &WasmCacheController::purge_expired)
        .function("clear", &WasmCacheController::clear)
        .function("statsJson", &WasmCacheController::stats_json);
}
#endif
