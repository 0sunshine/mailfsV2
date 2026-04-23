#include "config.h"
#include <yaml-cpp/yaml.h>
#include <stdexcept>
#include <fstream>
#include <filesystem>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#include <pwd.h>
#endif

namespace fs = std::filesystem;

std::string expand_home(const std::string& path) {
    if (path.empty() || path[0] != '~') return path;
#ifdef _WIN32
    const char* home = std::getenv("USERPROFILE");
    if (!home) home = std::getenv("HOMEDRIVE");
#else
    const char* home = std::getenv("HOME");
    if (!home) home = getpwuid(getuid())->pw_dir;
#endif
    return home + path.substr(1);
}

static fs::path config_path() {
    return fs::path(expand_home("~/.mailfs/config.yaml"));
}

AppConfig load_config() {
    AppConfig cfg;
    cfg.db_path = expand_home("~/.mailfs/index.db");

    auto p = config_path();
    if (!fs::exists(p)) {
        // Create directory and write minimal defaults
        fs::create_directories(p.parent_path());
        save_config(cfg);
        return cfg;
    }

    YAML::Node root = YAML::LoadFile(p.string());

    if (root["retry"]) {
        auto r = root["retry"];
        if (r["max_attempts"])           cfg.retry.max_attempts           = r["max_attempts"].as<int>();
        if (r["initial_interval_seconds"]) cfg.retry.initial_interval_seconds = r["initial_interval_seconds"].as<double>();
        if (r["multiplier"])             cfg.retry.multiplier             = r["multiplier"].as<double>();
        if (r["max_interval_seconds"])   cfg.retry.max_interval_seconds   = r["max_interval_seconds"].as<double>();
    }

    if (root["db_path"]) cfg.db_path = expand_home(root["db_path"].as<std::string>());

    if (root["accounts"]) {
        for (const auto& a : root["accounts"]) {
            AccountConfig ac;
            ac.name = a["name"].as<std::string>();
            ac.host = a["host"].as<std::string>();
            ac.port = a["port"].as<int>(993);
            ac.user = a["user"].as<std::string>();
            ac.pass = a["pass"].as<std::string>("");
            cfg.accounts.push_back(std::move(ac));
        }
    }

    return cfg;
}

void save_config(const AppConfig& cfg) {
    YAML::Node root;

    root["db_path"] = cfg.db_path;

    YAML::Node retry;
    retry["max_attempts"]            = cfg.retry.max_attempts;
    retry["initial_interval_seconds"] = cfg.retry.initial_interval_seconds;
    retry["multiplier"]              = cfg.retry.multiplier;
    retry["max_interval_seconds"]    = cfg.retry.max_interval_seconds;
    root["retry"] = retry;

    YAML::Node accounts;
    for (const auto& a : cfg.accounts) {
        YAML::Node ac;
        ac["name"] = a.name;
        ac["host"] = a.host;
        ac["port"] = a.port;
        ac["user"] = a.user;
        ac["pass"] = a.pass;
        accounts.push_back(ac);
    }
    root["accounts"] = accounts;

    auto p = config_path();
    fs::create_directories(p.parent_path());
    std::ofstream out(p);
    out << root;
}

std::optional<AccountConfig> find_account(const AppConfig& cfg, const std::string& name) {
    for (const auto& a : cfg.accounts) {
        if (a.name == name) return a;
    }
    return std::nullopt;
}

std::optional<AccountConfig> default_account(const AppConfig& cfg) {
    if (cfg.accounts.empty()) return std::nullopt;
    return cfg.accounts.front();
}
