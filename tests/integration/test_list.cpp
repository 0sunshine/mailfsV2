#include "fs/splitter.h"
#include <gtest/gtest.h>
#include <fstream>
#include <filesystem>
#include "config/config.h"
#include "upload/uploader.h"
#include "sync/syncer.h"
#include "store/db.h"
#include "store/block_store.h"

namespace fs = std::filesystem;

static AccountConfig gm_ac_list() {
    AccountConfig ac; ac.name = "test";
    const char* h = std::getenv("IMAP_HOST"); ac.host = h ? h : "localhost";
    const char* p = std::getenv("IMAP_PORT"); ac.port = p ? std::stoi(p) : 3993;
    const char* u = std::getenv("IMAP_USER"); ac.user = u ? u : "test";
    const char* w = std::getenv("IMAP_PASS"); ac.pass = w ? w : "password";
    ac.verify_ssl = false;
    return ac;
}
static RetryConfig gm_retry_list() {
    RetryConfig r; r.max_attempts = 3; r.initial_interval_seconds = 0.5;
    r.multiplier = 2.0; r.max_interval_seconds = 5.0; return r;
}

TEST(ListTest, UploadedFileAppearsInList) {
    auto tmp = (fs::temp_directory_path() / "mailfs_list_test").string();
    fs::create_directories(tmp);
    std::string db = tmp + "/test.db";
    auto ac = gm_ac_list(); auto retry = gm_retry_list();
    std::string folder = "INBOX.mailfs-list-test";
    std::string file = tmp + "/list.bin";
    { std::ofstream f(file, std::ios::binary); f.write("hello", 5); }
    UploadOptions o{file, folder, "test", DEFAULT_BLOCK_SIZE};
    upload_file(ac, o, retry, db, {});
    sync_folder(ac, folder, retry, db);
    {
        auto ddb = open_db(db); BlockStore store(ddb);
        auto files = store.list_files(folder);
        EXPECT_GE(files.size(), 1u);
        bool found = false;
        for (auto& fi : files) if (fi.local_path == file) found = true;
        EXPECT_TRUE(found);
    }
    fs::remove_all(tmp);
}
