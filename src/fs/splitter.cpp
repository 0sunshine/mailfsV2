#include "splitter.h"
#include "../crypto/crypto.h"
#include <fstream>
#include <filesystem>
#include <stdexcept>

// On Windows with MinGW, std::ifstream doesn't accept wstring.
// Use filesystem::path constructed from UTF-8 u8path instead.
static inline std::filesystem::path to_fspath(const std::string& utf8) {
#if defined(_WIN32)
    return std::filesystem::u8path(utf8);
#else
    return utf8;
#endif
}

std::string compute_md5(const uint8_t* data, size_t len) {
    return md5_hex(data, len);
}

std::string compute_md5_file(const std::string& path) {
    std::ifstream f(to_fspath(path), std::ios::binary);
    if (!f) throw std::runtime_error("Cannot open file: " + path);

    crypto_detail::MD5Context ctx;
    crypto_detail::md5_init(ctx);

    char buf[65536];
    while (f.read(buf, sizeof(buf)) || f.gcount() > 0) {
        crypto_detail::md5_update(ctx, reinterpret_cast<const uint8_t*>(buf),
                                  static_cast<size_t>(f.gcount()));
    }
    uint8_t digest[16];
    crypto_detail::md5_final(ctx, digest);

    std::ostringstream ss;
    for (int i = 0; i < 16; ++i)
        ss << std::hex << std::setfill('0') << std::setw(2) << (int)digest[i];
    return ss.str();
}

FileHashInfo split_file(const std::string& path,
                        uint32_t chunk_size,
                        std::function<void(BlockInfo&&)> callback) {
    std::ifstream f(to_fspath(path), std::ios::binary | std::ios::ate);
    if (!f) throw std::runtime_error("Cannot open file: " + path);

    uint64_t file_size = static_cast<uint64_t>(f.tellg());
    f.seekg(0);

    if (chunk_size == 0) chunk_size = DEFAULT_BLOCK_SIZE;
    uint32_t total_blocks = static_cast<uint32_t>(
        (file_size + chunk_size - 1) / chunk_size);
    if (total_blocks == 0) total_blocks = 1;

    std::string file_md5 = compute_md5_file(path);
    f.seekg(0);

    for (uint32_t i = 0; i < total_blocks; ++i) {
        uint64_t offset = static_cast<uint64_t>(i) * chunk_size;
        uint32_t this_size = (i + 1 < total_blocks)
            ? chunk_size
            : static_cast<uint32_t>(file_size - offset);

        BlockInfo block;
        block.block_index  = i + 1;
        block.total_blocks = total_blocks;
        block.block_size   = this_size;
        block.data.resize(this_size);
        f.read(reinterpret_cast<char*>(block.data.data()), this_size);
        if (!f && f.gcount() != static_cast<std::streamsize>(this_size)) {
            throw std::runtime_error("Unexpected EOF reading block " + std::to_string(i));
        }
        block.block_md5 = compute_md5(block.data.data(), block.data.size());
        callback(std::move(block));
    }

    FileHashInfo fhi;
    fhi.file_md5     = file_md5;
    fhi.file_size    = file_size;
    fhi.total_blocks = total_blocks;
    fhi.chunk_size   = chunk_size;
    return fhi;
}
