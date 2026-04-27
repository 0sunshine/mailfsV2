# Data Model: Qt6 QML UI

**Branch**: `002-qt6-qml-ui` | **Date**: 2026-04-24

---

## 实体概览

UI 层无本地数据库，所有状态存活在内存（运行时）或 QSettings（持久化配置）。

---

## FileEntry（QML / JavaScript 对象）

从 `/api/files` JSON 解析，在 QML ListModel 中展示。

| 字段 | 类型 | 来源 | 说明 |
|------|------|------|------|
| `name` | string | JSON `name` | 显示用文件/目录名 |
| `type` | string | JSON `type` | `"file"` 或 `"dir"` |
| `localPath` | string | JSON `local_path` | 下载时作为 `path` 参数 |
| `fileSize` | int | JSON `file_size` | 字节数，显示时格式化 |
| `createTime` | int | JSON `create_time` | Unix 时间戳 |
| `children` | object | JSON `children` | 子节点（目录时有效） |

**状态转换**：目录节点有 `expanded: bool`（纯 UI 状态，不持久化）。

---

## TransferTask（C++ QObject，暴露到 QML）

代表一次下载（或上传）任务，`TransferManager` 持有列表。

| 属性 | 类型 | 说明 |
|------|------|------|
| `id` | string | UUID，任务唯一标识 |
| `fileName` | string | 显示用文件名 |
| `localPath` | string | 服务端 `local_path` |
| `folder` | string | 邮箱文件夹名 |
| `savePath` | string | 本地保存路径 |
| `bytesTotal` | qint64 | 文件总字节数 |
| `bytesTransferred` | qint64 | 已传输字节数 |
| `status` | enum | `Pending / Running / Done / Failed` |
| `errorString` | string | 失败时的错误信息 |

**信号**：`progressChanged()`, `statusChanged()`

---

## AppConfig（QSettings 持久化，QtCore Settings QML）

| 键 | 类型 | 默认值 | 说明 |
|----|------|--------|------|
| `serverUrl` | string | `"http://localhost:8080"` | mailfs HTTP 服务地址 |
| `folder` | string | `""` | 当前浏览的邮箱文件夹名 |
| `basicUser` | string | `""` | Basic Auth 用户名（可空） |
| `basicPass` | string | `""` | Basic Auth 密码（可空） |

持久化机制：`QtCore.Settings` QML 类型，Android 映射 SharedPreferences，Windows 映射注册表 `HKCU\Software\mailfs-ui`。

---

## C++ Bridge 类

### TransferManager（QObject，单例，注入 QML 上下文）

```
TransferManager
  ├── startDownload(folder, localPath, fileName, savePath) → taskId
  ├── cancelTask(taskId)
  ├── tasks: QList<TransferTask*>  [Q_PROPERTY, NOTIFY tasksChanged]
  └── 内部: QNetworkAccessManager (1个, 复用)
```

### FileTreeModel（QAbstractListModel 或 纯 JS，视复杂度定）

- 若文件列表 ≤500 条：纯 QML ListModel + JavaScript 解析，无需 C++。
- 若需虚拟化滚动（>500 条）：C++ QAbstractItemModel。
- **默认选择**: 纯 QML ListModel（代码量最小，符合精简要求）。

---

## 状态流转图

```
AppConfig.serverUrl 设置
    ↓
FileListPage: XHR GET /api/files?folder=<folder>
    ↓ 成功
ListModel 填充 FileEntry[]
    ↓ 用户点击下载
TransferManager.startDownload(...)
    ↓
TransferTask.status: Pending → Running → Done/Failed
    ↓ Done
本地文件写入 AppConfig.downloadDir/<fileName>
```
