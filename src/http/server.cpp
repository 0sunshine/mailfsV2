#include "server.h"
#include "file_list.h"
#include "file_download.h"
#include "file_upload.h"
#include "config_api.h"
#include "../store/db.h"
#include "../store/block_store.h"
#include "../sync/syncer.h"
#include "../crypto/crypto.h"
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <iostream>
#include <sstream>
#include <vector>

static bool check_auth(const httplib::Request& req,
                       const std::string& user,
                       const std::string& pass) {
    if (user.empty()) return true;
    if (!req.has_header("Authorization")) return false;
    std::string auth = req.get_header_value("Authorization");
    if (auth.rfind("Basic ", 0) != 0) return false;
    std::string b64 = auth.substr(6);
    auto out = base64_decode(b64);
    if (out.empty()) return false;
    std::string decoded(out.begin(), out.end());
    // Strip trailing null padding bytes that base64 may produce
    while (!decoded.empty() && decoded.back() == '\0') decoded.pop_back();
    std::string expected = user + ":" + pass;
    return decoded == expected;
}

void run_http_server(const HttpServerOptions& opts) {
    httplib::Server svr;

    auto db = open_db(opts.db_path);

    // GET /api/files?folder=...
    svr.Get("/api/files", [&](const httplib::Request& req, httplib::Response& res) {
        if (!check_auth(req, opts.basic_user, opts.basic_pass)) {
            res.status = 401;
            res.set_header("WWW-Authenticate", "Basic realm=\"mailfs\"");
            res.set_content("Unauthorized", "text/plain");
            return;
        }
        if (!req.has_param("folder")) {
            res.status = 400;
            res.set_content("Missing 'folder' parameter", "text/plain");
            return;
        }
        std::string folder = req.get_param_value("folder");
        try {
            // Auto-sync before listing
            sync_folder(opts.account, folder, opts.retry, opts.db_path);
            BlockStore store(db);
            auto tree = build_file_tree(store, folder);
            // Decrypt metadata fields for encrypted folders before returning to client
            if (is_encrypted_folder(folder)) {
                for (auto& entry : tree) {
                    if (entry.contains("local_path"))
                        entry["local_path"] = xor_decrypt(entry["local_path"].get<std::string>());
                    if (entry.contains("filename"))
                        entry["filename"] = xor_decrypt(entry["filename"].get<std::string>());
                    if (entry.contains("name"))
                        entry["name"] = xor_decrypt(entry["name"].get<std::string>());
                }
            }
            res.set_content(tree.dump(2), "application/json");
        } catch (const std::exception& e) {
            res.status = 500;
            res.set_content(e.what(), "text/plain");
        }
    });

    // GET /download?folder=...&path=...
    svr.Get("/download", [&](const httplib::Request& req, httplib::Response& res) {
        if (!check_auth(req, opts.basic_user, opts.basic_pass)) {
            res.status = 401;
            res.set_header("WWW-Authenticate", "Basic realm=\"mailfs\"");
            res.set_content("Unauthorized", "text/plain");
            return;
        }
        if (!req.has_param("folder") || !req.has_param("path")) {
            res.status = 400;
            res.set_content("Missing 'folder' or 'path' parameter", "text/plain");
            return;
        }
        std::string folder     = req.get_param_value("folder");
        std::string local_path = req.get_param_value("path");
        // In encrypted folders the DB key is the encrypted path
        std::string lookup_path = is_encrypted_folder(folder)
            ? xor_encrypt(local_path) : local_path;

        try {
            // Get file metadata
            uint64_t file_size = 0;
            {
                BlockStore chk(db);
                auto blks = chk.get_blocks(folder, lookup_path);
                if (blks.empty()) {
                    res.status = 404;
                    res.set_content("File not found", "text/plain");
                    return;
                }
                file_size = blks[0].file_size;
            }

            res.set_header("Accept-Ranges", "bytes");

            res.set_content_provider(
                static_cast<size_t>(file_size),
                "application/octet-stream",
                [db, folder, lookup_path, &opts](size_t offset, size_t length,
                                                httplib::DataSink& sink) -> bool {
                    try {
                        BlockStore store(db);
                        // Build range from the offset httplib is requesting
                        RangeRequest range;
                        range.has_range    = true;
                        range.range_start  = static_cast<uint64_t>(offset);
                        range.range_end    = static_cast<uint64_t>(offset + length - 1);
                        uint64_t cl = 0, ts = 0;
                        stream_download(
                            opts.account, store, folder, lookup_path,
                            range, opts.retry,
                            [&](const char* data, size_t len) -> bool {
                                return sink.write(data, len);
                            },
                            cl, ts
                        );
                        return true;
                    } catch (const std::exception& e) {
                        std::cerr << "[HTTP download error] " << e.what() << "\n";
                        return false;
                    }
                }
            );
        } catch (const std::exception& e) {
            res.status = 500;
            res.set_content(e.what(), "text/plain");
        }
    });

    register_upload_route(svr, opts.db_path, opts.account, opts.retry);
    register_config_route(svr);

    if (opts.on_ready) opts.on_ready(svr);

    std::cout << "mailfs HTTP server listening on "
              << opts.addr << ":" << opts.port << "\n";
    svr.listen(opts.addr, opts.port);
}
