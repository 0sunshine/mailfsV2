# Research: Mail-Based File System

**Phase**: 0 — Pre-Design Research  
**Date**: 2026-04-23  
**Feature**: [spec.md](spec.md)

---

## Decision 1: Programming Language

**Decision**: C++17

**Rationale**:
- User requirement. C++17 is widely supported on MSVC 2019+, GCC 7+, Clang 5+, covering both Windows 10 and Linux targets.
- Single statically-linked binary achievable with `-static` (Linux) or MSVC static runtime.
- Rich ecosystem of mature C libraries (libcurl, SQLite, OpenSSL) with good C++ wrappers.

**Build system**: CMake 3.20+  
**Package management**: CMake `FetchContent` — 所有依赖从源码下载并编译，无需 vcpkg 或系统包管理器（OpenSSL 除外，见下）。

---

## Decision 2: IMAPS Client Library

**Decision**: **libcurl** (IMAP protocol handler, TLS via OpenSSL/Schannel)

**Rationale**:
- libcurl supports IMAPS natively (`imaps://` scheme, TLS via OpenSSL on Linux, Schannel on Windows).
- Covers all required operations:
  - `CURLOPT_UPLOAD` + `imaps://host/FOLDER` → IMAP APPEND (write email with attachment)
  - `CURLOPT_CUSTOMREQUEST = "UID FETCH"` → fetch specific email by UID
  - `CURLOPT_CUSTOMREQUEST = "UID STORE +FLAGS (\Deleted)"` + EXPUNGE → delete
  - `CURLOPT_CUSTOMREQUEST = "LIST"` → folder listing
  - `CURLOPT_CUSTOMREQUEST = "CREATE"` → create folder
- 通过 CMake FetchContent 从 `https://github.com/curl/curl` 拉取源码编译；同一套 API 在 Windows 和 Linux 上一致。
- TLS certificate validation enforced by default; configurable via `CURLOPT_SSL_VERIFYPEER`.

**Alternatives rejected**:
- VMime: Full MIME+IMAP C++ library, but poor Windows build support and less active maintenance.
- POCO Net `IMAPClientSession`: Lacks full UID operation support needed for our index model.
- Boost.Asio raw socket: Too low-level; would require implementing the IMAP protocol from scratch.

**Retry/Backoff**: Custom `ImapRetry` wrapper — catches `CURLE_OPERATION_TIMEDOUT`, `CURLE_COULDNT_CONNECT`, `CURLE_RECV_ERROR` and retries with exponential backoff (initial 1 s, multiplier 2×, max 5 attempts, max interval 30 s). Auth failures (`CURLE_LOGIN_DENIED`) and TLS errors (`CURLE_SSL_*`) are not retried.

---

## Decision 3: MIME Construction and Parsing

**Decision**: Manual MIME construction (no external MIME library)

**Rationale**:
- Our email format is fixed and simple: `multipart/mixed` with exactly two parts — a `text/plain` metadata body and one `application/octet-stream` attachment (base64-encoded block bytes).
- Manual construction keeps dependencies minimal and avoids VMime's complex build.
- Base64 encoding: use OpenSSL's `EVP_EncodeBlock` (already a transitive dependency of libcurl).
- MD5: use OpenSSL's `EVP_MD_CTX` with `EVP_md5()`.

**Parsing**: Split email body on newlines, tokenize on first `:` per line — ~30 lines of code.

---

## Decision 4: HTTP Server

**Decision**: **cpp-httplib** (header-only, single `httplib.h`)

**Rationale**:
- Header-only — zero build complexity, no extra CMake targets.
- Native HTTP Range support: `svr.Get("/download", handler)` receives a `Request` with `has_header("Range")` and `get_header_value("Range")`; `Response` can set `Content-Range` and status 206.
- Blocking request handlers run in a thread pool → concurrent downloads work out of the box.
- TLS support via OpenSSL (`CPPHTTPLIB_OPENSSL_SUPPORT`) if HTTPS is needed later.
- Cross-platform; works on Windows (Winsock2) and Linux.

**Alternatives rejected**:
- Crow: More features but requires Boost or Asio, heavier dependency tree.
- Drogon: Async but complex setup; overkill for a personal-use server.

**Range Implementation**:
1. Parse `Range: bytes=N-M` header in download handler.
2. Compute `startBlock = N / blockSize`, `byteSkip = N % blockSize`.
3. Fetch block `startBlock` via IMAP UID FETCH, skip first `byteSkip` bytes, write remainder to response.
4. Continue fetching blocks until range satisfied or EOF.
5. Set `Content-Range: bytes N-end/fileSize`, status 206.

---

## Decision 5: Local Index Database

**Decision**: **SQLiteCpp** (C++ wrapper over sqlite3)

**Rationale**:
- Thin RAII wrapper — `SQLite::Database`, `SQLite::Statement` prevent resource leaks.
- 通过 FetchContent 从 `https://github.com/SRombauts/SQLiteCpp` 拉取，自带 sqlite3 源码，无需系统安装 SQLite。
- WAL mode enabled at open time for concurrent reads (HTTP server reads) during sync writes.
- Raw sqlite3 C API available as fallback for performance-critical bulk inserts.

---

## Decision 6: JSON Serialization

**Decision**: **nlohmann/json** (header-only)

**Rationale**:
- Single header `nlohmann/json.hpp`, zero build overhead.
- 通过 FetchContent 从 `https://github.com/nlohmann/json` 拉取，只需 include 一个头文件。
- Intuitive `json j; j["key"] = value;` API.
- Used only for the HTTP `/api/files` response tree builder.

---

## Decision 7: Testing Framework

**Decision**: **Google Test (gtest)**

**Rationale**:
- Industry standard, well-supported in CMake via `FetchContent` from `https://github.com/google/googletest`.
- `TEST_F` fixtures cleanly encapsulate Greenmail setup/teardown per suite.
- Works on Windows and Linux.

**Greenmail integration (Env A)**:
- A CMake `ctest` fixture runs `scripts/start-greenmail.sh` (docker compose up) before the integration test suite and `scripts/stop-greenmail.sh` after.
- Tests connect to `imaps://localhost:3993` with test credentials `test:password`.
- No `testcontainers-cpp` needed — shell scripts keep it simple.

---

## Decision 8: Environment B — QQ Mail

**Connection details** (same as Go research):
- IMAPS: `imap.qq.com:993`
- Auth: username (`xxx@qq.com`) + 授权码 (authorization code, not login password)
- Standard RFC 3501 including IMAP APPEND is supported
- Env B tests: separate CMake target (`mailfs_e2e`), reads `QQ_IMAP_USER` / `QQ_IMAP_PASS` / `QQ_TEST_FOLDER` from environment; cleans up test emails after each run

---

## Decision 9: Block Index — Subject Field Block Numbering

**Decision**: **1-based** block index

`subject` field format: `{url-encoded-filename}/{contentType}/{blockIndex}-{totalBlocks}`  
Example (last block of 856-block file): `filename.mp4/plain/856-856`  
Example (first block): `filename.mp4/plain/1-856`

**Rationale**: Actual IMAP messages observed in production use 1-based numbering (e.g. `714-856` for the 714th block in a 856-block file). The DB `block_index` column is also 1-based; the HTTP Range `startBlock` computation uses `(offset / block_size) + 1` to convert byte offset to block index.

---

## Decision 10: Encrypted Folder Metadata Obfuscation

**Decision**: XOR obfuscation with a fixed 12-byte key, activated by folder naming convention

**Mechanism**:
- Trigger: if the last path segment of the IMAP folder starts with `.` (e.g. `其他文件夹/.private`)
- Key: `{0xa3,0x5f,0xe1,0x7c,0x92,0x4b,0xd8,0x06,0xf7,0x31,0x6e,0xb4}` (12 bytes, cycling XOR)
- `xor_encrypt(text)`: XOR each byte, output lowercase hex string
- `xor_decrypt(hex)`: parse hex, XOR each byte, validate UTF-8; returns original hex string on invalid UTF-8 (graceful degradation for emails encrypted with a different key)
- Fields obfuscated: `filename`, `local_path` (in email body, Subject header, attachment name, and DB)
- `content_type` field: `"encrypted"` (vs `"plain"` for normal folders)
- Block bytes are **not** encrypted; only metadata is obfuscated

**Rationale**:
- Prevents file names from appearing in plaintext in email subjects on the mail server
- Simple, zero-dependency (no OpenSSL required for the obfuscation itself)
- Opt-in via folder naming convention — no configuration changes needed
- Graceful degradation: emails encrypted with a different key decode to hex output rather than crashing

**Alternatives rejected**:
- AES-256-GCM on metadata: would require key management infrastructure
- Encrypting block bytes: unacceptable performance overhead and complexity
- Separate config flag: naming convention is simpler and self-documenting
