#include <gtest/gtest.h>
#include <fstream>
#include <filesystem>
#include "config/config.h"
#include "upload/uploader.h"
#include "download/downloader.h"
#include "sync/syncer.h"
#include "store/db.h"
#include "store/block_store.h"
#include "imap/client.h"
#include "imap/uid_ops.h"
#include "fs/splitter.h"

namespace fs = std::filesystem;

static AccountConfig qq_account() {
    AccountConfig ac;
    ac.name = "qq-e2e";
    ac.host = "imap.qq.com";
    ac.port = 993;
    const char* u = std::getenv("QQ_IMAP_USER"); ac.user = u ? u : "";
    const char* p = std::getenv("QQ_IMAP_PASS"); ac.pass = p ? p : "";
    return ac;
}

static RetryConfig qq_retry() {
    RetryConfig r; r.max_attempts = 5; r.initial_interval_seconds = 1.0;
    r.multiplier = 2.0; r.max_interval_seconds = 30.0; return r;
}

static std::string test_folder() {
    const char* f = std::getenv("QQ_TEST_FOLDER");
    return f ? f : "mailfs-test";
}

class QQMailTest : public ::testing::Test {
protected:
    std::string tmp_dir;
    std::string db_path;
    AccountConfig ac;
    RetryConfig   retry;
    std::string   folder;

    void SetUp() override {
        tmp_dir = (fs::temp_directory_path() / "mailfs_e2e").string();
        fs::create_directories(tmp_dir);
        db_path = tmp_dir + "/test.db";
        ac      = qq_account();
        retry   = qq_retry();
        folder  = test_folder();
    }

    void TearDown() override {
        // Clean up: delete all blocks we uploaded in this test run
        try {
            auto db = open_db(db_path);
            BlockStore store(db);
            auto files = store.list_files(folder);
            ImapConn conn = make_conn(ac);
            for (auto& fi : files) {
                auto blocks = store.get_blocks(folder, fi.local_path);
                for (auto& b : blocks) {
                    try { imap_delete_uid(conn, folder, b.mail_uid, retry); } catch (...) {}
                    store.delete_by_uid(folder, b.mail_uid);
                }
            }
        } catch (...) {}
        fs::remove_all(tmp_dir);
    }

    std::string make_test_file(const std::string& name, size_t size) {
        std::string path = tmp_dir + "/" + name;
        std::ofstream f(path, std::ios::binary);
        for (size_t i = 0; i < size; ++i) f.put(char(i & 0xff));
        return path;
    }
};

TEST_F(QQMailTest, UploadDownloadRoundTrip) {
    std::string src = make_test_file("qq_roundtrip.bin", 4096);
    std::string orig_md5 = compute_md5_file(src);

    UploadOptions uo{src, folder, ac.user, DEFAULT_BLOCK_SIZE};
    ASSERT_NO_THROW(upload_file(ac, uo, retry, db_path, {}));

    std::string dst = tmp_dir + "/qq_roundtrip_out.bin";
    DownloadOptions dlo{folder, src, dst};
    ASSERT_NO_THROW(download_file(ac, dlo, retry, db_path, {}));

    EXPECT_EQ(compute_md5_file(dst), orig_md5);
}

TEST_F(QQMailTest, SyncAndListFileAppears) {
    std::string src = make_test_file("qq_list.bin", 512);
    UploadOptions uo{src, folder, ac.user, DEFAULT_BLOCK_SIZE};
    ASSERT_NO_THROW(upload_file(ac, uo, retry, db_path, {}));

    auto r = sync_folder(ac, folder, retry, db_path);
    EXPECT_GE(r.total_blocks, 1u);

    auto db = open_db(db_path);
    BlockStore store(db);
    auto files = store.list_files(folder);
    bool found = false;
    for (auto& fi : files) if (fi.local_path == src) found = true;
    EXPECT_TRUE(found);
}
