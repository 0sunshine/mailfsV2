#include "downloader.h"
#include "../imap/client.h"
#include "../imap/fetch.h"
#include "../mime/parser.h"
#include "../fs/merger.h"
#include "../store/db.h"
#include "../store/block_store.h"
#include "../sync/syncer.h"
#include <stdexcept>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

// Cross-platform UTF-8 path helper (MinGW doesn't support wstring ifstream)
static inline fs::path to_fspath(const std::string& utf8) {
#if defined(_WIN32)
    return fs::u8path(utf8);
#else
    return utf8;
#endif
}

// Per-block cache directory: "<output>.parts/"
static std::string parts_dir(const std::string& output_path) {
    return output_path + ".parts";
}

static bool read_cached_block(const std::string& cache_dir, size_t seq,
                               uint32_t expected_size,
                               std::vector<uint8_t>& out) {
    auto p = to_fspath(cache_dir + "/" + std::to_string(seq) + ".bin");
    std::ifstream f(p, std::ios::binary | std::ios::ate);
    if (!f) return false;
    auto sz = f.tellg();
    if (sz != static_cast<std::streamsize>(expected_size)) return false;
    out.resize(static_cast<size_t>(sz));
    f.seekg(0);
    f.read(reinterpret_cast<char*>(out.data()), sz);
    return static_cast<size_t>(f.gcount()) == static_cast<size_t>(sz);
}

static void write_cached_block(const std::string& cache_dir, size_t seq,
                                const std::vector<uint8_t>& data) {
    auto p = to_fspath(cache_dir + "/" + std::to_string(seq) + ".bin");
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    f.write(reinterpret_cast<const char*>(data.data()), data.size());
}

void download_file(const AccountConfig& account,
                   const DownloadOptions& opts,
                   const RetryConfig& retry,
                   const std::string& db_path,
                   std::function<void(const DownloadProgress&)> progress_cb) {
    // Auto-sync before download
    sync_folder(account, opts.mail_folder, retry, db_path);

    auto db = open_db(db_path);
    BlockStore store(db);

    auto blocks = store.get_blocks(opts.mail_folder, opts.local_path);
    if (blocks.empty()) {
        throw std::runtime_error(
            "File not found in index: " + opts.local_path +
            " in folder " + opts.mail_folder);
    }

    uint32_t total = blocks[0].total_blocks;
    if (blocks.size() != total) {
        throw std::runtime_error(
            "Incomplete file: have " + std::to_string(blocks.size()) +
            " of " + std::to_string(total) + " blocks");
    }

    std::string file_md5 = blocks[0].file_md5;
    std::string cache    = parts_dir(opts.output_path);

    fs::create_directories(to_fspath(opts.output_path).parent_path());
    fs::create_directories(to_fspath(cache));

    ImapConn conn = make_conn(account);

    std::vector<std::vector<uint8_t>> block_data(total);

    for (size_t seq = 0; seq < blocks.size(); ++seq) {
        const auto& rec = blocks[seq];
        if (progress_cb) progress_cb({static_cast<uint32_t>(seq + 1), total});

        if (read_cached_block(cache, seq, rec.block_size, block_data[seq])) {
            continue;
        }

        auto raw = imap_fetch_message(conn, opts.mail_folder, rec.mail_uid, retry);
        std::string raw_str(raw.begin(), raw.end());
        auto data = extract_attachment(raw_str);

        if (data.empty()) {
            throw std::runtime_error(
                "Empty attachment in UID " + std::to_string(rec.mail_uid));
        }

        write_cached_block(cache, seq, data);
        block_data[seq] = std::move(data);
    }

    merge_blocks(block_data, opts.output_path, file_md5);
    fs::remove_all(to_fspath(cache));
}
