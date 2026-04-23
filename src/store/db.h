#pragma once
#include <string>
#include <memory>
#include <SQLiteCpp/SQLiteCpp.h>

// Open (or create) the SQLite database, run migrations, enable WAL mode.
// Returns a shared_ptr for use by block_store and sync_state.
std::shared_ptr<SQLite::Database> open_db(const std::string& path);
