#include "syncer.h"
#include "../imap/client.h"
#include "../imap/uid_ops.h"
#include "../imap/fetch.h"
#include "../mime/parser.h"
#include "../store/db.h"
#include "../store/block_store.h"
#include "../store/sync_state.h"
#include <chrono>
#include <ctime>
#include <algorithm>
#include <iostream>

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

SyncResult sync_folder(const AccountConfig& account,
                       const std::string& mail_folder,
                       const RetryConfig& retry,
                       const std::string& db_path) {
    auto db = open_db(db_path);
    BlockStore      block_store(db);
    SyncStateStore  sync_store(db);

    SyncState state = sync_store.get(mail_folder);
    uint32_t  last_uid = state.last_uid;

    ImapConn conn = make_conn(account);

    // Get all UIDs from server
    auto all_uids = imap_list_uids(conn, mail_folder, retry);

    // Filter to only UIDs > last_uid (new since last sync)
    std::vector<uint32_t> new_uids;
    for (auto uid : all_uids) {
        if (uid > last_uid) new_uids.push_back(uid);
    }

    SyncResult result;
    result.total_blocks = static_cast<uint32_t>(all_uids.size());
    result.new_blocks   = 0;

    uint32_t max_uid = last_uid;

    for (uint32_t uid : new_uids) {
        try {
            std::string body_text = imap_fetch_body_text(conn, mail_folder, uid, retry);
            EmailBodyMeta meta    = parse_email_metadata(body_text);

            BlockRecord rec;
            rec.mail_folder  = mail_folder;
            rec.local_path   = meta.local_path;
            rec.filename     = meta.filename;
            rec.file_md5     = meta.file_md5;
            rec.block_md5    = meta.block_md5;
            rec.file_size    = meta.file_size;
            rec.block_size   = meta.block_size;
            rec.block_index  = meta.block_index;
            rec.total_blocks = meta.total_blocks;
            rec.mail_uid     = uid;
            rec.create_time  = meta.create_time;
            rec.owner        = meta.owner;
            rec.content_type = meta.content_type;

            block_store.upsert(rec);
            ++result.new_blocks;
        } catch (const std::exception& e) {
            std::cerr << "Warning: skipping UID " << uid << ": " << e.what() << "\n";
        }

        if (uid > max_uid) max_uid = uid;
    }

    // Update sync state
    state.mail_folder = mail_folder;
    state.last_uid    = max_uid;
    state.synced_at   = now_iso8601();
    sync_store.set(state);

    return result;
}
