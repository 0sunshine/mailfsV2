# Data Model: Mail-Based File System

**Phase**: 1 — Design  
**Date**: 2026-04-23  
**Feature**: [spec.md](spec.md) | [research.md](research.md)

---

## SQLite Schema

### Table: `block_index`

Each row represents one email (one block of one file).

```sql
CREATE TABLE IF NOT EXISTS block_index (
    id           INTEGER PRIMARY KEY AUTOINCREMENT,
    mail_uid     TEXT    NOT NULL,
    mail_folder  TEXT    NOT NULL,
    file_md5     TEXT    NOT NULL,
    block_md5    TEXT    NOT NULL,
    block_index  INTEGER NOT NULL,   -- 0-based
    total_blocks INTEGER NOT NULL,
    file_size    INTEGER NOT NULL,   -- total file bytes
    block_size   INTEGER NOT NULL,   -- bytes in this block (last block may differ)
    content_type TEXT    NOT NULL DEFAULT 'plain',
    create_time  TEXT    NOT NULL,   -- ISO 8601
    owner        TEXT    NOT NULL,
    local_path   TEXT    NOT NULL,
    synced_at    TEXT    NOT NULL,
    UNIQUE(mail_folder, mail_uid)
);

CREATE INDEX IF NOT EXISTS idx_file_lookup  ON block_index (mail_folder, file_md5);
CREATE INDEX IF NOT EXISTS idx_local_path   ON block_index (mail_folder, local_path);
CREATE INDEX IF NOT EXISTS idx_block_order  ON block_index (file_md5, block_index);
```

### Table: `sync_state`

Tracks highest seen UID per folder for incremental sync.

```sql
CREATE TABLE IF NOT EXISTS sync_state (
    mail_folder    TEXT PRIMARY KEY,
    last_uid       TEXT NOT NULL DEFAULT '0',
    last_synced_at TEXT NOT NULL
);
```

### Table: `account_config`

Stores mailbox connection config (passwords are NOT stored here — passed via env or runtime prompt).

```sql
CREATE TABLE IF NOT EXISTS account_config (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    name       TEXT    NOT NULL UNIQUE,
    host       TEXT    NOT NULL,
    port       INTEGER NOT NULL DEFAULT 993,
    username   TEXT    NOT NULL,
    created_at TEXT    NOT NULL
);
```

---

## C++ Structs

### `BlockRecord` — mirrors `block_index` row

```cpp
struct BlockRecord {
    int64_t     id;
    std::string mail_uid;
    std::string mail_folder;
    std::string file_md5;
    std::string block_md5;
    int         block_index;    // 0-based
    int         total_blocks;
    int64_t     file_size;
    int         block_size;     // bytes in this block
    std::string content_type;
    std::string create_time;    // ISO 8601
    std::string owner;
    std::string local_path;
    std::string synced_at;
};
```

### `FileInfo` — logical file aggregated from blocks

```cpp
struct FileInfo {
    std::string file_name;      // base name extracted from local_path
    std::string local_path;
    std::string file_md5;
    int64_t     file_size;
    int         total_blocks;
    int         block_size;     // canonical block size (from block 0)
    std::string create_time;
    std::string owner;
    std::string mail_folder;
    bool        complete;       // present_blocks == total_blocks
    int         present_blocks;
};
```

### `EmailBodyMeta` — parsed from email plain-text body

```cpp
struct EmailBodyMeta {
    // Raw fields parsed from body lines
    std::string subject;        // e.g. "filename.mp4/plain/714-856"
    std::string file_md5;
    std::string block_md5;
    int64_t     file_size{0};
    int         block_size{0};
    std::string create_time;
    std::string owner;
    std::string local_path;
    std::string mail_folder;
    // Derived from subject:
    std::string file_name;      // URL-decoded filename component
    std::string content_type;
    int         block_index{0};
    int         total_blocks{0};
};
```

### `RangeRequest` — computed from HTTP Range header

```cpp
struct RangeRequest {
    int64_t start{0};       // byte offset (inclusive)
    int64_t end{-1};        // byte offset (inclusive), -1 = EOF
    // Derived:
    int     start_block{0}; // = start / block_size
    int     byte_skip{0};   // = start % block_size
    bool    valid{false};
};

// Parse "bytes=N-M" or "bytes=N-" from Range header value.
RangeRequest parse_range(const std::string& range_header, int64_t file_size, int block_size);
```

### `RetryConfig`

```cpp
struct RetryConfig {
    int     max_attempts{5};
    double  initial_interval_s{1.0};
    double  multiplier{2.0};
    double  max_interval_s{30.0};
};
```

---

## Email Wire Format (MIME)

```
MIME-Version: 1.0
From: <owner@example.com>
To: <owner@example.com>
Subject: mailfs-block
Content-Type: multipart/mixed; boundary="MAILFS_BOUNDARY"

--MAILFS_BOUNDARY
Content-Type: text/plain; charset=utf-8

subject:<url-encoded-filename>/<contentType>/<blockIndex>-<totalBlocks>
filemd5:<hex32>
blockmd5:<hex32>
filesize:<decimal>
blocksize:<decimal>
createtime:<ISO8601>
owner:<string>
localpath:<original local path>
mailfolder:<imap folder path>

--MAILFS_BOUNDARY
Content-Type: application/octet-stream
Content-Transfer-Encoding: base64
Content-Disposition: attachment; filename="<blockIndex>.bin"

<base64-encoded block bytes, 76 chars per line>
--MAILFS_BOUNDARY--
```

**Filename encoding**: URL-percent-encode the filename component in `subject` (RFC 3986).  
Use `curl_easy_escape` / `curl_easy_unescape` for encode/decode (already available via libcurl).

**Base64**: Use OpenSSL `EVP_EncodeBlock` / `EVP_DecodeBlock` (transitive dependency via libcurl).

**MD5**: Use OpenSSL `EVP_MD_CTX` with `EVP_md5()`.

---

## State Transitions

### Upload

```
[LOCAL FILE]
  │  fs::Splitter::split() → vector<Block> with blockMD5 per chunk
  ▼
[BLOCKS 0..N-1]
  │  for each block: mime::Builder::build() → raw MIME string
  │                  imap::Appender::append(folder, mime) → mail_uid
  │                  store::BlockStore::upsert(record)    ← index immediately
  ▼
[EMAILS IN MAILBOX + LOCAL INDEX]
```

### Download

```
[USER REQUEST: folder + local_path]
  │  sync::Syncer::sync_incremental(folder)  ← auto pre-sync
  │  store::BlockStore::query_blocks(folder, local_path) → sorted vector<BlockRecord>
  │  verify count == total_blocks (abort if incomplete)
  ▼
[FOR EACH BlockRecord]
  │  imap::Fetcher::fetch_attachment(uid) → bytes
  │  verify blockMD5 → write to temp file
  ▼
[TEMP FILE] → verify fileMD5 → rename to destination
```

### HTTP Range Download

```
[GET /download?folder=X&path=Y  Range: bytes=N-]
  │  RangeRequest r = parse_range(header, file_size, block_size)
  │  r.start_block = N / block_size
  │  r.byte_skip   = N % block_size
  ▼
[FETCH block r.start_block via IMAP UID]
  │  skip first r.byte_skip bytes → write remainder to response
  │  fetch blocks r.start_block+1, +2, … until end
  ▼
[206 Partial Content  Content-Range: bytes N-end/total]
```

### Duplicate Cleanup

```
[QUERY]
  SELECT file_md5, block_index, COUNT(*), GROUP_CONCAT(mail_uid)
  FROM block_index WHERE mail_folder = ?
  GROUP BY file_md5, block_index
  HAVING COUNT(*) > 1

[FOR EACH duplicate group]
  │  keep: min(create_time), tie-break min(mail_uid)
  │  for each redundant uid: imap::UidOps::expunge(uid) + store::BlockStore::remove(uid)
  ▼
[CLEAN INDEX]
```
