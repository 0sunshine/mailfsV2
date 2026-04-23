# mailfs

基于 IMAP 协议的邮箱文件系统。将任意文件分块编码为 MIME 邮件附件存储在邮箱中，支持上传、下载、列表、删除、断点续传和 HTTP 流式下载。

## 原理

每个文件被切分为若干块（默认 2 MB/块），每块作为一封邮件的附件存入指定 IMAP 文件夹。邮件正文记录文件元数据（MD5、块号、文件大小等），本地 SQLite 数据库（`~/.mailfs/index.db`）维护块索引，用于快速查找和断点续传。

邮件正文格式示例：

```
subject:video.mp4/plain/3-50
filemd5:6141da0857ce1d3874fd6928326c6c98
blockmd5:de4243a2904e3882e5c2fadc47f7f15f
filesize:104857600
blocksize:2097152
createtime:2026-04-23T10:00:00Z
owner:user@example.com
localpath:/data/video.mp4
mailfolder:mailfs/videos
```

---

## 编译

### 依赖

| 工具 | 最低版本 | 说明 |
|------|---------|------|
| CMake | 3.20 | 构建系统 |
| C++ 编译器 | C++17 | MSVC 2019+、GCC 10+、Clang 12+ |
| Git | 任意 | 用于 FetchContent 下载依赖 |
| 网络连接 | — | 首次构建时自动拉取以下库 |

首次构建会自动通过 CMake `FetchContent` 下载：

- **libcurl 8.12.1** — IMAP 通信（Windows 使用 Schannel TLS，Linux/macOS 使用 OpenSSL）
- **SQLiteCpp 3.3.2** — SQLite ORM 封装
- **nlohmann/json 3.11.3** — JSON 序列化
- **yaml-cpp 0.8.0** — 配置文件解析
- **cpp-httplib 0.18.5** — 内嵌 HTTP 服务器（header-only）
- **GoogleTest 1.15.2** — 单元/集成测试

### Windows（MSVC）

```bat
git clone <repo_url>
cd mailfsV2

cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

编译产物：`build\src\Release\mailfs.exe`

> 提示：首次 cmake 配置需要联网下载依赖，约需 3–5 分钟。

### Linux / macOS

```bash
git clone <repo_url>
cd mailfsV2

# Linux 额外需要 OpenSSL 开发包
# Ubuntu/Debian: sudo apt install libssl-dev
# macOS (Homebrew): brew install openssl

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

编译产物：`build/src/mailfs`

### 运行测试

```bash
# 单元测试
./build/tests/unit/mailfs_unit_tests

# 集成测试（需要真实 IMAP 账号，见 tests/integration/README）
./build/tests/integration/mailfs_integration_tests
```

---

## 配置

首次运行任意命令时会自动创建 `~/.mailfs/config.yaml`：

```yaml
db_path: ~/.mailfs/index.db

retry:
  max_attempts: 5
  initial_interval_seconds: 1.0
  multiplier: 2.0
  max_interval_seconds: 30.0

accounts: []
```

所有路径支持 `~` 展开。`retry` 为指数退避重试配置，适用于网络抖动场景。

---

## 快速上手

### 第一步：添加邮箱账号

以 QQ 邮箱为例（其他支持 IMAP 的邮箱同理）：

```bash
mailfs account add --name qq --host imap.qq.com --port 993 --user yourname@qq.com
```

执行后提示输入**授权码**（非登录密码）。授权码在邮箱设置 → POP3/IMAP/SMTP 中开启并获取。密码以明文存储在 `~/.mailfs/config.yaml`，请注意文件权限。

多账号时通过 `--account <name>` 指定，省略则使用第一个账号。

---

## 命令参考

### account add — 添加账号

```bash
mailfs account add --name <名称> --host <IMAP服务器> [--port <端口>] --user <邮箱地址>
```

| 参数 | 默认值 | 说明 |
|------|--------|------|
| `--name` | — | 账号标识，供其他命令的 `--account` 引用 |
| `--host` | — | IMAP 服务器地址 |
| `--port` | `993` | IMAP over SSL 端口 |
| `--user` | — | 邮箱地址 |

执行后交互式输入授权码（不回显）。

```bash
# 示例
mailfs account add --name qq --host imap.qq.com --user foo@qq.com
mailfs account add --name 163 --host imap.163.com --port 993 --user bar@163.com
```

---

### upload — 上传文件

```bash
mailfs upload --folder <文件夹> [--account <账号>] [--chunk-size <字节数>] <文件路径>
```

| 参数 | 默认值 | 说明 |
|------|--------|------|
| `--folder` | — | 目标 IMAP 文件夹（不存在时自动创建） |
| `--account` | 第一个账号 | 使用的账号名称 |
| `--chunk-size` | `2097152`（2 MB） | 每块字节数，建议不超过邮件附件大小限制（一般 38 MB） |
| `<文件路径>` | — | 本地文件的绝对或相对路径，支持中文路径 |

断点续传：上传中断后重新执行同一命令，已上传的块会自动跳过。

```bash
# 上传到 IMAP 文件夹 "mailfs/videos"，使用默认 2 MB 分块
mailfs upload --folder "mailfs/videos" /data/movie.mp4

# 使用 4 MB 分块（减少邮件数量，适合大文件）
mailfs upload --folder "mailfs/videos" --chunk-size 4194304 /data/movie.mp4

# 上传中文路径文件
mailfs upload --folder "其他文件夹/教学视频" "D:/下载/教程.mp4"
```

---

### download — 下载文件

```bash
mailfs download --folder <文件夹> --remote-path <远程路径> --output <本地输出路径> [--account <账号>]
```

| 参数 | 说明 |
|------|------|
| `--folder` | 文件所在 IMAP 文件夹 |
| `--remote-path` | 上传时的本地路径（即 `local_path`，作为文件唯一键） |
| `--output` | 下载后保存到哪个路径 |

断点续传：每块下载后缓存到 `<输出路径>.parts/<块号>.bin`，中断后重启自动复用已缓存的块，成功合并后自动清理缓存目录。

```bash
mailfs download \
  --folder "mailfs/videos" \
  --remote-path /data/movie.mp4 \
  --output /tmp/movie_downloaded.mp4
```

---

### list — 列出文件

```bash
mailfs list --folder <文件夹> [--account <账号>] [--json]
```

执行前会自动同步（`sync`）该文件夹的最新邮件索引。

```bash
# 文本格式
mailfs list --folder "mailfs/videos"
# 输出示例：
# /data/movie.mp4  (104857600 bytes, 50 blocks)

# JSON 格式（适合脚本处理）
mailfs list --folder "mailfs/videos" --json
```

JSON 输出字段：`local_path`、`filename`、`file_md5`、`file_size`、`total_blocks`、`create_time`、`owner`。

---

### delete — 删除文件

```bash
mailfs delete --folder <文件夹> --remote-path <远程路径> [--account <账号>]
```

将该文件的所有块邮件从 IMAP 中删除，并清除本地索引。

```bash
mailfs delete --folder "mailfs/videos" --remote-path /data/movie.mp4
```

---

### sync — 手动同步索引

```bash
mailfs sync --folder <文件夹> [--account <账号>]
```

扫描 IMAP 文件夹中的新邮件，解析元数据后写入本地 SQLite 索引。`upload`、`download`、`list` 在执行前均会自动调用 sync，通常无需手动执行。

```bash
mailfs sync --folder "mailfs/videos"
# 输出：Synced: 12 new blocks (50 total)
```

---

### dedup — 重复块检测与清理

相同内容的文件（`file_md5 + block_index` 相同）在邮箱中会产生冗余邮件。`dedup` 命令可检测并清理。

#### dedup check — 检查重复

```bash
mailfs dedup check --folder <文件夹>
# 输出：Duplicate groups: 3, redundant blocks: 7
```

#### dedup clean — 清理重复

```bash
# 预演（不实际删除）
mailfs dedup clean --folder <文件夹> --dry-run

# 实际清理
mailfs dedup clean --folder <文件夹> [--account <账号>]
```

清理策略：同一 `(file_md5, block_index)` 组内，保留最早上传的邮件（按 `create_time` 升序，相同则按 `mail_uid` 升序），删除其余冗余邮件。**所有指向被删除邮件的 DB 记录会重定向到保留邮件的 UID**，因此即使多个不同路径的文件内容相同，清理后所有路径依然可以正常下载。

```bash
mailfs dedup clean --folder "mailfs/videos" --dry-run
# [dry-run] Would remove 7 redundant blocks in 3 groups.

mailfs dedup clean --folder "mailfs/videos"
# Removed 7 redundant blocks in 3 groups.
```

---

### serve — HTTP 文件服务

启动内嵌 HTTP 服务器，提供文件列表查询和带 Range 支持的流式下载接口，可直接对接视频播放器。

```bash
mailfs serve [--addr <地址>] [--port <端口>] [--user <用户名>] [--pass <密码>] [--account <账号>]
```

| 参数 | 默认值 | 说明 |
|------|--------|------|
| `--addr` | `0.0.0.0` | 监听地址 |
| `--port` | `8080` | 监听端口 |
| `--user` | 无 | HTTP Basic Auth 用户名，为空则不认证 |
| `--pass` | 无 | HTTP Basic Auth 密码 |
| `--account` | 第一个账号 | 用于 IMAP 下载的账号 |

```bash
mailfs serve --port 8080 --user admin --pass secret
```

#### API

**`GET /api/files?folder=<文件夹>`**

返回文件树 JSON，执行前自动同步。

```bash
curl -u admin:secret "http://localhost:8080/api/files?folder=mailfs%2Fvideos"
```

**`GET /download?folder=<文件夹>&path=<远程路径>`**

流式下载，支持 `Range` 请求头（用于视频拖进度条、断点续传）。

```bash
# 完整下载
curl -u admin:secret \
  "http://localhost:8080/download?folder=mailfs%2Fvideos&path=%2Fdata%2Fmovie.mp4" \
  -o movie.mp4

# Range 下载（字节 0–4194303，即前 4 MB）
curl -u admin:secret \
  -H "Range: bytes=0-4194303" \
  "http://localhost:8080/download?folder=mailfs%2Fvideos&path=%2Fdata%2Fmovie.mp4" \
  -o chunk.bin
```

---

## 配置文件详解

`~/.mailfs/config.yaml` 完整示例：

```yaml
db_path: ~/.mailfs/index.db

retry:
  max_attempts: 5              # 最大重试次数
  initial_interval_seconds: 1.0  # 首次重试等待秒数
  multiplier: 2.0              # 每次重试等待时间倍增系数
  max_interval_seconds: 30.0   # 最大等待秒数上限

accounts:
  - name: qq
    host: imap.qq.com
    port: 993
    user: yourname@qq.com
    pass: xxxxxxxxxxxx          # 邮箱授权码（非登录密码）
  - name: 163
    host: imap.163.com
    port: 993
    user: yourname@163.com
    pass: xxxxxxxxxxxx
```

---

## 数据库结构

索引存储在 `~/.mailfs/index.db`（SQLite）。核心表：

```sql
CREATE TABLE block_index (
    id           INTEGER PRIMARY KEY AUTOINCREMENT,
    mail_folder  TEXT NOT NULL,   -- IMAP 文件夹
    local_path   TEXT NOT NULL,   -- 上传时的本地路径（文件唯一键）
    filename     TEXT NOT NULL,
    file_md5     TEXT NOT NULL,   -- 整个文件的 MD5
    block_md5    TEXT NOT NULL,   -- 单块 MD5
    file_size    INTEGER NOT NULL,
    block_size   INTEGER NOT NULL,
    block_index  INTEGER NOT NULL, -- 1-based 块编号
    total_blocks INTEGER NOT NULL,
    mail_uid     INTEGER NOT NULL, -- IMAP UID（dedup 后可能多行共享同一 UID）
    create_time  TEXT NOT NULL,
    owner        TEXT NOT NULL,
    content_type TEXT NOT NULL,
    UNIQUE(mail_folder, local_path, block_index)
);
```

索引：

| 索引名 | 列 | 用途 |
|--------|----|------|
| `idx_block_folder_path` | `(mail_folder, local_path)` | 按路径查块 |
| `idx_block_folder_uid`  | `(mail_folder, mail_uid)` | 按 UID 删除/重定向 |
| `idx_block_dedup`       | `(mail_folder, file_md5, block_index)` | dedup 分组查询 |
| `idx_block_file_md5`    | `file_md5` | 跨路径去重 |

---

## 常见问题

**Q: 上传中断后如何续传？**

直接重新执行相同的 `upload` 命令。uploader 会查询本地 DB 中已有的 `(local_path, block_index, block_md5)` 记录，跳过已上传的块。

**Q: 下载中断后如何续传？**

直接重新执行相同的 `download` 命令。每块下载后会缓存到 `<output>.parts/<seq>.bin`，重启时优先读取缓存。

**Q: 同一文件上传了两次怎么办？**

执行 `dedup clean` 清理冗余邮件。清理后所有路径仍可正常下载，只是底层共享同一封邮件。

**Q: Windows 中文路径乱码？**

程序在 Windows 下通过 `CommandLineToArgvW` + UTF-8 转换处理命令行参数，文件 I/O 全部使用宽字符接口，中文路径完整支持。

**Q: 如何修改默认块大小？**

上传时通过 `--chunk-size <字节数>` 指定。注意：同一文件的所有块必须使用相同的块大小（断点续传时自动沿用第一次上传时的块大小）。块大小上限受邮件服务商附件大小限制，QQ 邮箱单封邮件上限约 38 MB。

**Q: HTTP 服务如何配合视频播放器？**

HTTP 服务支持 `Range` 请求，可直接用 VLC、mpv 或浏览器播放：

```
http://localhost:8080/download?folder=mailfs%2Fvideos&path=%2Fdata%2Fmovie.mp4
```
