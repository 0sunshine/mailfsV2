#pragma once
#include <functional>
#include <stdexcept>
#include <string>
#include <algorithm>
#include "../config/config.h"
#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#else
#  include <time.h>
#endif

// Exception thrown when all retry attempts are exhausted
struct RetryExhausted : std::runtime_error {
    explicit RetryExhausted(const std::string& msg) : std::runtime_error(msg) {}
};

// Wraps a callable with exponential-backoff retry.
// fn should throw std::runtime_error on retryable errors; on non-retryable
// errors it should throw a different exception type (e.g. std::invalid_argument)
// which will propagate immediately without retrying.
template<typename Fn>
auto with_retry(const RetryConfig& cfg, const std::string& op_name, Fn fn)
    -> decltype(fn())
{
    double interval = cfg.initial_interval_seconds;
    int attempt = 0;
    while (true) {
        try {
            return fn();
        } catch (const RetryExhausted&) {
            throw;
        } catch (const std::runtime_error& e) {
            ++attempt;
            if (attempt >= cfg.max_attempts) {
                throw RetryExhausted(
                    op_name + " failed after " + std::to_string(attempt) +
                    " attempts: " + e.what()
                );
            }
            // Sleep interval seconds
#ifdef _WIN32
            Sleep(static_cast<DWORD>(interval * 1000));
#else
            struct timespec ts{
                static_cast<time_t>(interval),
                static_cast<long>((interval - static_cast<long>(interval)) * 1e9)
            };
            nanosleep(&ts, nullptr);
#endif
            interval = std::min(interval * cfg.multiplier, cfg.max_interval_seconds);
        }
    }
}
