#pragma once
#include <string>
#include <functional>
#include <cstdint>
#include "../config/config.h"

struct UploadOptions {
    std::string file_path;     // local file to upload
    std::string mail_folder;   // destination IMAP folder
    std::string owner;         // owner tag stored in metadata
    uint32_t    chunk_size{0}; // 0 = DEFAULT_BLOCK_SIZE (2 MB)
};

struct UploadProgress {
    uint32_t block_index;
    uint32_t total_blocks;
    uint32_t mail_uid;        // 0 if server didn't return APPENDUID
};

// Upload a file to the mailbox, chunking it into blocks.
// progress_cb is called after each block is successfully appended.
// Already-uploaded blocks (detected by file_md5 + block_index in DB) are skipped.
void upload_file(const AccountConfig& account,
                 const UploadOptions& opts,
                 const RetryConfig& retry,
                 const std::string& db_path,
                 std::function<void(const UploadProgress&)> progress_cb = {});
