#include "sync_state.h"

SyncStateStore::SyncStateStore(std::shared_ptr<SQLite::Database> db) : db_(std::move(db)) {}

SyncState SyncStateStore::get(const std::string& folder) {
    SQLite::Statement stmt(*db_,
        "SELECT last_uid, synced_at FROM sync_state WHERE mail_folder=?");
    stmt.bind(1, folder);
    SyncState s;
    s.mail_folder = folder;
    if (stmt.executeStep()) {
        s.last_uid  = static_cast<uint32_t>(stmt.getColumn(0).getInt());
        s.synced_at = stmt.getColumn(1).getString();
    }
    return s;
}

void SyncStateStore::set(const SyncState& state) {
    SQLite::Statement stmt(*db_,
        "INSERT OR REPLACE INTO sync_state (mail_folder, last_uid, synced_at) "
        "VALUES (?,?,?)");
    stmt.bind(1, state.mail_folder);
    stmt.bind(2, static_cast<int>(state.last_uid));
    stmt.bind(3, state.synced_at);
    stmt.exec();
}
