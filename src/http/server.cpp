#include "server.h"
#include "file_list.h"
#include "file_download.h"
#include "../store/db.h"
#include "../store/block_store.h"
#include "../sync/syncer.h"
#include <httplib.h>
#include <nlohmann/json.hpp>
#include "../crypto/crypto.h"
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

        RangeRequest range;
        if (req.has_header("Range")) {
            range = parse_range_header(req.get_header_value("Range"));
        }

        try {
            BlockStore store(db);
            auto blocks = store.get_blocks(folder, local_path);
            if (blocks.empty()) {
                res.status = 404;
                res.set_content("File not found", "text/plain");
                return;
            }

            uint64_t content_length = 0, total_size = 0;

            res.set_chunked_content_provider(
                "application/octet-stream",
                [&, folder, local_path, range](size_t /*offset*/,
                                                httplib::DataSink& sink) -> bool {
                    try {
                        stream_download(
                            opts.account, store, folder, local_path,
                            range, opts.retry,
                            [&](const char* data, size_t len) -> bool {
                                return sink.write(data, len);
                            },
                            content_length, total_size
                        );
                        sink.done();
                        return true;
                    } catch (const std::exception& e) {
                        return false;
                    }
                }
            );

            if (range.has_range) {
                res.status = 206;
                uint64_t end = (range.range_end > 0)
                    ? range.range_end
                    : blocks[0].file_size - 1;
                std::ostringstream cr;
                cr << "bytes " << range.range_start << "-" << end
                   << "/" << blocks[0].file_size;
                res.set_header("Content-Range", cr.str());
            }
            res.set_header("Accept-Ranges", "bytes");
        } catch (const std::exception& e) {
            res.status = 500;
            res.set_content(e.what(), "text/plain");
        }
    });

    if (opts.on_ready) opts.on_ready(svr);

    std::cout << "mailfs HTTP server listening on "
              << opts.addr << ":" << opts.port << "\n";
    svr.listen(opts.addr, opts.port);
}
