#include "fs/splitter.h"
#include <gtest/gtest.h>
#include <fstream>
#include <filesystem>
#include "config/config.h"
#include "upload/uploader.h"
#include "store/db.h"
#include "store/block_store.h"

namespace fs = std::filesystem;

static AccountConfig greenmail_account() {
    AccountConfig ac;
    ac.name = "test";
    ac.host = std::getenv("IMAP_HOST") ? std::getenv("IMAP_HOST") : "localhost";
    ac.port = std::getenv("IMAP_PORT") ? std::stoi(std::getenv("IMAP_PORT")) : 3993;
    ac.user = std::getenv("IMAP_USER") ? std::getenv("IMAP_USER") : "test";
    ac.pass = std::getenv("IMAP_PASS") ? std::getenv("IMAP_PASS") : "password";
    ac.verify_ssl = false; // Greenmail uses self-signed cert
    return ac;
}

static RetryConfig test_retry() {
    RetryConfig r;
    r.max_attempts = 3;
    r.initial_interval_seconds = 0.5;
    r.multiplier = 2.0;
    r.max_interval_seconds = 5.0;
    return r;
}

class UploadTest : public ::testing::Test {
protected:
    std::string tmp_dir;
    std::string db_path;
    AccountConfig ac;
    RetryConfig   retry;

    void SetUp() override {
        tmp_dir = (fs::temp_directory_path() / "mailfs_test_upload").string();
        fs::create_directories(tmp_dir);
        db_path = tmp_dir + "/test.db";
        ac      = greenmail_account();
        retry   = test_retry();
    }

    void TearDown() override {
        fs::remove_all(tmp_dir);
    }

    std::string make_test_file(const std::string& name, size_t size_bytes) {
        std::string path = tmp_dir + "/" + name;
        std::ofstream f(path, std::ios::binary);
        std::vector<char> data(size_bytes, 'A');
        f.write(data.data(), data.size());
        return path;
    }
};

TEST_F(UploadTest, SmallFileUploadedAndIndexed) {
    std::string file = make_test_file("small.bin", 1024);
    UploadOptions opts;
    opts.file_path   = file;
    opts.mail_folder = "INBOX.mailfs-test-upload";
    opts.owner       = "test";
    opts.chunk_size  = DEFAULT_BLOCK_SIZE;

    ASSERT_NO_THROW(upload_file(ac, opts, retry, db_path, {}));

    auto db = open_db(db_path);
    BlockStore store(db);
    auto blocks = store.get_blocks(opts.mail_folder, file);
    EXPECT_EQ(blocks.size(), 1u);
    EXPECT_EQ(blocks[0].total_blocks, 1u);
    EXPECT_EQ(blocks[0].file_size, 1024u);
}

TEST_F(UploadTest, LargeFileChunkedCorrectly) {
    uint32_t chunk = 512 * 1024;
    std::string file = make_test_file("large.bin", chunk * 2 + 100);
    UploadOptions opts;
    opts.file_path   = file;
    opts.mail_folder = "INBOX.mailfs-test-upload-large";
    opts.owner       = "test";
    opts.chunk_size  = chunk;

    ASSERT_NO_THROW(upload_file(ac, opts, retry, db_path, {}));

    auto db = open_db(db_path);
    BlockStore store(db);
    auto blocks = store.get_blocks(opts.mail_folder, file);
    EXPECT_EQ(blocks.size(), 3u);
    EXPECT_EQ(blocks[0].total_blocks, 3u);
}

