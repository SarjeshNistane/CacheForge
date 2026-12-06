#include "cacheforge/cache.hpp"

#include <chrono>
#include <cstddef>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <variant>

namespace {

using LRUType = cacheforge::LRUCache<std::string, std::string>;
using LFUType = cacheforge::LFUCache<std::string, std::string>;
using CacheVariant = std::variant<std::unique_ptr<LRUType>, std::unique_ptr<LFUType>>;

cacheforge::CacheConfig make_config(std::size_t capacity = 16) {
    return cacheforge::CacheConfig{
        .capacity = capacity,
        .num_shards = 4,
        .default_ttl = std::nullopt,
        .reap_interval = std::chrono::milliseconds(500),
    };
}

void print_help() {
    std::cout << "Commands:\n"
              << "  put <k> <v> [ttl_ms]  Insert or update key with optional TTL in ms\n"
              << "  get <k>               Lookup key\n"
              << "  erase <k>             Remove key\n"
              << "  stats                 Show hits, misses, evictions, expirations, size, hit_rate\n"
              << "  mode lru|lfu          Switch eviction policy (creates a fresh cache)\n"
              << "  help                  Show this message\n"
              << "  quit                  Exit demo\n";
}

}  // namespace

int main() {
    CacheVariant cache = std::make_unique<LRUType>(make_config());
    std::string mode_name = "lru";

    std::cout << "CacheForge Interactive CLI Demo (mode=lru, capacity=16, shards=4)\n";
    print_help();

    std::string line;
    while (std::cout << "\ncacheforge(" << mode_name << ")> " && std::getline(std::cin, line)) {
        std::istringstream iss(line);
        std::string cmd;
        if (!(iss >> cmd)) {
            continue;
        }

        if (cmd == "quit" || cmd == "exit") {
            break;
        }
        if (cmd == "help") {
            print_help();
            continue;
        }
        if (cmd == "mode") {
            std::string next_mode;
            if (!(iss >> next_mode) || (next_mode != "lru" && next_mode != "lfu")) {
                std::cout << "Usage: mode lru|lfu\n";
                continue;
            }
            if (next_mode == "lru") {
                cache = std::make_unique<LRUType>(make_config());
            } else {
                cache = std::make_unique<LFUType>(make_config());
            }
            mode_name = next_mode;
            std::cout << "Switched to " << mode_name << " mode.\n";
            continue;
        }
        if (cmd == "put") {
            std::string key;
            std::string value;
            if (!(iss >> key >> value)) {
                std::cout << "Usage: put <k> <v> [ttl_ms]\n";
                continue;
            }
            std::optional<cacheforge::Duration> ttl;
            long long ttl_ms = 0;
            if (iss >> ttl_ms) {
                ttl = std::chrono::milliseconds(ttl_ms);
            }
            const bool ok = std::visit(
                [&](auto& c) { return c->put(std::move(key), std::move(value), ttl); },
                cache);
            std::cout << (ok ? "OK" : "REJECTED (exceeds shard capacity)") << "\n";
            continue;
        }
        if (cmd == "get") {
            std::string key;
            if (!(iss >> key)) {
                std::cout << "Usage: get <k>\n";
                continue;
            }
            const auto val = std::visit([&](auto& c) { return c->get(key); }, cache);
            if (val.has_value()) {
                std::cout << *val << "\n";
            } else {
                std::cout << "(nil)\n";
            }
            continue;
        }
        if (cmd == "erase") {
            std::string key;
            if (!(iss >> key)) {
                std::cout << "Usage: erase <k>\n";
                continue;
            }
            const bool removed = std::visit([&](auto& c) { return c->erase(key); }, cache);
            std::cout << (removed ? "ERASED" : "NOT FOUND") << "\n";
            continue;
        }
        if (cmd == "stats") {
            const auto s = std::visit([](const auto& c) { return c->stats(); }, cache);
            std::cout << "hits=" << s.hits
                      << " misses=" << s.misses
                      << " evictions=" << s.evictions
                      << " expirations=" << s.expirations
                      << " size=" << s.current_size
                      << " hit_rate=" << (s.hit_rate() * 100.0) << "%\n";
            continue;
        }

        std::cout << "Unknown command '" << cmd << "'. Type 'help' for commands.\n";
    }

    return 0;
}
