# HTTP API Contract: mailfs serve

**Version**: v1  
**Base URL**: `http://<host>:<port>` (configured via `mailfs serve --addr`)  
**Auth**: Optional HTTP Basic Auth (configured via `--user` / `--pass`)  
**Content-Type**: JSON responses use `application/json; charset=utf-8`

---

## Authentication

If the server is started with `--user` and `--pass`, all endpoints require HTTP Basic Auth.  
Unauthorized requests → `401 Unauthorized` with `WWW-Authenticate: Basic realm="mailfs"`.  
If no auth configured → all requests accepted.

---

## Endpoints

### `GET /api/files`

Return the file list for a mail folder as a JSON tree, organized by `localpath` directory hierarchy.

**Query Parameters**:

| Parameter | Required | Description |
|-----------|----------|-------------|
| `folder` | Yes | IMAPS mailbox path, URL-encoded. e.g. `%E5%85%B6%E4%BB%96%E6%96%87%E4%BB%B6%E5%A4%B9%2F%E6%95%99%E5%AD%A6%E8%A7%86%E9%A2%91` |
| `incomplete` | No | `true` to include incomplete files (default: `false`) |

**Response `200 OK`**:

```json
{
  "folder": "其他文件夹/教学视频",
  "synced_at": "2026-04-22T10:30:00Z",
  "tree": {
    "name": "/",
    "type": "directory",
    "children": [
      {
        "name": "BaiduNetdiskDownload",
        "type": "directory",
        "children": [
          {
            "name": "图灵学院新-2025年全\"薪\"AI大模型全栈工程师【2.0】",
            "type": "directory",
            "children": [
              {
                "name": "4-LangChain框架-2-2025-10-15-柏汌.mp4",
                "type": "file",
                "local_path": "Z:\\BaiduNetdiskDownload\\...\\4-LangChain框架-2-2025-10-15-柏汌.mp4",
                "file_size": 1793355734,
                "file_md5": "6141da0857ce1d3874fd6928326c6c98",
                "complete": true,
                "total_blocks": 856,
                "present_blocks": 856,
                "create_time": "2026-04-03T19:35:42Z",
                "owner": "sunshine",
                "download_url": "/download?folder=%E5%85%B6%E4%BB%96%E6%96%87%E4%BB%B6%E5%A4%B9%2F%E6%95%99%E5%AD%A6%E8%A7%86%E9%A2%91&path=Z%3A%5CBaiduNetdiskDownload%5C...%5C4-LangChain%E6%A1%86%E6%9E%B6-2-2025-10-15-%E6%9F%8F%E6%B1%8C.mp4"
              }
            ]
          }
        ]
      }
    ]
  }
}
```

**Tree node schema**:

| Field | Type | Presence | Description |
|-------|------|----------|-------------|
| `name` | string | always | Directory or file name (last path component) |
| `type` | `"file"` \| `"directory"` | always | Node type |
| `children` | array | directory only | Child nodes |
| `local_path` | string | file only | Full original local path |
| `file_size` | integer | file only | Total bytes |
| `file_md5` | string | file only | Hex MD5 of complete file |
| `complete` | boolean | file only | All blocks present in index |
| `total_blocks` | integer | file only | Expected block count |
| `present_blocks` | integer | file only | Blocks found in index |
| `create_time` | string | file only | ISO 8601 |
| `owner` | string | file only | Owner identifier |
| `download_url` | string | file only | Relative URL to download this file |

**Encrypted folders**: if `folder` last segment starts with `.`, the server automatically XOR-decodes `local_path`, `filename`, and `name` fields in all returned nodes before serialising to JSON. Clients receive plaintext values regardless of storage mode.

**Error responses**:
- `400 Bad Request` — missing `folder` parameter
- `401 Unauthorized` — auth required
- `500 Internal Server Error` — sync or DB error, body: `{"error": "<message>"}`

---

### `GET /download`

Download a file. Supports HTTP Range requests for partial content / seek.

**Query Parameters**:

| Parameter | Required | Description |
|-----------|----------|-------------|
| `folder` | Yes | IMAPS mailbox path, URL-encoded |
| `path` | Yes | `local_path` value, URL-encoded |

**Request Headers**:

| Header | Description |
|--------|-------------|
| `Range` | Optional. Standard HTTP Range header, e.g. `bytes=10485760-` or `bytes=0-1048575` |

**Response `200 OK`** (no Range header):

```
Content-Type: application/octet-stream
Content-Disposition: attachment; filename*=UTF-8''<url-encoded-filename>
Content-Length: <filesize>
Accept-Ranges: bytes
```

Body: full file bytes streamed block by block from IMAP. Each block is `blockMD5`-verified before output.

**Response `206 Partial Content`** (with Range header):

```
Content-Type: application/octet-stream
Content-Range: bytes <start>-<end>/<total>
Content-Length: <range-length>
Accept-Ranges: bytes
```

**Range Implementation**:
1. Parse `Range: bytes=N-M` (M omitted = read to EOF)
2. Compute `startBlock = N / blockSize`, `byteSkip = N % blockSize`
3. Fetch block `startBlock` from IMAP via UID, skip first `byteSkip` bytes, stream rest
4. Continue with blocks `startBlock+1 … endBlock` sequentially
5. Clip last block output at byte `M` if M is specified

**Error responses**:
- `400 Bad Request` — missing parameters
- `401 Unauthorized`
- `404 Not Found` — file not in index or folder not found
- `409 Conflict` — file is incomplete (missing blocks); body: `{"error": "file incomplete: 143/856 blocks missing"}`
- `416 Range Not Satisfiable` — Range start ≥ filesize; includes `Content-Range: bytes */<filesize>`
- `500 Internal Server Error` — IMAP error, blockMD5 mismatch, etc.

**Encrypted folders**: if `folder` last segment starts with `.`, the `path` query parameter (original plaintext path) is XOR-obfuscated before querying the DB (since the DB stores obfuscated paths). The downloaded bytes are the raw block bytes — block data itself is not encrypted.

**Notes**:
- Client disconnect during streaming: server stops fetching further IMAP blocks immediately, releases connection
- Concurrent requests for the same file each open independent IMAP sessions; no shared state

---

## Error Response Body

All error responses return JSON:

```json
{
  "error": "human-readable error message",
  "code": "OPTIONAL_ERROR_CODE"
}
```

Error codes:

| Code | Meaning |
|------|---------|
| `FILE_NOT_FOUND` | No matching entry in local index |
| `FILE_INCOMPLETE` | File blocks are partially missing |
| `RANGE_INVALID` | Range header start >= filesize |
| `SYNC_FAILED` | Incremental sync failed before operation |
| `IMAP_ERROR` | IMAP fetch failed after retries |
| `CHECKSUM_FAILED` | blockMD5 or fileMD5 mismatch |
