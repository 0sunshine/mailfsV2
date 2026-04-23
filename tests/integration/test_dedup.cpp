#include "fs/splitter.h"
#include <gtest/gtest.h>
#include <fstream>
#include <filesystem>
#include "config/config.h"
#include "upload/uploader.h"
#include "sync/syncer.h"
#include "dedup/dedup.h"
#include "store/db.h"
#include "store/block_store.h"

namespace fs = std::filesystem;

static AccountConfig gm_ac_dd() {
    AccountConfig ac; ac.name = "test";
    const char* h = std::getenv("IMAP_HOST"); ac.host = h ? h : "localhost";
    const char* p = std::getenv("IMAP_PORT"); ac.port = p ? std::stoi(p) : 3993;
    const char* u = std::getenv("IMAP_USER"); ac.user = u ? u : "test";
    const char* w = std::getenv("IMAP_PASS"); ac.pass = w ? w : "password";
    ac.verify_ssl = false;
    return ac;
}
static RetryConfig gm_retry_dd() {
    RetryConfig r; r.max_attempts = 3; r.initial_interval_seconds = 0.5;
    r.multiplier = 2.0; r.max_interval_seconds = 5.0; return r;
}

TEST(DedupTest, DuplicatesDetectedAndCleaned) {
    auto tmp = (fs::temp_directory_path() / "mailfs_dedup_test").string();
    fs::create_directories(tmp);
    std::string db = tmp + "/test.db";
    auto ac = gm_ac_dd(); auto retry = gm_retry_dd();
    std::string folder = "INBOX.mailfs-dedup-test";
    std::string file = tmp + "/dup.bin";
    { std::ofstream f(file, std::ios::binary); for (int i = 0; i < 1024; i++) f.put(char(i & 0xff)); }
    UploadOptions o{file, folder, "test", DEFAULT_BLOCK_SIZE};
    upload_file(ac, o, retry, db, {});
    // Force second upload: clear DB entry AND reset sync state so the first
    // message (lower UID) will be re-discovered when we sync from scratch.
    {
        auto ddb = open_db(db);
        BlockStore s(ddb);
        s.delete_file(folder, file);
        ddb->exec("DELETE FROM sync_state WHERE mail_folder='" + folder + "'");
    }
    upload_file(ac, o, retry, db, {});
    // Full re-sync from uid=0 so both IMAP messages get indexed
    sync_folder(ac, folder, retry, db);
    auto check = dedup_check(folder, db);
    EXPECT_GE(check.duplicate_groups, 1u);
    auto clean = dedup_clean(ac, folder, retry, db, false);
    EXPECT_GE(clean.duplicate_blocks, 1u);
    auto check2 = dedup_check(folder, db);
    EXPECT_EQ(check2.duplicate_groups, 0u);
    fs::remove_all(tmp);
}
