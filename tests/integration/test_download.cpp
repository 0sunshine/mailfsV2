#include <gtest/gtest.h>
#include <fstream>
#include <filesystem>
#include "config/config.h"
#include "upload/uploader.h"
#include "download/downloader.h"
#include "fs/splitter.h"

namespace fs = std::filesystem;

static AccountConfig gm_ac_dl() {
    AccountConfig ac; ac.name = "test";
    const char* h = std::getenv("IMAP_HOST"); ac.host = h ? h : "localhost";
    const char* p = std::getenv("IMAP_PORT"); ac.port = p ? std::stoi(p) : 3993;
    const char* u = std::getenv("IMAP_USER"); ac.user = u ? u : "test";
    const char* w = std::getenv("IMAP_PASS"); ac.pass = w ? w : "password";
    ac.verify_ssl = false;
    return ac;
}
static RetryConfig gm_retry_dl() {
    RetryConfig r; r.max_attempts = 3; r.initial_interval_seconds = 0.5;
    r.multiplier = 2.0; r.max_interval_seconds = 5.0; return r;
}

TEST(DownloadTest, RoundTripMD5Matches) {
    auto tmp = (fs::temp_directory_path() / "mailfs_dl_test").string();
    fs::create_directories(tmp);
    std::string db = tmp + "/test.db";
    auto ac = gm_ac_dl(); auto retry = gm_retry_dl();
    std::string folder = "INBOX.mailfs-dl-test";
    std::string src = tmp + "/src.bin";
    { std::ofstream f(src, std::ios::binary); f.write("hello", 5); }
    std::string orig_md5 = compute_md5_file(src);
    UploadOptions uo{src, folder, "test", DEFAULT_BLOCK_SIZE};
    upload_file(ac, uo, retry, db, {});
    std::string dst = tmp + "/dst.bin";
    DownloadOptions dlo{folder, src, dst};
    ASSERT_NO_THROW(download_file(ac, dlo, retry, db, {}));
    EXPECT_EQ(compute_md5_file(dst), orig_md5);
    fs::remove_all(tmp);
}
