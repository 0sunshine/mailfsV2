#pragma once
#include <string>
#include <cstdint>
#include "../config/config.h"

struct SyncResult {
    uint32_t new_blocks{0};
    uint32_t total_blocks{0};
};

// Incrementally sync a mailbox folder into the local SQLite index.
// Fetches only UIDs not yet in sync_state.last_uid.
SyncResult sync_folder(const AccountConfig& account,
                       const std::string& mail_folder,
                       const RetryConfig& retry,
                       const std::string& db_path);
