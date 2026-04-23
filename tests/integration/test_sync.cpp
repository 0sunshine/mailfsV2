#include "fs/splitter.h"
#include <gtest/gtest.h>
#include <fstream>
#include <filesystem>
#include "config/config.h"
#include "upload/uploader.h"
#include "sync/syncer.h"

namespace fs = std::filesystem;

static AccountConfig gm_ac_sync() {
    AccountConfig ac; ac.name = "test";
    const char* h = std::getenv("IMAP_HOST"); ac.host = h ? h : "localhost";
    const char* p = std::getenv("IMAP_PORT"); ac.port = p ? std::stoi(p) : 3993;
    const char* u = std::getenv("IMAP_USER"); ac.user = u ? u : "test";
    const char* w = std::getenv("IMAP_PASS"); ac.pass = w ? w : "password";
    ac.verify_ssl = false;
    return ac;
}
static RetryConfig gm_retry_sync() {
    RetryConfig r; r.max_attempts = 3; r.initial_interval_seconds = 0.5;
    r.multiplier = 2.0; r.max_interval_seconds = 5.0; return r;
}

TEST(SyncTest, SecondSyncYieldsNoNewBlocks) {
    auto tmp = (fs::temp_directory_path() / "mailfs_sync_test").string();
    fs::create_directories(tmp);
    std::string db = tmp + "/test.db";
    auto ac = gm_ac_sync(); auto retry = gm_retry_sync();
    std::string folder = "INBOX.mailfs-sync-test";
    std::string file = tmp + "/f.bin";
    { std::ofstream f(file, std::ios::binary); f.write("hello", 5); }
    UploadOptions o{file, folder, "test", DEFAULT_BLOCK_SIZE};
    upload_file(ac, o, retry, db, {});
    sync_folder(ac, folder, retry, db);
    auto r = sync_folder(ac, folder, retry, db);
    EXPECT_EQ(r.new_blocks, 0u);
    fs::remove_all(tmp);
}
