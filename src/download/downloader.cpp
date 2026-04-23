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
#ifdef _WIN32
#include <windows.h>
static std::wstring utf8_to_wide_d(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(n - 1, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    return w;
}
#endif

namespace fs = std::filesystem;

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

    ImapConn conn = make_conn(account);
    std::string file_md5 = blocks[0].file_md5;

    // blocks are already sorted by block_index ASC from get_blocks()
    std::vector<std::vector<uint8_t>> block_data(total);

    for (size_t seq = 0; seq < blocks.size(); ++seq) {
        const auto& rec = blocks[seq];
        if (progress_cb) progress_cb({static_cast<uint32_t>(seq + 1), total});

        auto raw = imap_fetch_message(conn, opts.mail_folder, rec.mail_uid, retry);
        std::string raw_str(raw.begin(), raw.end());
        auto data = extract_attachment(raw_str);

        if (data.empty()) {
            throw std::runtime_error(
                "Empty attachment in UID " + std::to_string(rec.mail_uid));
        }

        block_data[seq] = std::move(data);
    }

    // Ensure output directory exists
#ifdef _WIN32
    fs::create_directories(fs::path(utf8_to_wide_d(opts.output_path)).parent_path());
#else
    fs::create_directories(fs::path(opts.output_path).parent_path());
#endif

    merge_blocks(block_data, opts.output_path, file_md5);
}
