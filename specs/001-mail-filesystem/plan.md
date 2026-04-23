# Implementation Plan: Mail-Based File System

**Branch**: `001-mail-filesystem` | **Date**: 2026-04-23 | **Spec**: [spec.md](spec.md)  
**Input**: Feature specification from `specs/001-mail-filesystem/spec.md`

---

## Summary

构建命令行工具 `mailfs`（C++17），通过 IMAPS 协议将文件以分块方式存储在标准邮箱中。大文件按固定块大小（默认 2 MB）分割，每块以单附件邮件形式存入指定邮件文件夹，邮件正文携带结构化元数据。本地 SQLite 索引（从邮箱增量同步）支持快速查找。内嵌 HTTP 服务器暴露文件列表（按 `localpath` 层级的 JSON 树）和支持 HTTP Range 的流式下载接口。

---

## Technical Context

**Language/Version**: C++17  
**Build System**: CMake 3.20+，所有依赖通过 `FetchContent` 从源码下载编译，不使用 vcpkg  
**Primary Dependencies**:

| 依赖 | 来源 | 用途 |
|------|------|------|
| libcurl | FetchContent → github.com/curl/curl | IMAPS 客户端，TLS via OpenSSL/Schannel |
| SQLiteCpp | FetchContent → github.com/SRombauts/SQLiteCpp | SQLite C++ wrapper（自带 sqlite3 源码） |
| nlohmann/json | FetchContent → github.com/nlohmann/json | JSON 序列化 |
| yaml-cpp | FetchContent → github.com/jbeder/yaml-cpp | 配置文件解析 |
| Google Test | FetchContent → github.com/google/googletest | 单元/集成测试 |
| cpp-httplib | FetchContent → github.com/yhirose/cpp-httplib | HTTP 服务器，header-only，内置 Range 支持 |
| OpenSSL | `find_package(OpenSSL)` — Linux 系统库；Windows 使用 Schannel（libcurl 内置） | TLS、MD5、Base64 |

**Storage**: SQLite，单文件 `~/.mailfs/index.db`，WAL 模式  
**Testing**: Google Test；环境 A：Greenmail Docker（IMAPS 3993）；环境 B：QQ 邮箱（`-L e2e`）  
**Target Platform**: Linux（GCC 11+）/ Windows 10（MSVC 2022）  
**Project Type**: CLI 工具 + 内嵌 HTTP 服务器  
**Performance Goals**: 文件列表 ≤10 s（100 文件）、HTTP TTFB ≤5 s、列表 API ≤3 s  
**Constraints**: 单二进制分发，无额外运行时依赖  
**Scale/Scope**: 个人使用，邮箱容量视为无限，支持 GB 级大文件分块

---

## Constitution Check

项目 constitution 模板尚未填写，当前无 constitution 门控规则适用。待 constitution 完善后重新评估本节。

---

## Project Structure

### Documentation (this feature)

```text
specs/001-mail-filesystem/
├── plan.md          ← 本文件
├── research.md      ← Phase 0：语言/库/邮件服务器决策
├── data-model.md    ← Phase 1：SQLite schema、C++ struct、MIME 格式
├── quickstart.md    ← Phase 1：构建/配置/测试指南
├── contracts/
│   ├── cli.md       ← Phase 1：CLI 命令契约
│   └── http-api.md  ← Phase 1：HTTP API 契约
└── tasks.md         ← Phase 2（由 /speckit-tasks 生成）
```

### Source Code (repository root)

```text
CMakeLists.txt                    # 含 FetchContent 依赖声明（libcurl、SQLiteCpp、nlohmann/json、yaml-cpp、gtest、cpp-httplib）
cmake/
└── dependencies.cmake            # FetchContent 声明单独文件，供主 CMakeLists.txt include

src/
├── main.cpp                      # CLI 入口，参数解析，子命令分发
│
├── config/
│   ├── config.h
│   └── config.cpp                # 加载/保存 ~/.mailfs/config.yaml，账户管理
│
├── imap/
│   ├── client.h / client.cpp     # IMAPS 连接建立，TLS，认证
│   ├── append.h / append.cpp     # IMAP APPEND（写入带附件邮件）
│   ├── fetch.h  / fetch.cpp      # UID FETCH（按 UID 拉取附件字节）
│   ├── folder.h / folder.cpp     # 文件夹创建/列出（CREATE / LIST）
│   ├── uid_ops.h / uid_ops.cpp   # UID 列表查询、UID EXPUNGE（删除）
│   └── retry.h  / retry.cpp      # 指数退避重试包装器
│
├── mime/
│   ├── builder.h / builder.cpp   # 构建 multipart/mixed MIME 邮件原文
│   └── parser.h  / parser.cpp    # 解析邮件正文元数据（key:value 行）
│
├── store/
│   ├── db.h      / db.cpp        # SQLite open/migrate，WAL 模式
│   ├── block_store.h / block_store.cpp  # block_index 表 CRUD
│   ├── sync_state.h  / sync_state.cpp   # sync_state 表读写
│   └── account_store.h / account_store.cpp
│
├── fs/
│   ├── splitter.h / splitter.cpp # 文件分块，计算 blockMD5 / fileMD5
│   └── merger.h   / merger.cpp   # 块重组为文件，验证 fileMD5
│
├── sync/
│   └── syncer.h / syncer.cpp     # 增量同步：比对 UID，解析正文，upsert 索引
│
├── upload/
│   └── uploader.h / uploader.cpp # 上传编排：分块→APPEND→写索引，断点续传
│
├── download/
│   └── downloader.h / downloader.cpp  # 下载编排：查索引→UID FETCH→合并→校验
│
├── crypto/
│   └── crypto.h                  # XOR 混淆/解混淆（header-only）：xor_encrypt, xor_decrypt, is_encrypted_folder
│
├── dedup/
│   └── dedup.h / dedup.cpp       # 重复块检测（GROUP BY 查询）和删除（保留记录，重定向 UID）
│
└── http/
    ├── server.h       / server.cpp         # HTTP 服务启停，Basic Auth 中间件
    ├── file_list.h    / file_list.cpp       # GET /api/files：构建 JSON 目录树
    └── file_download.h / file_download.cpp # GET /download：Range 解析，块流式传输

tests/
├── integration/                  # 环境 A：Greenmail（localhost:3993）
│   ├── CMakeLists.txt
│   ├── test_upload.cpp
│   ├── test_download.cpp
│   ├── test_sync.cpp
│   ├── test_list.cpp
│   ├── test_delete.cpp
│   ├── test_dedup.cpp
│   └── test_http.cpp             # Range 请求、JSON 树结构验证
└── e2e/                          # 环境 B：QQ 邮箱（ctest -L e2e）
    ├── CMakeLists.txt
    └── test_qq.cpp

docker/
└── greenmail/
    └── docker-compose.test.yml   # Greenmail IMAPS 3993

scripts/
├── start-greenmail.sh            # docker compose up（ctest fixture）
└── stop-greenmail.sh             # docker compose down
```

**Structure Decision**: 单 CMake 项目，`src/` 按职责分模块，`imap/`/`mime/`/`store/`/`fs/` 各自独立可测；`http/` 与业务逻辑解耦，仅依赖 `store/` 和 `imap/`。

---

## Complexity Tracking

当前无 constitution 违例需要说明。
