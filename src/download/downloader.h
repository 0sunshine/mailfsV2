#pragma once
#include <string>
#include <functional>
#include <cstdint>
#include "../config/config.h"

struct DownloadOptions {
    std::string mail_folder;
    std::string local_path;    // key to look up in DB (original upload path)
    std::string output_path;   // where to write the reassembled file
};

struct DownloadProgress {
    uint32_t block_index;
    uint32_t total_blocks;
};

// Download a file from the mailbox by looking up its blocks in the local DB.
// Auto-syncs the folder before downloading.
// Throws on error (missing blocks, MD5 mismatch).
void download_file(const AccountConfig& account,
                   const DownloadOptions& opts,
                   const RetryConfig& retry,
                   const std::string& db_path,
                   std::function<void(const DownloadProgress&)> progress_cb = {});
