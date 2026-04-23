#pragma once
#include <string>
#include <vector>
#include <optional>
#include <memory>
#include <SQLiteCpp/SQLiteCpp.h>
#include "../config/config.h"

class AccountStore {
public:
    explicit AccountStore(std::shared_ptr<SQLite::Database> db);

    void save(const AccountConfig& ac);
    std::optional<AccountConfig> get(const std::string& name);
    std::vector<AccountConfig>   list();

private:
    std::shared_ptr<SQLite::Database> db_;
};
