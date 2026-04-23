#include "uploader.h"
#include "../imap/client.h"
#include "../imap/append.h"
#include "../imap/folder.h"
#include "../mime/builder.h"
#include "../fs/splitter.h"
#include "../store/db.h"
#include "../store/block_store.h"
#include "../crypto/crypto.h"
#include <filesystem>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <ctime>

namespace fs = std::filesystem;

static std::string now_iso8601() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    struct tm tm_utc{};
#ifdef _WIN32
    gmtime_s(&tm_utc, &t);
#else
    gmtime_r(&t, &tm_utc);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm_utc);
    return buf;
}

static std::string url_encode_filename(const std::string& name) {
    std::ostringstream ss;
    for (unsigned char c : name) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            ss << static_cast<char>(c);
        } else {
            ss << '%' << std::uppercase << std::hex << std::setw(2)
               << std::setfill('0') << static_cast<int>(c);
        }
    }
    return ss.str();
}

void upload_file(const AccountConfig& account,
                 const UploadOptions& opts,
                 const RetryConfig& retry,
                 const std::string& db_path,
                 std::function<void(const UploadProgress&)> progress_cb) {
    auto db    = open_db(db_path);
    BlockStore store(db);
    ImapConn   conn = make_conn(account);

    // Ensure folder exists on server
    imap_create_folder(conn, opts.mail_folder, retry);

    uint32_t chunk_size = opts.chunk_size ? opts.chunk_size : DEFAULT_BLOCK_SIZE;

    std::string create_time = now_iso8601();
    std::string local_path  = opts.file_path;
#ifdef _WIN32
    std::string filename    = fs::u8path(local_path).filename().u8string();
#else
    std::string filename    = fs::path(local_path).filename().string();
#endif

    // First pass: compute file hash and determine total blocks
    FileHashInfo fhi = split_file(
        opts.file_path,
        chunk_size,
        [](BlockInfo&&) {} // discard in first pass (we redo below)
    );
    // But we can't do two passes easily for large files efficiently.
    // Instead, compute file_md5 upfront then do single streaming pass.
    std::string file_md5 = fhi.file_md5;
    uint32_t total_blocks = fhi.total_blocks;

    // Determine encryption mode from folder name
    bool encrypted = is_encrypted_folder(opts.mail_folder);
    std::string stored_filename  = encrypted ? xor_encrypt(filename)   : filename;
    std::string stored_localpath = encrypted ? xor_encrypt(local_path) : local_path;
    std::string content_type_str = encrypted ? "encrypted" : "plain";

    // Second pass: upload each block
    split_file(opts.file_path, chunk_size, [&](BlockInfo&& block) {
        // Skip if already in DB (resume upload) — use stored (possibly encrypted) path
        auto existing = store.get_blocks(opts.mail_folder, stored_localpath);
        for (const auto& r : existing) {
            if (r.block_index == block.block_index &&
                r.block_md5 == block.block_md5) {
                if (progress_cb) {
                    progress_cb({block.block_index, total_blocks, r.mail_uid});
                }
                return;
            }
        }

        // Build subject: use stored (possibly encrypted) filename, no URL-encoding needed
        // for encrypted hex strings; plain mode still URL-encodes for non-ASCII filenames.
        std::string subject_name = encrypted ? stored_filename
                                             : url_encode_filename(filename);
        std::string subject = subject_name + "/" + content_type_str + "/" +
            std::to_string(block.block_index) + "-" +
            std::to_string(total_blocks);

        std::ostringstream meta;
        meta << "subject:" << subject << "\n";
        meta << "filemd5:" << file_md5 << "\n";
        meta << "blockmd5:" << block.block_md5 << "\n";
        meta << "filesize:" << fhi.file_size << "\n";
        meta << "blocksize:" << block.block_size << "\n";
        meta << "createtime:" << create_time << "\n";
        meta << "owner:" << opts.owner << "\n";
        meta << "localpath:" << stored_localpath << "\n";
        meta << "mailfolder:" << opts.mail_folder << "\n";

        MimeParams mp;
        mp.subject       = subject;
        mp.metadata_body = meta.str();
        mp.filename      = stored_filename;   // attachment name is obfuscated in encrypted mode
        mp.block_data    = std::move(block.data);
        mp.from_addr     = "mailfs@localhost";
        mp.to_addr       = "mailfs@localhost";

        auto raw = build_mime_message(mp);
        uint32_t uid = imap_append_message(conn, opts.mail_folder, raw, retry);

        // Record in DB using stored (possibly encrypted) values
        BlockRecord rec;
        rec.mail_folder  = opts.mail_folder;
        rec.local_path   = stored_localpath;
        rec.filename     = stored_filename;
        rec.file_md5     = file_md5;
        rec.block_md5    = block.block_md5;
        rec.file_size    = fhi.file_size;
        rec.block_size   = block.block_size;
        rec.block_index  = block.block_index;
        rec.total_blocks = total_blocks;
        rec.mail_uid     = uid;
        rec.create_time  = create_time;
        rec.owner        = opts.owner;
        rec.content_type = content_type_str;
        store.upsert(rec);

        if (progress_cb) {
            progress_cb({block.block_index, total_blocks, uid});
        }
    });
}
