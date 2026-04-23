#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <functional>

struct BlockInfo {
    uint32_t             block_index;
    uint32_t             total_blocks;
    uint32_t             block_size;   // actual size of this block
    std::vector<uint8_t> data;
    std::string          block_md5;   // hex MD5 of data
};

struct FileHashInfo {
    std::string file_md5;     // hex MD5 of entire file
    uint64_t    file_size;
    uint32_t    total_blocks;
    uint32_t    chunk_size;   // target block size in bytes
};

static constexpr uint32_t DEFAULT_BLOCK_SIZE = 2 * 1024 * 1024; // 2 MB

// Compute hex MD5 of a byte buffer using OpenSSL
std::string compute_md5(const uint8_t* data, size_t len);
std::string compute_md5_file(const std::string& path);

// Split a file into blocks.
// Calls callback(block_info) for each block in order.
// Returns FileHashInfo.
FileHashInfo split_file(const std::string& path,
                        uint32_t chunk_size,
                        std::function<void(BlockInfo&&)> callback);
