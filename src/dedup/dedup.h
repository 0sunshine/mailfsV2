#pragma once
#include <string>
#include <vector>
#include "../config/config.h"
#include "../store/block_store.h"

struct DedupResult {
    uint32_t duplicate_groups{0};
    uint32_t duplicate_blocks{0};  // total redundant blocks (not counting the kept one per group)
};

// Report duplicate blocks in a folder (does not delete)
DedupResult dedup_check(const std::string& folder,
                        const std::string& db_path);

// Delete duplicate blocks: keep earliest create_time (tie: min mail_uid),
// remove the rest from both IMAP and local DB.
// dry_run=true: report what would be deleted without deleting.
DedupResult dedup_clean(const AccountConfig& account,
                        const std::string& folder,
                        const RetryConfig& retry,
                        const std::string& db_path,
                        bool dry_run);
