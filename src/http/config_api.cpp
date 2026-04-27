#include "config_api.h"
#include "../config/config.h"
#include <httplib.h>
#include <nlohmann/json.hpp>

void register_config_route(httplib::Server& svr) {
    // GET /config — return current IMAP account settings (password masked)
    svr.Get("/config", [](const httplib::Request&, httplib::Response& res) {
        try {
            AppConfig cfg = load_config();
            nlohmann::json j;
            if (!cfg.accounts.empty()) {
                const auto& a = cfg.accounts[0];
                j = {{"host", a.host}, {"port", a.port},
                     {"user", a.user}, {"pass_set", !a.pass.empty()},
                     {"verify_ssl", a.verify_ssl}};
            } else {
                j = {{"host", "imap.qq.com"}, {"port", 993},
                     {"user", ""}, {"pass_set", false}, {"verify_ssl", true}};
            }
            res.set_content(j.dump(), "application/json");
        } catch (const std::exception& e) {
            res.status = 500;
            res.set_content(nlohmann::json{{"error", e.what()}}.dump(), "application/json");
        }
    });

    // POST /config — save IMAP settings to config.yaml
    // Body: {"host":"imap.qq.com","port":993,"user":"xx@qq.com","pass":"authcode"}
    svr.Post("/config", [](const httplib::Request& req, httplib::Response& res) {
        try {
            auto j = nlohmann::json::parse(req.body);
            AppConfig cfg = load_config();

            AccountConfig ac;
            ac.name       = "default";
            ac.host       = j.value("host", "imap.qq.com");
            ac.port       = j.value("port", 993);
            ac.user       = j.value("user", "");
            ac.verify_ssl = j.value("verify_ssl", true);
            // Only update password if provided (non-empty)
            std::string pass = j.value("pass", "");
            if (!pass.empty()) ac.pass = pass;
            else if (!cfg.accounts.empty()) ac.pass = cfg.accounts[0].pass;

            if (cfg.accounts.empty()) cfg.accounts.push_back(ac);
            else                      cfg.accounts[0] = ac;

            save_config(cfg);
            res.set_content(R"({"status":"ok","note":"restart server to apply"})",
                            "application/json");
        } catch (const std::exception& e) {
            res.status = 500;
            res.set_content(nlohmann::json{{"error", e.what()}}.dump(), "application/json");
        }
    });
}
