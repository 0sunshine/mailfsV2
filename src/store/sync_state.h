#pragma once
#include <string>
#include <memory>
#include <SQLiteCpp/SQLiteCpp.h>

struct SyncState {
    std::string mail_folder;
    uint32_t    last_uid{0};
    std::string synced_at;  // ISO 8601
};

class SyncStateStore {
public:
    explicit SyncStateStore(std::shared_ptr<SQLite::Database> db);

    SyncState get(const std::string& folder);
    void      set(const SyncState& state);

private:
    std::shared_ptr<SQLite::Database> db_;
};
