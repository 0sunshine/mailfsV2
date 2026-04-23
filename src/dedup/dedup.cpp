#include "dedup.h"
#include "../store/db.h"
#include "../imap/client.h"
#include "../imap/uid_ops.h"

DedupResult dedup_check(const std::string& folder, const std::string& db_path) {
    auto db = open_db(db_path);
    BlockStore store(db);
    auto groups = store.find_duplicates(folder);

    DedupResult r;
    r.duplicate_groups = static_cast<uint32_t>(groups.size());
    for (const auto& g : groups) {
        r.duplicate_blocks += static_cast<uint32_t>(g.size() - 1);
    }
    return r;
}

DedupResult dedup_clean(const AccountConfig& account,
                        const std::string& folder,
                        const RetryConfig& retry,
                        const std::string& db_path,
                        bool dry_run) {
    auto db = open_db(db_path);
    BlockStore store(db);
    auto groups = store.find_duplicates(folder);

    ImapConn conn = make_conn(account);
    DedupResult r;
    r.duplicate_groups = static_cast<uint32_t>(groups.size());

    for (const auto& group : groups) {
        // group is sorted by create_time ASC, mail_uid ASC — first is kept
        uint32_t kept_uid = group[0].mail_uid;
        for (size_t i = 1; i < group.size(); ++i) {
            uint32_t uid = group[i].mail_uid;
            if (!dry_run) {
                // Redirect all DB records pointing to this UID to the kept UID,
                // so every local_path sharing this block remains accessible.
                store.redirect_uid(folder, uid, kept_uid);
                imap_delete_uid(conn, folder, uid, retry);
            }
            ++r.duplicate_blocks;
        }
    }
    return r;
}
