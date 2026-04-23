#include "db.h"
#include <filesystem>

namespace fs = std::filesystem;

static const char* SCHEMA_SQL = R"SQL(
PRAGMA journal_mode=WAL;
PRAGMA foreign_keys=ON;

CREATE TABLE IF NOT EXISTS block_index (
    id              INTEGER PRIMARY KEY AUTOINCREMENT,
    mail_folder     TEXT    NOT NULL,
    local_path      TEXT    NOT NULL,
    filename        TEXT    NOT NULL,
    file_md5        TEXT    NOT NULL,
    block_md5       TEXT    NOT NULL,
    file_size       INTEGER NOT NULL,
    block_size      INTEGER NOT NULL,
    block_index     INTEGER NOT NULL,
    total_blocks    INTEGER NOT NULL,
    mail_uid        INTEGER NOT NULL,
    create_time     TEXT    NOT NULL,
    owner           TEXT    NOT NULL DEFAULT '',
    content_type    TEXT    NOT NULL DEFAULT 'plain',
    UNIQUE(mail_folder, local_path, block_index)
);

CREATE INDEX IF NOT EXISTS idx_block_folder_path
    ON block_index(mail_folder, local_path);

CREATE INDEX IF NOT EXISTS idx_block_folder_uid
    ON block_index(mail_folder, mail_uid);

CREATE INDEX IF NOT EXISTS idx_block_dedup
    ON block_index(mail_folder, file_md5, block_index);

CREATE INDEX IF NOT EXISTS idx_block_file_md5
    ON block_index(file_md5);

CREATE TABLE IF NOT EXISTS sync_state (
    mail_folder     TEXT    PRIMARY KEY,
    last_uid        INTEGER NOT NULL DEFAULT 0,
    synced_at       TEXT    NOT NULL DEFAULT ''
);

CREATE TABLE IF NOT EXISTS account_config (
    name            TEXT    PRIMARY KEY,
    host            TEXT    NOT NULL,
    port            INTEGER NOT NULL DEFAULT 993,
    user            TEXT    NOT NULL,
    pass            TEXT    NOT NULL DEFAULT ''
);
)SQL";

std::shared_ptr<SQLite::Database> open_db(const std::string& path) {
    fs::create_directories(fs::path(path).parent_path());

    auto db = std::make_shared<SQLite::Database>(
        path,
        SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE
    );

    db->exec(SCHEMA_SQL);
    return db;
}
