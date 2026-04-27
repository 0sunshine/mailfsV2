# HTTP API 契约（UI 视角）

**Branch**: `002-qt6-qml-ui` | **Date**: 2026-04-24  
**Base URL**: `AppConfig.serverUrl`（默认 `http://localhost:8080`）

---

## 现有端点（只读，后端无需修改）

### GET /api/files

获取指定邮箱文件夹的文件目录树。

**请求**

```
GET /api/files?folder={folder}
Authorization: Basic {base64(user:pass)}   # 可选，仅配置了 Basic Auth 时
```

**响应 200**

```json
{
  "type": "root",
  "children": {
    "{dirname}": {
      "type": "dir",
      "name": "{dirname}",
      "children": {
        "{filename}": {
          "type": "file",
          "name": "{filename}",
          "local_path": "{dirname}/{filename}",
          "file_size": 1048576,
          "create_time": 1700000000
        }
      }
    }
  }
}
```

**UI 处理**：递归遍历 `children` 构建 ListModel；`file_size` 格式化为 KB/MB/GB 显示。

**错误**

| 状态码 | 含义 | UI 行为 |
|--------|------|---------|
| 400 | 缺少 `folder` 参数 | 提示"请先配置文件夹" |
| 401 | 认证失败 | 跳转设置页 |
| 500 | 服务端异常 | toast 提示错误信息 |

---

### GET /download

下载单个文件，支持 HTTP Range（断点续传）。

**请求**

```
GET /download?folder={folder}&path={local_path}
Range: bytes={start}-{end}    # 可选，QNetworkRequest 自动设置
Authorization: Basic {base64(user:pass)}   # 同上
```

**响应**

- `200 OK` — 全量响应，`Content-Length` 为文件总大小
- `206 Partial Content` — Range 响应
- `Content-Type: application/octet-stream`

**UI 处理**：`QNetworkAccessManager::get()` → `QNetworkReply::readyRead` 信号流式写文件；`downloadProgress(qint64 bytesReceived, qint64 bytesTotal)` 信号更新 `TransferTask.bytesTransferred`。

**错误**

| 状态码 | 含义 | UI 行为 |
|--------|------|---------|
| 404 | 文件不存在 | 提示"文件不存在" |
| 401 | 认证失败 | 跳转设置页 |
| 500 | 服务端异常 | 任务标记 Failed |

---

## 新增端点（P3 上传，最小化改动 server.cpp）

### POST /upload

上传文件到指定邮箱文件夹。**需新增 `src/http/file_upload.h/cpp`，在 `server.cpp` 中新增 2 行注册此路由**（对 server.cpp 的唯一修改）。

**请求**

```
POST /upload?folder={folder}
Content-Type: multipart/form-data; boundary={boundary}
Authorization: Basic {base64(user:pass)}

--{boundary}
Content-Disposition: form-data; name="file"; filename="{filename}"
Content-Type: application/octet-stream

{binary file data}
--{boundary}--
```

**响应 200**

```json
{ "status": "ok", "local_path": "{folder}/{filename}" }
```

**响应 400/500**: `{ "error": "{message}" }`

**UI 处理**：`QHttpMultiPart` 构建请求；`QNetworkReply::uploadProgress` 更新 `TransferTask.bytesTransferred`。

---

## 连接检测（UI 自用）

UI 启动时或重新加载时，向 `/api/files?folder=` 发送 GET 请求（空 folder）并检查是否返回 400（表示服务在线）。超时 5 秒视为服务离线，显示"连接失败"状态栏。
