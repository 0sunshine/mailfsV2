# Quickstart: mailfs (C++)

**Purpose**: 从零到可用的上传/下载，约 10 分钟。

---

## 前置依赖

| 工具 | 版本 | 用途 |
|------|------|------|
| CMake | 3.20+ | 构建系统 |
| MSVC 2022 / GCC 11+ / Clang 13+ | — | 编译器（C++17） |
| Git | any | FetchContent 需要 git 拉取依赖 |
| OpenSSL dev | system（仅 Linux） | `apt install libssl-dev` / `yum install openssl-devel` |
| Docker Desktop | latest | 本地测试邮件服务器（环境 A） |

> **Windows 无需安装 OpenSSL**：libcurl 在 Windows 上自动使用系统内置的 Schannel 提供 TLS。

---

## 克隆并构建

```bash
git clone <repo>
cd mailfsV2

# 配置（首次运行会自动从 GitHub 下载并编译所有依赖）
cmake -B build -DCMAKE_BUILD_TYPE=Release

# 编译
cmake --build build --config Release --parallel

# 产物
./build/mailfs            # Linux
.\build\Release\mailfs.exe  # Windows
```

**CMake 自动下载并编译的依赖**（声明于 `cmake/dependencies.cmake`）：
- `libcurl` — IMAPS 客户端（TLS via OpenSSL/Schannel）
- `SQLiteCpp` — SQLite C++ wrapper（自带 sqlite3 源码）
- `nlohmann/json` — JSON 序列化
- `yaml-cpp` — 配置文件解析
- `cpp-httplib` — HTTP 服务器（header-only）
- `googletest` — 测试框架

> 首次构建需要网络；依赖源码缓存于 `build/_deps/`，后续构建无需重新下载。

---

## 首次配置邮箱账户

```bash
mailfs account add \
  --name qq-main \
  --host imap.qq.com \
  --port 993 \
  --user your@qq.com
# 提示输入授权码（不回显）：
# Authorization code (授权码): xxxxxxxxxxxxxxxx
```

**QQ 邮箱如何获取授权码**：  
QQ 邮箱 → 设置 → 账户 → POP3/IMAP/SMTP 服务 → 开启 IMAP/SMTP → 生成授权码

---

## 上传文件

```bash
mailfs upload \
  --folder "其他文件夹/教学视频" \
  /path/to/video.mp4
```

文件按 2 MB/块分割，每块以独立邮件存入指定文件夹，进度逐块显示。

---

## 同步索引

执行下载/列表/删除前会自动增量同步，也可手动执行：

```bash
mailfs sync --folder "其他文件夹/教学视频"
```

---

## 列出文件

```bash
mailfs list --folder "其他文件夹/教学视频"
mailfs list --folder "其他文件夹/教学视频" --json
```

---

## 下载文件

```bash
mailfs download \
  --folder "其他文件夹/教学视频" \
  --remote-path "Z:\BaiduNetdiskDownload\...\video.mp4" \
  --output ~/Downloads/video.mp4
```

---

## 启动 HTTP 服务

```bash
# 无认证
mailfs serve --addr 0.0.0.0:8080

# 带 Basic Auth
mailfs serve --addr 0.0.0.0:8080 --user admin --pass secret
```

**浏览文件列表**（同步后）：
```
http://localhost:8080/api/files?folder=其他文件夹%2F教学视频
```

**支持 Range 的断点续传下载**：
```bash
curl -L -C - "http://localhost:8080/download?folder=...&path=..." -o video.mp4
```

---

## 重复块检测与清理

```bash
mailfs dedup check --folder "其他文件夹/教学视频"
mailfs dedup clean --folder "其他文件夹/教学视频" --dry-run
mailfs dedup clean --folder "其他文件夹/教学视频"
```

---

## 运行测试

### 环境 A — 本地 Greenmail（自动化）

```bash
# 启动 Greenmail（IMAPS 端口 3993）
docker compose -f docker/greenmail/docker-compose.test.yml up -d

# 运行集成测试
cd build
ctest -L integration -V

# 关闭
docker compose -f docker/greenmail/docker-compose.test.yml down
```

也可通过 CMake ctest fixture 自动启停：

```bash
ctest --preset integration   # 自动 start → test → stop
```

### 环境 B — QQ 邮箱（验收测试）

```bash
export QQ_IMAP_USER="your@qq.com"
export QQ_IMAP_PASS="your-authorization-code"
export QQ_TEST_FOLDER="mailfs-test"   # 专用空文件夹，测试后自动清理

cd build
ctest -L e2e -V
```

> 环境 B 测试会在 QQ 邮箱指定目录写入并删除真实邮件，请使用专用空文件夹。

---

## 重试配置（`~/.mailfs/config.yaml`）

```yaml
retry:
  max_attempts: 5
  initial_interval_seconds: 1.0
  multiplier: 2.0        # 间隔序列：1s → 2s → 4s → 8s → 16s
  max_interval_seconds: 30.0
```

触发重试的错误：连接超时、连接重置、服务器繁忙（`[THROTTLED]`、`BYE`）。  
不重试：认证失败（`[AUTHENTICATIONFAILED]`）、TLS 握手失败。
