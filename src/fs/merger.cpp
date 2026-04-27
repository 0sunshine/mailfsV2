#include "merger.h"
#include "splitter.h"
#include "../crypto/crypto.h"
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <iomanip>
#include <sstream>

static inline std::filesystem::path to_fspath(const std::string& utf8) {
#if defined(_WIN32)
    return std::filesystem::u8path(utf8);
#else
    return utf8;
#endif
}

void merge_blocks(const std::vector<std::vector<uint8_t>>& blocks,
                  const std::string& output_path,
                  const std::string& expected_file_md5) {
    std::ofstream out(to_fspath(output_path), std::ios::binary | std::ios::trunc);
    if (!out) throw std::runtime_error("Cannot write output file: " + output_path);

    crypto_detail::MD5Context ctx;
    crypto_detail::md5_init(ctx);

    for (const auto& block : blocks) {
        out.write(reinterpret_cast<const char*>(block.data()), block.size());
        crypto_detail::md5_update(ctx, block.data(), block.size());
    }
    out.close();

    uint8_t digest[16];
    crypto_detail::md5_final(ctx, digest);

    std::ostringstream ss;
    for (int i = 0; i < 16; ++i)
        ss << std::hex << std::setfill('0') << std::setw(2) << static_cast<int>(digest[i]);
    std::string actual_md5 = ss.str();

    if (actual_md5 != expected_file_md5) {
        throw std::runtime_error(
            "MD5 mismatch: expected " + expected_file_md5 + " got " + actual_md5);
    }
}
