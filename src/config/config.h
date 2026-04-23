#pragma once
#include <string>
#include <vector>
#include <optional>

struct AccountConfig {
    std::string name;
    std::string host;
    int         port{993};
    std::string user;
    std::string pass;      // stored in config file (auth code for QQ Mail)
    bool        verify_ssl{true}; // set false for self-signed certs (tests)
};

struct RetryConfig {
    int    max_attempts{5};
    double initial_interval_seconds{1.0};
    double multiplier{2.0};
    double max_interval_seconds{30.0};
};

struct AppConfig {
    std::vector<AccountConfig> accounts;
    RetryConfig                retry;
    std::string                db_path;   // defaults to ~/.mailfs/index.db
};

// Load config from ~/.mailfs/config.yaml (creates defaults if missing)
AppConfig load_config();

// Persist config to disk
void save_config(const AppConfig& cfg);

// Return the first account matching name, or nullopt
std::optional<AccountConfig> find_account(const AppConfig& cfg, const std::string& name);

// Return the default account (first one), or nullopt
std::optional<AccountConfig> default_account(const AppConfig& cfg);

// Expand ~ in path on all platforms
std::string expand_home(const std::string& path);
