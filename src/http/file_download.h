#pragma once
#include <string>
#include <cstdint>
#include <functional>
#include "../config/config.h"
#include "../store/block_store.h"

struct RangeRequest {
    bool     has_range{false};
    uint64_t range_start{0};
    uint64_t range_end{0};   // inclusive; 0 = to end
};

// Parse "bytes=N-M" or "bytes=N-" into RangeRequest
RangeRequest parse_range_header(const std::string& header);

// Stream blocks for an HTTP download request.
// write_cb receives chunks of bytes to send to the client.
// Returns the HTTP status (200 or 206).
int stream_download(const AccountConfig& account,
                    BlockStore& store,
                    const std::string& folder,
                    const std::string& local_path,
                    const RangeRequest& range,
                    const RetryConfig& retry,
                    std::function<bool(const char*, size_t)> write_cb,
                    uint64_t& out_content_length,
                    uint64_t& out_total_size);
