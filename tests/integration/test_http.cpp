#include "fs/splitter.h"
#include <gtest/gtest.h>
#include <fstream>
#include <filesystem>
#include <thread>
#include <chrono>
#include <mutex>
#include <condition_variable>
#include "config/config.h"
#include "upload/uploader.h"
#include "sync/syncer.h"
#include "http/server.h"
#include <httplib.h>

namespace fs = std::filesystem;

static AccountConfig gm_ac_http() {
    AccountConfig ac; ac.name = "test";
    const char* h = std::getenv("IMAP_HOST"); ac.host = h ? h : "localhost";
    const char* p = std::getenv("IMAP_PORT"); ac.port = p ? std::stoi(p) : 3993;
    const char* u = std::getenv("IMAP_USER"); ac.user = u ? u : "test";
    const char* w = std::getenv("IMAP_PASS"); ac.pass = w ? w : "password";
    ac.verify_ssl = false;
    return ac;
}
static RetryConfig gm_retry_http() {
    RetryConfig r; r.max_attempts = 3; r.initial_interval_seconds = 0.5;
    r.multiplier = 2.0; r.max_interval_seconds = 5.0; return r;
}

TEST(HttpTest, ApiFilesEndpointReturnsJson) {
    auto tmp = (fs::temp_directory_path() / "mailfs_http_test").string();
    fs::create_directories(tmp);
    std::string db = tmp + "/test.db";
    auto ac = gm_ac_http(); auto retry = gm_retry_http();
    std::string folder = "INBOX.mailfs-http-test";
    std::string file = tmp + "/http.bin";
    { std::ofstream f(file, std::ios::binary); f.write("hello", 5); }
    UploadOptions o{file, folder, "test", DEFAULT_BLOCK_SIZE};
    upload_file(ac, o, retry, db, {});
    sync_folder(ac, folder, retry, db);

    httplib::Server* svr_ptr = nullptr;
    std::mutex       svr_mtx;
    std::condition_variable svr_cv;

    HttpServerOptions opts;
    opts.addr = "127.0.0.1"; opts.port = 18182; opts.db_path = db;
    opts.account = ac; opts.retry = retry;
    opts.on_ready = [&](httplib::Server& s) {
        std::lock_guard<std::mutex> lk(svr_mtx);
        svr_ptr = &s;
        svr_cv.notify_one();
    };

    std::thread srv([&]() { run_http_server(opts); });

    // Wait until server is ready
    {
        std::unique_lock<std::mutex> lk(svr_mtx);
        svr_cv.wait_for(lk, std::chrono::seconds(5), [&]{ return svr_ptr != nullptr; });
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100)); // let listen() bind

    httplib::Client cli("127.0.0.1", 18182);
    cli.set_connection_timeout(3);
    std::string url = "/api/files?folder=" + folder;
    auto res = cli.Get(url.c_str());
    ASSERT_NE(res, nullptr);
    EXPECT_EQ(res->status, 200);
    EXPECT_FALSE(res->body.empty());

    if (svr_ptr) svr_ptr->stop();
    srv.join();
    fs::remove_all(tmp);
}
