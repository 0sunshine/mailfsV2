# CLI Contract: mailfs

**Version**: v1  
**Binary**: `mailfs` (Linux) / `mailfs.exe` (Windows)  
**Config file**: `~/.mailfs/config.yaml` (overridable via `--config`)

---

## Global Flags

| Flag | Type | Description |
|------|------|-------------|
| `--config` | string | Path to config file (default: `~/.mailfs/config.yaml`) |
| `--account` | string | Account name to use (default: first account in config) |
| `--verbose` | bool | Enable verbose logging to stderr |

---

## Commands

### `mailfs account add`

Register an IMAPS account.

```
mailfs account add --name <name> --host <host> --port <port> --user <email>
```

Prompts for password/authorization code interactively (not via flag, to avoid shell history exposure).

**Output (success)**:
```
Account "qq-main" added (imap.qq.com:993)
```

---

### `mailfs sync`

Synchronize a mail folder into the local index.

```
mailfs sync --folder <mailfolder> [--full]
```

| Flag | Description |
|------|-------------|
| `--folder` | IMAPS mailbox path, e.g. `其他文件夹/教学视频` |
| `--full` | Force full re-scan (ignore sync_state, re-process all UIDs) |

**Output (success)**:
```
Syncing 其他文件夹/教学视频 ...
  New: 143 emails processed
  Skipped: 712 already indexed
  Warnings: 0 parse errors
Done. 143 blocks indexed.
```

**Exit codes**: 0 = success, 1 = connection/auth error, 2 = partial (some parse errors)

---

### `mailfs upload`

Upload a local file to a mail folder, split into blocks.

```
mailfs upload --folder <mailfolder> <localpath>
```

| Flag | Description |
|------|-------------|
| `--folder` | Target IMAPS mailbox path |
| `--chunk-size` | Block size in bytes (default: 2097152 = 2MB, max: 39845888 ≈ 38MB) |
| `--overwrite` | Overwrite existing file without prompting |

**Behaviour**:
- Checks local index for existing blocks (same `localpath` + `blockMD5`); skips already-uploaded blocks (resume support)
- If file exists with different `fileMD5`, prompts `Overwrite existing file? [y/N]` unless `--overwrite`
- After each block APPEND, updates local index immediately (no need to re-sync uploaded blocks)
- **Encrypted folders**: if `--folder` last segment starts with `.`, `filename` and `localpath` are XOR-obfuscated before storing in email body, subject, attachment name, and local DB; `content_type` is set to `"encrypted"`

**Output (success)**:
```
Uploading filename.mp4 → 其他文件夹/教学视频
  [====================] 856/856 blocks (1.67 GB)
Upload complete. fileMD5: 6141da0857ce1d3874fd6928326c6c98
```

**Output (resume)**:
```
Resuming upload (714 blocks already done, 142 remaining) ...
  [====================] 856/856 blocks
Upload complete.
```

**Exit codes**: 0 = success, 1 = error, 3 = overwrite cancelled by user

---

### `mailfs download`

Download a file from a mail folder to a local path.

```
mailfs download --folder <mailfolder> --remote-path <localpath> --output <destpath>
```

| Flag | Description |
|------|-------------|
| `--folder` | Source IMAPS mailbox path |
| `--remote-path` | The `localpath` value as stored in the index (original upload path) |
| `--output` | Local destination path for downloaded file |
| `--resume` | Resume partial download (default: true) |

**Behaviour**:
- Triggers incremental sync on `--folder` before starting
- Verifies all `totalBlocks` are present in index; aborts with error if any missing
- Downloads blocks in order, verifies `blockMD5` per block, verifies `fileMD5` at end
- Writes to a `.tmp` file during download; renames to `--output` on success; deletes `.tmp` on failure
- **Encrypted folders**: if `--folder` last segment starts with `.`, `--remote-path` is XOR-obfuscated before querying the DB (the DB stores obfuscated paths); the downloaded file is written as-is (block bytes are not encrypted)

**Output**:
```
Downloading filename.mp4 ...
  [====================] 856/856 blocks (1.67 GB)
Verified: fileMD5 OK
Saved to: /local/path/filename.mp4
```

**Exit codes**: 0 = success, 1 = error, 4 = integrity check failed

---

### `mailfs list`

List files in a mail folder.

```
mailfs list --folder <mailfolder> [--json]
```

| Flag | Description |
|------|-------------|
| `--folder` | IMAPS mailbox path |
| `--json` | Output JSON (default: human-readable table) |
| `--incomplete` | Include incomplete files (missing blocks) |

**Encrypted folders**: if `--folder` last segment starts with `.`, `local_path` and `filename` values are automatically XOR-decoded before display (the raw DB values are obfuscated hex strings).

**Human-readable output**:
```
Folder: 其他文件夹/教学视频
NAME                                    SIZE        DATE                 STATUS
4-LangChain框架-2-2025-10-15-柏汌.mp4  1.67 GB     2026-04-03 19:35     complete
other-video.mp4                         512 MB      2026-03-10 08:00     complete
partial-file.mp4                        200 MB      2026-04-20 12:00     incomplete (143/200 blocks)
```

**JSON output** (flat list, `--json`):
```json
[
  {
    "file_name": "4-LangChain框架-2-2025-10-15-柏汌.mp4",
    "local_path": "Z:\\BaiduNetdiskDownload\\...\\4-LangChain框架-2-2025-10-15-柏汌.mp4",
    "file_md5": "6141da0857ce1d3874fd6928326c6c98",
    "file_size": 1793355734,
    "total_blocks": 856,
    "present_blocks": 856,
    "complete": true,
    "create_time": "2026-04-03T19:35:42Z",
    "owner": "sunshine",
    "mail_folder": "其他文件夹/教学视频"
  }
]
```

---

### `mailfs delete`

Delete a file (all its blocks) from a mail folder.

```
mailfs delete --folder <mailfolder> --remote-path <localpath>
```

**Behaviour**:
- Triggers incremental sync before deleting
- Prompts `Delete 856 blocks for filename.mp4? [y/N]` (skip with `--yes`)
- Deletes each block email via IMAP UID EXPUNGE, removes index rows

**Output**:
```
Deleted 856 blocks for filename.mp4 from 其他文件夹/教学视频
```

---

### `mailfs dedup check`

Detect duplicate blocks in local index.

```
mailfs dedup check --folder <mailfolder>
```

**Output**:
```
Duplicate blocks found in 其他文件夹/教学视频:
  file_md5=6141da... block=42: 2 copies (UIDs: 10023, 10891)
  file_md5=6141da... block=43: 2 copies (UIDs: 10024, 10892)
Total: 2 duplicate groups, 2 redundant emails
Run `mailfs dedup clean` to remove redundant copies.
```

---

### `mailfs dedup clean`

Delete redundant duplicate blocks.

```
mailfs dedup clean --folder <mailfolder> [--dry-run]
```

| Flag | Description |
|------|-------------|
| `--dry-run` | Show what would be deleted without actually deleting |

**Retention rule**: keep block with earliest `create_time`; on tie, keep lowest `mail_uid` numerically.

**Redirect semantics**: redundant DB rows are **redirected** (mail_uid updated to kept_uid), not deleted. This preserves all path references so different `local_path` values pointing to the same physical block continue to work after cleanup.

**Output**:
```
Removing 2 redundant emails from 其他文件夹/教学视频 ...
  Redirected and deleted UID 10891 (duplicate of block 42, redirected to UID 10023)
  Redirected and deleted UID 10892 (duplicate of block 43, redirected to UID 10024)
Done. 2 emails deleted, 2 redundant blocks redirected.
```

---

### `mailfs serve`

Start the HTTP file server.

```
mailfs serve [--addr <host>] [--port <port>] [--user <username>] [--pass <password>] [--account <name>]
```

| Flag | Default | Description |
|------|---------|-------------|
| `--addr` | `0.0.0.0` | Listen address |
| `--port` | `8080` | Listen port |
| `--user` | (none) | HTTP Basic Auth username (optional) |
| `--pass` | (none) | HTTP Basic Auth password (optional) |
| `--account` | first account | IMAP account to use for downloads |

**Output**:
```
mailfs HTTP server listening on http://0.0.0.0:8080
  GET /api/files?folder=<mailfolder>        — file list (JSON)
  GET /download?folder=<folder>&path=<path> — file download (Range supported)
Press Ctrl+C to stop.
```

---

## Config File Format (`~/.mailfs/config.yaml`)

```yaml
default_account: qq-main

accounts:
  - name: qq-main
    host: imap.qq.com
    port: 993
    username: user@qq.com
    # password stored in OS keychain or prompted at runtime

retry:
  max_attempts: 5
  initial_interval_seconds: 1
  multiplier: 2.0
  max_interval_seconds: 30

default_block_size: 2097152   # 2MB
```
