#pragma once

#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#ifndef __EMSCRIPTEN__
#include <stop_token>
#include <thread>
#endif
#include <utility>

namespace cacheforge {

/**
 * @brief RAII background reaper thread using std::jthread, std::stop_token,
 *        and std::condition_variable_any for immediate clean shutdown.
 */
class ReaperThread {
public:
    using Duration = std::chrono::steady_clock::duration;

    /**
     * @brief Constructs and starts the background reaper thread.
     *
     * @param interval Time between consecutive on_tick invocations.
     * @param on_tick  Callback executed on each reaper tick.
     */
    ReaperThread(Duration interval, std::function<void()> on_tick) {
#ifdef __EMSCRIPTEN__
        (void)interval;
        (void)on_tick;
#else
        if (!on_tick) {
            return;
        }
        if (interval <= Duration::zero()) {
            interval = std::chrono::milliseconds(1);
        }

        thread_ = std::jthread([this, interval, cb = std::move(on_tick)](std::stop_token st) {
            std::unique_lock<std::mutex> lock(mutex_);
            while (!st.stop_requested()) {
                if (cv_.wait_for(lock, st, interval, [&st] { return st.stop_requested(); })) {
                    break;
                }
                if (st.stop_requested()) {
                    break;
                }
                lock.unlock();
                cb();
                lock.lock();
            }
        });
#endif
    }

    ~ReaperThread() {
        stop();
    }

    ReaperThread(const ReaperThread&) = delete;
    ReaperThread& operator=(const ReaperThread&) = delete;
    ReaperThread(ReaperThread&&) = delete;
    ReaperThread& operator=(ReaperThread&&) = delete;

    /**
     * @brief Requests the background thread to stop and joins it immediately.
     */
    void stop() noexcept {
#ifndef __EMSCRIPTEN__
        if (thread_.joinable()) {
            thread_.request_stop();
            cv_.notify_all();
            thread_.join();
        }
#endif
    }

    /**
     * @brief Returns true if the reaper thread is currently active/joinable.
     */
    [[nodiscard]] bool running() const noexcept {
#ifdef __EMSCRIPTEN__
        return false;
#else
        return thread_.joinable();
#endif
    }

private:
    std::mutex mutex_;
    std::condition_variable_any cv_;
#ifndef __EMSCRIPTEN__
    std::jthread thread_;
#endif
};

}  // namespace cacheforge
