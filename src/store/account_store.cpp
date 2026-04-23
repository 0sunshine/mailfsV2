#include "account_store.h"

AccountStore::AccountStore(std::shared_ptr<SQLite::Database> db) : db_(std::move(db)) {}

void AccountStore::save(const AccountConfig& ac) {
    SQLite::Statement stmt(*db_,
        "INSERT OR REPLACE INTO account_config (name,host,port,user,pass) "
        "VALUES (?,?,?,?,?)");
    stmt.bind(1, ac.name);
    stmt.bind(2, ac.host);
    stmt.bind(3, ac.port);
    stmt.bind(4, ac.user);
    stmt.bind(5, ac.pass);
    stmt.exec();
}

std::optional<AccountConfig> AccountStore::get(const std::string& name) {
    SQLite::Statement stmt(*db_,
        "SELECT name,host,port,user,pass FROM account_config WHERE name=?");
    stmt.bind(1, name);
    if (!stmt.executeStep()) return std::nullopt;
    AccountConfig ac;
    ac.name = stmt.getColumn(0).getString();
    ac.host = stmt.getColumn(1).getString();
    ac.port = stmt.getColumn(2).getInt();
    ac.user = stmt.getColumn(3).getString();
    ac.pass = stmt.getColumn(4).getString();
    return ac;
}

std::vector<AccountConfig> AccountStore::list() {
    SQLite::Statement stmt(*db_,
        "SELECT name,host,port,user,pass FROM account_config ORDER BY name");
    std::vector<AccountConfig> result;
    while (stmt.executeStep()) {
        AccountConfig ac;
        ac.name = stmt.getColumn(0).getString();
        ac.host = stmt.getColumn(1).getString();
        ac.port = stmt.getColumn(2).getInt();
        ac.user = stmt.getColumn(3).getString();
        ac.pass = stmt.getColumn(4).getString();
        result.push_back(ac);
    }
    return result;
}
