# Tasks: Mail-Based File System

**Input**: Design documents from `specs/001-mail-filesystem/`  
**Prerequisites**: [plan.md](plan.md) · [spec.md](spec.md) · [data-model.md](data-model.md) · [contracts/cli.md](contracts/cli.md) · [contracts/http-api.md](contracts/http-api.md) · [research.md](research.md)

**Language**: C++17 · CMake 3.20+ · vcpkg  
**Test environments**: Env A = Greenmail Docker (localhost:3993) · Env B = QQ Mail (imap.qq.com:993)

## Format: `[ID] [P?] [Story?] Description`

- **[P]**: Can run in parallel (different files, no blocking dependency)
- **[USn]**: Maps to User Story n from spec.md
- Tests are **mandatory** — spec requires validation in both Env A and Env B

---

## Phase 1: Setup

**Purpose**: 项目骨架、构建系统、测试基础设施

- [X] T001 Create full directory structure per plan.md: `src/`, `tests/integration/`, `tests/e2e/`, `docker/greenmail/`, `scripts/`, `third_party/`
- [X] T002 Create root `CMakeLists.txt` with project declaration, C++17 standard (`set(CMAKE_CXX_STANDARD 17)`), `include(cmake/dependencies.cmake)`, and `add_subdirectory` for `src/` and `tests/`
- [X] T003 [P] Create `cmake/dependencies.cmake` with `FetchContent_Declare` + `FetchContent_MakeAvailable` blocks for all six dependencies: libcurl (github.com/curl/curl, `CURL_USE_SCHANNEL=ON` on Windows / `CURL_USE_OPENSSL=ON` on Linux, disable unused protocols), SQLiteCpp (github.com/SRombauts/SQLiteCpp, `SQLITECPP_RUN_CPPLINT=OFF`), nlohmann/json (github.com/nlohmann/json, `JSON_BuildTests=OFF`), yaml-cpp (github.com/jbeder/yaml-cpp, `YAML_BUILD_SHARED_LIBS=OFF`), cpp-httplib (github.com/yhirose/cpp-httplib, header-only target), googletest (github.com/google/googletest, `gtest_force_shared_crt=ON` on Windows)
- [X] T004 [P] Verify FetchContent build succeeds: add a minimal `src/main.cpp` that includes `<curl/curl.h>`, `<SQLiteCpp/SQLiteCpp.h>`, `<nlohmann/json.hpp>`, `<httplib.h>`, `<yaml-cpp/yaml.h>` and confirm `cmake --build build` completes without errors on both Linux and Windows
- [X] T005 [P] Create `docker/greenmail/docker-compose.test.yml` with Greenmail standalone image, IMAPS port 3993, test user `test:password`
- [X] T006 [P] Create `scripts/start-greenmail.sh` (docker compose up -d + wait-for-port 3993) and `scripts/stop-greenmail.sh` (docker compose down)
- [X] T007 Create `src/main.cpp` CLI skeleton: argument parsing for subcommands (`account`, `sync`, `upload`, `download`, `list`, `delete`, `dedup`, `serve`), `--help`, `--config`, `--account`, `--verbose` global flags; subcommand dispatch stubs returning "not implemented"

**Checkpoint**: `cmake -B build && cmake --build build` 成功，所有依赖自动下载编译；`./mailfs --help` 打印用法

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: 所有 User Story 共用的核心基础设施，必须在任何 Story 开始前完成

**⚠️ CRITICAL**: No user story work can begin until this phase is complete

- [X] T008 Implement IMAPS connection in `src/imap/client.h` / `src/imap/client.cpp`: libcurl handle lifecycle, TLS (CURLOPT_USE_SSL = CURLUSESSL_ALL), credential setup (CURLOPT_USERNAME / CURLOPT_PASSWORD), connection test (IMAP NOOP), error categorisation into retryable vs permanent
- [X] T009 [P] Implement retry wrapper in `src/imap/retry.h` / `src/imap/retry.cpp`: exponential backoff (initial 1 s, ×2, max 30 s, 5 attempts), retry on `CURLE_OPERATION_TIMEDOUT` / `CURLE_COULDNT_CONNECT` / `CURLE_RECV_ERROR`, no retry on `CURLE_LOGIN_DENIED` / `CURLE_SSL_*`
- [X] T010 [P] Implement SQLite initialisation in `src/store/db.h` / `src/store/db.cpp`: open `~/.mailfs/index.db` (create if absent), enable WAL mode (`PRAGMA journal_mode=WAL`), run schema migration to create `block_index`, `sync_state`, `account_config` tables from data-model.md
- [X] T011 [P] Implement account config in `src/config/config.h` / `src/config/config.cpp`: load/save `~/.mailfs/config.yaml` (yaml-cpp), default account resolution; and `src/store/account_store.h` / `src/store/account_store.cpp`: CRUD for `account_config` table
- [X] T012 Implement IMAP folder management in `src/imap/folder.h` / `src/imap/folder.cpp`: CREATE folder (CURLOPT_CUSTOMREQUEST = "CREATE"), LIST mailboxes, check folder existence; wrap all calls with retry wrapper from T009
- [X] T013 [P] Implement UID list query in `src/imap/uid_ops.h` / `src/imap/uid_ops.cpp`: UID SEARCH ALL (returns full UID list for a folder), UID STORE +FLAGS (\Deleted) + EXPUNGE for deletion; wrap with retry
- [X] T014 [P] Implement email body metadata parser in `src/mime/parser.h` / `src/mime/parser.cpp`: parse raw email body text into `EmailBodyMeta` struct (split on `\n`, tokenise on first `:`), decode `subject` field into filename (curl_easy_unescape), content_type, block_index, total_blocks
- [X] T015 Implement `block_index` table CRUD in `src/store/block_store.h` / `src/store/block_store.cpp`: `upsert(BlockRecord)`, `get_blocks(folder, path) → vector<BlockRecord>` sorted by block_index (1-based), `list_files(folder)`, `remove_by_uid(uid)`, `redirect_uid(folder, old_uid, new_uid)`, `find_duplicates(folder)` using `COUNT(DISTINCT mail_uid) > 1`; UNIQUE constraint is `(mail_folder, local_path, block_index)`
- [X] T016 [P] Implement `sync_state` table CRUD in `src/store/sync_state.h` / `src/store/sync_state.cpp`: `get_last_uid(folder)`, `set_last_uid(folder, uid)`, `update_synced_at(folder)`
- [X] T017 Wire `mailfs account add` command in `src/main.cpp`: parse `--name`, `--host`, `--port`, `--user`; prompt for password without echo; call `AccountStore::insert`; print confirmation

**Checkpoint**: `mailfs account add` succeeds; DB file created at `~/.mailfs/index.db`; Greenmail container starts on port 3993

---

## Phase 3: User Story 1 — 上传文件 (Priority: P1) 🎯 MVP

**Goal**: 将本地文件分块后以 IMAPS APPEND 方式写入邮件文件夹，支持断点续传

**Independent Test**: 上传任意文件到 Greenmail 指定文件夹，验证文件夹中出现正确数量的邮件，每封邮件含正确元数据和附件，fileMD5/blockMD5 校验通过（Env A + Env B 均通过）

- [X] T018 Implement MIME email builder in `src/mime/builder.h` / `src/mime/builder.cpp`: construct raw MIME string for `multipart/mixed` email with text/plain metadata body and base64-encoded binary attachment (use `EVP_EncodeBlock` from OpenSSL); encode filename in subject via `curl_easy_escape`
- [X] T019 [P] Implement IMAP APPEND in `src/imap/append.h` / `src/imap/append.cpp`: write raw MIME string to specified IMAPS folder via `CURLOPT_UPLOAD` + folder URL, capture assigned UID from `APPENDUID` response; wrap with retry
- [X] T020 [P] Implement file splitter in `src/fs/splitter.h` / `src/fs/splitter.cpp`: read file in `blockSize` chunks, compute `blockMD5` per chunk (OpenSSL `EVP_md5`), compute `fileMD5` over full file, return `vector<Block>` with index, bytes, md5; default blockSize = 2 097 152 bytes
- [X] T021 Implement upload orchestrator in `src/upload/uploader.h` / `src/upload/uploader.cpp`: split file (T020) → for each block check index for existing `blockMD5` (resume) → build MIME (T018) → APPEND (T019) → upsert `BlockStore` immediately; detect filename conflict (same local_path, different fileMD5) → prompt overwrite
- [X] T022 Wire `mailfs upload` CLI command in `src/main.cpp`: parse `--folder`, `--block-size`, `--overwrite`, positional `<localpath>`; call `Uploader::upload`; display per-block progress `[==] N/total`
- [X] T023 [P] Write integration test for upload in `tests/integration/test_upload.cpp` (Env A): connect to Greenmail, upload 10 MB test file, assert correct block count in folder, assert each email body parses to valid `EmailBodyMeta`, assert fileMD5 matches; also test resume (interrupt at block 3, re-upload, verify no duplicate blocks)

**Checkpoint**: `mailfs upload --folder INBOX /path/to/file` succeeds against Greenmail and QQ Mail; test_upload passes on Env A; manual smoke test on Env B

---

## Phase 4: User Story 2 — 下载文件 (Priority: P1)

**Goal**: 从邮件文件夹中按 local_path 检索所有块，重组为完整文件，逐块校验 MD5

**Independent Test**: 在邮箱中预置完整块集合，执行下载，校验本地文件 fileMD5 与元数据一致（Env A + Env B）

- [X] T024 Implement UID FETCH attachment in `src/imap/fetch.h` / `src/imap/fetch.cpp`: issue `UID FETCH <uid> BODY[2]` via libcurl to retrieve raw attachment bytes (base64-decode via `EVP_DecodeBlock`); wrap with retry; return `vector<uint8_t>`
- [X] T025 Implement file merger in `src/fs/merger.h` / `src/fs/merger.cpp`: accept sorted `vector<BlockRecord>`, fetch each attachment (T024), verify `blockMD5` per block, write to `.tmp` destination file; after all blocks verify `fileMD5`; on success rename `.tmp` → final path; on failure delete `.tmp`
- [X] T026 Implement download orchestrator in `src/download/downloader.h` / `src/download/downloader.cpp`: trigger incremental sync (T029, use stub if not yet done), query `BlockStore::query_by_local_path`, verify `present_blocks == total_blocks` (abort with error if incomplete), call `Merger::merge`; support resume (skip blocks already written to `.tmp`)
- [X] T027 Wire `mailfs download` CLI command in `src/main.cpp`: parse `--folder`, `--remote-path`, `--output`; call `Downloader::download`; display per-block progress
- [X] T028 [P] Write integration test for download in `tests/integration/test_download.cpp` (Env A): upload known file, download it, assert fileMD5 matches; test incomplete file error (remove one block email, assert download aborts); test resume (partial `.tmp` present)

**Checkpoint**: `mailfs upload` + `mailfs download` round-trip produces byte-identical file; test_download passes Env A; smoke test Env B

---

## Phase 5: User Story 4 — 同步邮箱目录到本地索引 (Priority: P2)

**Goal**: 扫描邮件文件夹所有邮件，解析正文元数据入库；支持增量同步（仅处理新 UID）

**Independent Test**: 预置若干块邮件，执行 sync，验证 block_index 表中每封邮件的 UID 和所有元数据字段均正确入库（Env A + Env B）

- [X] T029 Implement incremental syncer in `src/sync/syncer.h` / `src/sync/syncer.cpp`: fetch full UID list from folder (T013), diff against `SyncState::get_last_uid`, for each new UID fetch email body text (IMAP FETCH BODY[1]), parse with `MimeParser` (T014), upsert `BlockStore` (T015), skip emails with parse errors (log warning), update `sync_state` after each batch
- [X] T030 Wire `mailfs sync` CLI command in `src/main.cpp`: parse `--folder`, `--full` (reset sync_state before run); call `Syncer::sync`; print summary (new / skipped / warnings)
- [X] T031 [P] Write integration test for sync in `tests/integration/test_sync.cpp` (Env A): APPEND 5 test block emails to Greenmail, run sync, assert 5 rows in block_index with correct fields; run sync again (no new emails), assert 0 new rows; append 2 more, run sync, assert 2 new rows (incremental)

**Checkpoint**: `mailfs sync` populates DB from Greenmail; `mailfs download` now works end-to-end using the synced index

---

## Phase 6: User Story 3 — 浏览文件列表与目录结构 (Priority: P2)

**Goal**: 列出指定文件夹内所有文件（按 fileMD5 聚合），显示名称/大小/时间；支持 JSON 和人类可读两种输出

**Independent Test**: 在文件夹中存储若干文件的块邮件，执行 list，验证每个文件只出现一条记录，元数据准确，incomplete 文件可标注（Env A + Env B）

- [X] T032 Implement file list aggregation in `src/store/block_store.cpp`: add `list_files(folder, include_incomplete) → vector<FileInfo>` — GROUP BY `(file_md5, local_path)`, compute `present_blocks`, set `complete = (present_blocks == total_blocks)`, sort by `create_time` DESC
- [X] T033 Wire `mailfs list` CLI command in `src/main.cpp`: parse `--folder`, `--json`, `--incomplete`; auto-trigger incremental sync; call `BlockStore::list_files`; render as ASCII table or JSON array per contracts/cli.md
- [X] T034 [P] Write integration test for list in `tests/integration/test_list.cpp` (Env A): upload 3 files (including one partial), sync, assert list returns 3 entries with correct metadata; assert partial file marked incomplete; assert `--json` output parses as valid JSON array

**Checkpoint**: `mailfs list --folder X` shows correct file table; `mailfs list --json` produces valid JSON

---

## Phase 7: User Story 5 — 删除文件 (Priority: P3)

**Goal**: 按 local_path 删除文件的所有块邮件，并清除数据库记录

**Independent Test**: 上传文件后删除，验证邮箱文件夹中对应邮件全部消失，block_index 记录全部清除（Env A + Env B）

- [X] T035 Complete UID EXPUNGE implementation in `src/imap/uid_ops.cpp` (stub was created in T013): issue `UID STORE <uid> +FLAGS (\Deleted)` then `EXPUNGE` for a set of UIDs; handle missing UIDs gracefully (already deleted remotely → just remove from DB)
- [X] T036 Wire `mailfs delete` CLI command in `src/main.cpp`: parse `--folder`, `--remote-path`, `--yes`; auto-trigger sync; query blocks; prompt confirmation unless `--yes`; call `UidOps::expunge_batch` for all UIDs, then `BlockStore::remove_by_file_md5`; print deleted count
- [X] T037 [P] Write integration test for delete in `tests/integration/test_delete.cpp` (Env A): upload file, sync, delete, sync again, assert 0 blocks remain in index and 0 matching emails in folder; test delete of nonexistent file returns error

**Checkpoint**: `mailfs delete` removes all emails and DB rows; verified in Greenmail and QQ Mail

---

## Phase 8: User Story 6 — HTTP 服务对外提供文件下载 (Priority: P2)

**Goal**: 启动 HTTP 服务，暴露 `/api/files`（JSON 目录树）和 `/download`（Range 流式下载）

**Independent Test**: 启动服务后，curl 请求文件列表返回正确 JSON 树；`curl -C -` 断点续传验证 206 响应，内容与原文件字节一致（Env A + Env B）

- [X] T038 Implement HTTP server foundation in `src/http/server.h` / `src/http/server.cpp`: initialise `httplib::Server`, optional Basic Auth middleware (check `Authorization` header against configured user/pass, return 401 if mismatch), graceful shutdown on SIGINT/SIGTERM, thread-pool size configurable
- [X] T039 [P] Implement `/api/files` handler in `src/http/file_list.h` / `src/http/file_list.cpp`: trigger incremental sync on target folder, query `BlockStore::list_files`, build nlohmann/json tree by splitting `local_path` into directory hierarchy (each path component = nested `directory` node, leaf = `file` node with `local_path`, `file_size`, `download_url`, `file_md5`, `complete`, `create_time`, `owner`); serialise and return `application/json`
- [X] T040 [P] Implement `/download` handler in `src/http/file_download.h` / `src/http/file_download.cpp`: parse `folder` + `path` query params, query block records, check completeness (return 409 if incomplete), parse `Range` header into `RangeRequest` (compute `start_block = start / block_size`, `byte_skip = start % block_size`), fetch blocks sequentially via `imap::Fetcher`, verify `blockMD5` per block, stream bytes to response; set `Content-Range` + 206 for Range requests, 200 for full download; abort and close on client disconnect; return 416 if Range start ≥ fileSize
- [X] T041 Wire `mailfs serve` CLI command in `src/main.cpp`: parse `--addr`, `--user`, `--pass`; construct and start HTTP server; block until shutdown signal
- [X] T042 [P] Write integration test for HTTP server in `tests/integration/test_http.cpp` (Env A): start HTTP server against Greenmail index, assert `/api/files` returns valid JSON tree with correct hierarchy; assert full download (200) produces correct MD5; assert Range request (206) returns correct byte range from mid-file; assert unknown file returns 404; assert incomplete file returns 409; assert wrong credentials return 401

**Checkpoint**: `mailfs serve` running; `curl http://localhost:8080/api/files?folder=X` returns JSON tree; `curl -C - http://localhost:8080/download?...` resumes partial download correctly

---

## Phase 9: User Story 7 — 重复块检测与删除 (Priority: P3)

**Goal**: 检测本地索引中同一文件相同块索引存在多个邮件 UID 的情况，并删除冗余副本

**Independent Test**: 手动为同一文件同一块索引 APPEND 两封邮件，sync 后运行 dedup check，验证检测到冗余；dedup clean 后验证仅保留最早的一封，DB 记录一致（Env A + Env B）

- [X] T043 Implement duplicate detector in `src/dedup/dedup.h` / `src/dedup/dedup.cpp`: SQL query `SELECT file_md5, block_index, COUNT(*), GROUP_CONCAT(mail_uid||':'||create_time) FROM block_index WHERE mail_folder=? GROUP BY file_md5, block_index HAVING COUNT(*)>1`; parse results into `DuplicateGroup` structs (fileMD5, blockIndex, list of {uid, createTime})
- [X] T044 Implement duplicate cleaner in `src/dedup/dedup.cpp`: for each group sort by `create_time` ASC then `mail_uid` ASC, keep first (`kept_uid`); for each redundant UID: call `BlockStore::redirect_uid(folder, old_uid, kept_uid)` to UPDATE rows (not delete), then expunge via `UidOps`; return count of deleted emails. Detection query uses `COUNT(DISTINCT mail_uid) > 1` to avoid re-detecting already-redirected groups.
- [X] T045 Wire `mailfs dedup check` and `mailfs dedup clean` CLI commands in `src/main.cpp`: parse `--folder`, `--dry-run` (clean only); auto-trigger sync before check; print duplicate report; for clean print deleted count per group
- [X] T046 [P] Write integration test for dedup in `tests/integration/test_dedup.cpp` (Env A): APPEND same block email twice to Greenmail, sync, assert `dedup check` returns 1 duplicate group with 2 UIDs; run `dedup clean`, assert 1 email remains in folder, 1 row in block_index; assert kept UID is the one with earlier create_time

**Checkpoint**: `mailfs dedup check` finds duplicates; `mailfs dedup clean` removes them; verified in Greenmail and QQ Mail

---

## Phase 10: Polish & Cross-Cutting Concerns (original scope)

**Purpose**: 完善跨功能点的共用能力和测试基础设施

- [X] T047 [P] Add CMake ctest fixtures in `CMakeLists.txt` for Env A: `FIXTURES_SETUP` calls `scripts/start-greenmail.sh`, `FIXTURES_CLEANUP` calls `scripts/stop-greenmail.sh`; tag all integration tests with `LABELS integration`; add `ctest --preset integration` preset to `CMakePresets.json`
- [X] T048 [P] Create Environment B test binary in `tests/e2e/test_qq.cpp`: same test scenarios as integration tests but target `imap.qq.com:993`; read `QQ_IMAP_USER`, `QQ_IMAP_PASS`, `QQ_TEST_FOLDER` from environment; auto-cleanup all test emails from folder after each test case; tag with `LABELS e2e`
- [X] T049 [P] Implement shared progress display utility in `src/util/progress.h`: simple `ProgressBar` class rendering `[====>    ] N/total (X MB/s)` to stderr; use in `Uploader`, `Downloader`, and `Syncer`
- [X] T050 [P] Add `Content-Disposition` filename encoding in `src/http/file_download.cpp`: use RFC 5987 `filename*=UTF-8''<percent-encoded>` for non-ASCII filenames in download response header
- [X] T051 Wire `--verbose` global flag throughout: when set, print each libcurl request URL, each DB query, and each retry attempt to stderr
- [X] T052 Validate `quickstart.md` end-to-end: follow all steps against a clean build environment, fix any discrepancies between documented commands and actual CLI behaviour

---

## Phase 11: User Story 8 — 加密文件夹模式 (Priority: P3)

**Goal**: 文件夹名最后一段以 `.` 开头时，自动对 filename/localpath 元数据进行 XOR 混淆存储；CLI 和 HTTP 接口自动解混淆后展示

**Independent Test**: 上传文件到 `.`-prefix 文件夹，验证邮件主题为 hex 混淆串；`list` 显示原始文件名；`download` 可正常下载并通过 fileMD5 校验（Env A + Env B）

- [X] T053 [P] Implement XOR obfuscation in `src/crypto/crypto.h` (header-only): `xor_encrypt(text) → hex`, `xor_decrypt(hex) → text` (with UTF-8 validation fallback), `is_encrypted_folder(folder) → bool` (checks if last path segment starts with `.`); key = `{0xa3,0x5f,0xe1,0x7c,0x92,0x4b,0xd8,0x06,0xf7,0x31,0x6e,0xb4}`
- [X] T054 Wire encryption into `src/upload/uploader.cpp`: detect `is_encrypted_folder`, obfuscate `filename` and `local_path` before building MIME body/subject and writing DB record; set `content_type = "encrypted"`; use obfuscated path as resume-check lookup key
- [X] T055 Wire decryption into `src/main.cpp` (`cmd_download`, `cmd_list`, `cmd_delete`): encrypt remote_path for DB lookup when folder is encrypted; decrypt `local_path`/`filename` before display in `list`
- [X] T056 Wire decryption into `src/http/server.cpp`: in `/api/files` handler decrypt `local_path`, `filename`, `name` fields before JSON serialisation for encrypted folders; in `/download` handler encrypt `path` query param before DB lookup
- [X] T057 Add `--chunk-size` flag to `mailfs upload` in `src/main.cpp`; parse and pass to `UploadOptions::chunk_size`; default 2097152

---

## Dependencies & Execution Order

### Phase Dependencies

- **Phase 1 (Setup)**: No dependencies — start immediately
- **Phase 2 (Foundational)**: Depends on Phase 1 — **blocks all user stories**
- **Phase 3 (US1 Upload)**: Depends on Phase 2
- **Phase 4 (US2 Download)**: Depends on Phase 2; benefits from Phase 3 (upload needed to create test data)
- **Phase 5 (US4 Sync)**: Depends on Phase 2; should be completed before Phase 6/8 use it
- **Phase 6 (US3 List)**: Depends on Phase 5 (sync) and Phase 3/4 (upload/download for test data)
- **Phase 7 (US5 Delete)**: Depends on Phase 5 (sync) and Phase 3 (upload for test data)
- **Phase 8 (US6 HTTP)**: Depends on Phase 5 (sync), Phase 6 (list), Phase 4 (download logic)
- **Phase 9 (US7 Dedup)**: Depends on Phase 5 (sync) and Phase 7 (expunge from T035)
- **Phase 10 (Polish)**: Depends on all story phases complete

### Practical Sequencing (single developer)

```
Phase 1 → Phase 2 → Phase 3 (US1) → Phase 4 (US2)
                  → Phase 5 (US4) → Phase 6 (US3)
                                  → Phase 7 (US5)
                                  → Phase 8 (US6)
                                  → Phase 9 (US7)
                                  → Phase 10
```

### Parallel Opportunities

```bash
# Phase 1 — run all in parallel after T001:
T003 T004 T005 T006  # vcpkg.json, httplib, greenmail docker, scripts

# Phase 2 — after T008 connection is done, run in parallel:
T009 T010 T011 T013 T014 T016  # retry, DB, config, uid_ops, mime parser, sync_state

# Phase 3 — after T008:
T018 T019 T020  # mime builder, imap append, splitter — all independent

# Phase 8 — after T038 server is set up:
T039 T040  # /api/files and /download handlers — different files
```

---

## Parallel Example: Phase 3 (US1 Upload)

```
After T008 (IMAP client) is complete:

Parallel:
  Task T018: Build MIME email in src/mime/builder.cpp
  Task T019: Implement IMAP APPEND in src/imap/append.cpp
  Task T020: Implement file splitter in src/fs/splitter.cpp

Then sequential:
  Task T021: Upload orchestrator (depends on T018, T019, T020)
  Task T022: Wire CLI command (depends on T021)
  Task T023: Integration test (depends on T022)
```

---

## Implementation Strategy

### MVP First (Upload + Download only)

1. Complete Phase 1: Setup
2. Complete Phase 2: Foundational (**blocks everything**)
3. Complete Phase 3: Upload (US1) → validate against Greenmail + QQ Mail
4. Complete Phase 4: Download (US2) → validate round-trip fileMD5
5. **STOP and VALIDATE**: Full upload → sync → download round-trip on both Env A and Env B
6. Ship MVP

### Incremental Delivery

| Step | Deliverable | Validation |
|------|------------|------------|
| After Phase 3+4 | Upload + Download CLI | fileMD5 round-trip on Env A + B |
| + Phase 5+6 | Sync + List | `mailfs list` shows correct file table |
| + Phase 7 | Delete | Files removed from mailbox and DB |
| + Phase 8 | HTTP server | curl Range download + JSON tree |
| + Phase 9 | Dedup | Duplicate cleanup verified |
| + Phase 10 | Polish | QQ Mail e2e suite passes |

---

## Notes

- `[P]` tasks touch different files — no read/write conflicts, safe to run in parallel
- `[USn]` maps each task to its user story for traceability
- Integration tests (Env A) are mandatory per spec; run `ctest -L integration` after each phase
- Env B (QQ Mail) tests run separately: `ctest -L e2e` with QQ credentials in environment
- Env B test folder must be dedicated and empty; tests auto-clean after each run
- Commit after each completed phase checkpoint
- Do not start Phase 3+ until Phase 2 checkpoint passes (DB opens, IMAP connects)
