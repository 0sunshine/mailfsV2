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
    mail_folder  TEXT    NOT NULL,
    local_path   TEXT    NOT NULL,
    filename     TEXT    NOT NULL,
    file_md5     TEXT    NOT NULL,
    block_md5    TEXT    NOT NULL,
    file_size    INTEGER NOT NULL,   -- total file bytes
    block_size   INTEGER NOT NULL,   -- bytes in this block (last block may differ)
    block_index  INTEGER NOT NULL,   -- 1-based; block 1 = first chunk
    total_blocks INTEGER NOT NULL,
    mail_uid     INTEGER NOT NULL,   -- IMAP UID; after dedup, multiple rows may share one UID
    create_time  TEXT    NOT NULL,   -- ISO 8601
    owner        TEXT    NOT NULL,
    content_type TEXT    NOT NULL DEFAULT 'plain',  -- 'plain' | 'encrypted'
    UNIQUE(mail_folder, local_path, block_index)
);

-- Indexes
CREATE INDEX IF NOT EXISTS idx_block_folder_path ON block_index (mail_folder, local_path);
CREATE INDEX IF NOT EXISTS idx_block_folder_uid  ON block_index (mail_folder, mail_uid);
CREATE INDEX IF NOT EXISTS idx_block_dedup       ON block_index (mail_folder, file_md5, block_index);
CREATE INDEX IF NOT EXISTS idx_block_file_md5    ON block_index (file_md5);
```

**Notes on `content_type`**: `'plain'` for regular folders; `'encrypted'` when folder's last path segment starts with `.`. In encrypted mode, `local_path`, `filename`, and the `subject` field in the email body store XOR-obfuscated hex strings instead of plaintext values.

**Notes on `mail_uid` after dedup**: After `dedup clean`, multiple rows may share the same `mail_uid` (all redirected to the surviving email's UID). This is intentional — it allows all paths sharing the same physical block to continue downloading after cleanup.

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
    std::string mail_folder;
    std::string local_path;     // encrypted hex in encrypted folders
    std::string filename;       // encrypted hex in encrypted folders
    std::string file_md5;
    std::string block_md5;
    uint64_t    file_size;
    uint32_t    block_size;     // bytes in this block
    uint32_t    block_index;    // 1-based; first block = 1
    uint32_t    total_blocks;
    uint32_t    mail_uid;       // after dedup, multiple rows may share one UID
    std::string create_time;    // ISO 8601
    std::string owner;
    std::string content_type;   // "plain" | "encrypted"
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
    // Raw fields parsed from body lines (key:value)
    std::string subject;        // e.g. "filename.mp4/plain/714-856" or "<hex>/encrypted/714-856"
    std::string file_md5;
    std::string block_md5;
    uint64_t    file_size{0};
    uint32_t    block_size{0};
    std::string create_time;
    std::string owner;
    std::string local_path;     // stored value (may be encrypted hex)
    std::string mail_folder;
    // Derived from subject:
    std::string file_name;      // stored value (may be encrypted hex; URL-decoded in plain mode)
    std::string content_type;   // "plain" | "encrypted"
    uint32_t    block_index{0}; // 1-based
    uint32_t    total_blocks{0};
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

**Plain mode** (folder last segment does NOT start with `.`):

```
MIME-Version: 1.0
From: mailfs@localhost
To: mailfs@localhost
Subject: <url-encoded-filename>/plain/<blockIndex>-<totalBlocks>
Content-Type: multipart/mixed; boundary="MAILFS_BOUNDARY"

--MAILFS_BOUNDARY
Content-Type: text/plain; charset=utf-8

subject:<url-encoded-filename>/plain/<blockIndex>-<totalBlocks>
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
Content-Disposition: attachment; filename="<stored-filename>"

<base64-encoded block bytes>
--MAILFS_BOUNDARY--
```

**Encrypted mode** (folder last segment starts with `.`, e.g. `其他文件夹/.private`):

Same structure, but `filename`, `localpath` in the body and in the `Subject` header are replaced with XOR-obfuscated hex strings; `contentType` = `encrypted`.

```
subject:<hex-obfuscated-filename>/encrypted/<blockIndex>-<totalBlocks>
...
localpath:<hex-obfuscated-localpath>
```

**Block numbering**: 1-based. Block 1 = first chunk, block `totalBlocks` = last chunk.  
Example (last block of 856-block file): `filename.mp4/plain/856-856`

**Filename encoding (plain mode)**: URL-percent-encode non-alphanumeric characters in `subject` (RFC 3986); use `curl_easy_escape` / `curl_easy_unescape` or equivalent.

**Filename encoding (encrypted mode)**: XOR each byte with the 12-byte key (`0xa3,0x5f,0xe1,0x7c,0x92,0x4b,0xd8,0x06,0xf7,0x31,0x6e,0xb4`, cycling), output as lowercase hex string. No URL encoding needed.

**Base64**: Standard MIME base64 (76 chars per line).

**MD5**: Standard MD5, hex-encoded lowercase.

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
[QUERY — detect groups with multiple distinct UIDs]
  SELECT file_md5, block_index, COUNT(DISTINCT mail_uid)
  FROM block_index WHERE mail_folder = ?
  GROUP BY file_md5, block_index
  HAVING COUNT(DISTINCT mail_uid) > 1

  (inner query selects one representative row per distinct UID to get create_time for sorting)

[FOR EACH duplicate group]
  │  sort candidates by (create_time ASC, mail_uid ASC)
  │  kept_uid = candidates[0].mail_uid
  │  for each redundant uid (candidates[1..]):
  │      store::BlockStore::redirect_uid(folder, old_uid, kept_uid)  ← UPDATE rows, not DELETE
  │      imap::UidOps::expunge(uid)
  ▼
[CLEAN INDEX — all rows preserved, redundant UIDs redirected to kept_uid]
```

**Redirect semantics**: After cleanup, multiple rows in `block_index` may share the same `mail_uid`. This allows different file paths (same physical block, different `local_path`) to all resolve to the surviving email when downloading.
