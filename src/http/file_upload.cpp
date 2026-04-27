#include "file_upload.h"
#include "../upload/uploader.h"
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

void register_upload_route(httplib::Server& svr,
                           const std::string& db_path,
                           const AccountConfig& account,
                           const RetryConfig& retry) {
    svr.Post("/upload", [db_path, account, retry]
             (const httplib::Request& req, httplib::Response& res) {
        if (!req.has_param("folder")) {
            res.status = 400;
            res.set_content(R"({"error":"missing folder parameter"})", "application/json");
            return;
        }

        auto it = req.files.find("file");
        if (it == req.files.end() || it->second.filename.empty()) {
            res.status = 400;
            res.set_content(R"({"error":"missing file part"})", "application/json");
            return;
        }

        const auto& part   = it->second;
        const std::string& folder = req.get_param_value("folder");

        // Write multipart content to a temp file
        fs::path tmp = fs::temp_directory_path() / part.filename;
        {
            std::ofstream ofs(tmp, std::ios::binary);
            ofs.write(part.content.data(),
                      static_cast<std::streamsize>(part.content.size()));
        }

        try {
            UploadOptions opts;
            opts.file_path   = tmp.string();
            opts.mail_folder = folder;
            opts.owner       = "ui";
            upload_file(account, opts, retry, db_path);
            fs::remove(tmp);

            nlohmann::json resp = {{"status",     "ok"},
                                   {"local_path", folder + "/" + part.filename}};
            res.set_content(resp.dump(), "application/json");
        } catch (const std::exception& e) {
            fs::remove(tmp);
            res.status = 500;
            res.set_content(nlohmann::json{{"error", e.what()}}.dump(), "application/json");
        }
    });
}
