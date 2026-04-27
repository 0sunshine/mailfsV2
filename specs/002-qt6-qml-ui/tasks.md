# Tasks: Qt6 QML 跨平台图形界面

**Input**: Design documents from `specs/002-qt6-qml-ui/`  
**Prerequisites**: plan.md ✓, spec.md ✓, research.md ✓, data-model.md ✓, contracts/ ✓, quickstart.md ✓

**Tests**: 未在规格说明中明确要求 TDD，不生成测试任务。  
**Organization**: 按用户故事分阶段，每阶段可独立交付和验证。

## Format: `[ID] [P?] [Story] Description`

- **[P]**: 可并行执行（不同文件，无未完成任务依赖）
- **[Story]**: 对应 spec.md 用户故事（US1–US4）
- 所有路径相对项目根目录

---

## Phase 1: Setup（独立 CMake 项目搭建）

**Purpose**: 在 `ui/` 下初始化独立 Qt6 Quick 项目，不修改任何已有文件。

- [x] T001 创建 `ui/` 目录结构：`ui/src/`、`ui/qml/`、`ui/android/`
- [x] T002 创建 `ui/CMakeLists.txt`：独立 Qt6 项目，`find_package(Qt6 6.5 REQUIRED COMPONENTS Gui Quick Network Core)`，`qt_add_executable(mailfs-ui)`，`qt_add_qml_module` 声明所有 QML 文件，`target_link_libraries` 链接四个 Qt 模块，Android 段设置 `QT_ANDROID_PACKAGE_SOURCE_DIR`
- [x] T003 [P] 创建 `ui/android/AndroidManifest.xml`：声明 `INTERNET`、`READ_MEDIA_IMAGES`、`READ_MEDIA_VIDEO`、`READ_MEDIA_AUDIO` 权限，targetSdkVersion=34，minSdkVersion=24

**Checkpoint**: `cd ui && cmake -B build -DCMAKE_PREFIX_PATH=<Qt路径>` 可配置成功（无源文件时会报链接错误，但配置应通过）

---

## Phase 2: Foundational（应用骨架，所有故事的阻塞前提）

**Purpose**: 建立 Qt 应用入口、QML 导航框架和 C++ 传输管理器骨架。**所有用户故事依赖此阶段完成。**

**⚠️ CRITICAL**: 此阶段完成前，任何用户故事均无法开始。

- [x] T004 创建 `ui/src/main.cpp`：`QGuiApplication` 初始化，`QQuickStyle::setStyle("Material")`，将 `TransferManager` 单例注册为 QML 上下文属性（`engine.rootContext()->setContextProperty`），加载 `qml/main.qml`
- [x] T005 创建 `ui/src/TransferManager.h`：继承 `QObject`；定义 `TransferTask` 内嵌结构体（`id/fileName/localPath/folder/savePath/bytesTotal/bytesTransferred/status/errorString`）；`Q_PROPERTY` 暴露 `QVariantList tasks`；声明 `Q_INVOKABLE startDownload(folder, localPath, fileName, savePath) → QString`、`cancelTask(taskId)`；`QNetworkAccessManager` 成员
- [x] T006 [P] 创建 `ui/src/TransferManager.cpp`：实现骨架（`startDownload` 返回空 ID，`cancelTask` 空操作），后续阶段填充真实逻辑
- [x] T007 创建 `ui/qml/main.qml`：`ApplicationWindow`（Material 主题颜色），顶部 `ToolBar`，底部 `TabBar`（文件/传输/设置三个标签），`StackLayout` 作为页面容器；三个页面占位（`Item {}`）

**Checkpoint**: 应用可编译启动，显示带底部标签栏的空白窗口，Android/Windows 均可构建。

---

## Phase 3: User Story 1 - 浏览和管理文件列表（Priority: P1）🎯 MVP

**Goal**: 用户打开应用后，可浏览邮箱中的文件目录树，支持展开/折叠层级目录。

**Independent Test**: 启动应用，确保 mailfs HTTP 服务运行在 `localhost:8080`，打开文件列表页，验证目录树正确显示层级结构（至少一级目录可展开），空状态和错误状态分别显示对应提示。

### 实现任务

- [x] T008 [P] [US1] 创建 `ui/qml/FileItem.qml`：Material 风格列表行组件，显示文件/目录图标（`Material.icons` 字体图标）、名称、格式化文件大小（`function formatSize(bytes)`）；目录行右侧显示展开/折叠箭头；暴露 `onClicked` 信号
- [x] T009 [US1] 创建 `ui/qml/FileListPage.qml`：页面顶部显示当前文件夹名；`ListView` 使用 `ListModel`；页面 `Component.onCompleted` 触发 `loadFiles()`；`loadFiles()` 用 `XMLHttpRequest` GET `serverUrl + "/api/files?folder=" + folder`，递归 `flattenTree(node, indent)` 将 JSON 树展开为带层级缩进的扁平 ListModel 条目（每条含 `name/type/localPath/fileSize/depth/expanded`）；加载中显示 `BusyIndicator`；失败显示错误文本 + 重试按钮；空结果显示"暂无文件"占位文本；serverUrl/folder 通过 `SettingsLoader`（本阶段可用 Qt.labs.settings 或硬编码默认值 `http://localhost:8080`）读取
- [x] T010 [US1] 将 `FileListPage` 替换 `main.qml` 中文件标签的占位 `Item`，传入 `serverUrl`/`folder` 属性

**Checkpoint**: 文件列表页完整可用；可浏览目录树；三种状态（加载中/空/错误）均正确展示。

---

## Phase 4: User Story 2 - 下载文件到本地（Priority: P2）

**Goal**: 用户在文件列表中长按或点击下载图标，文件通过 HTTP 下载到设备本地，显示实时进度。

**Independent Test**: 在文件列表中点击任意文件的下载按钮，切换到传输页面，验证进度条更新直至完成，本地存储中存在完整文件。

### 实现任务

- [x] T011 [US2] 实现 `ui/src/TransferManager.cpp` 下载逻辑：`startDownload()` 创建 `QNetworkRequest`（设置 URL `serverUrl + "/download?folder=...&path=..."`，Basic Auth 头），`QNetworkAccessManager::get()`，连接 `downloadProgress` 信号更新 `bytesTransferred`，连接 `readyRead` 流式写入 `QFile`，连接 `finished` 更新状态为 Done/Failed；`cancelTask()` 调用 `QNetworkReply::abort()`；`tasks` 属性 NOTIFY 信号在每次状态变更时发出
- [x] T012 [P] [US2] 在 `ui/qml/FileItem.qml` 中为 `type == "file"` 的条目增加下载图标按钮（`Material` 图标），点击调用 `TransferManager.startDownload(...)`，调用前弹出 `FileDialog`（`Qt.labs.platform`）让用户选择保存目录
- [x] T013 [US2] 创建 `ui/qml/DownloadPage.qml`：`ListView` 绑定 `TransferManager.tasks`；每行显示文件名、`ProgressBar`（`value: bytesTransferred / bytesTotal`）、状态图标（进行中/完成/失败）；失败时显示 `errorString`；传输完成后条目保留可查看历史
- [x] T014 [US2] 将 `DownloadPage` 替换 `main.qml` 中传输标签的占位 `Item`

**Checkpoint**: 可完整执行下载流程；进度条实时更新；取消下载有效；Android/Windows 均可选择保存目录。

---

## Phase 5: User Story 3 - 上传本地文件（Priority: P3）

**Goal**: 用户从设备选择文件后，文件分块上传到邮箱，显示上传进度。

**Independent Test**: 使用文件选择器选择本地文件，触发上传，等待完成后刷新文件列表，验证新文件出现在列表中。

### 实现任务（后端最小改动）

- [x] T015 [P] [US3] 新建 `src/http/file_upload.h`：声明 `register_upload_route(httplib::Server& svr, const std::string& db_path, const AccountConfig& account, const RetryConfig& retry)` 函数
- [x] T016 [P] [US3] 新建 `src/http/file_upload.cpp`：实现 `register_upload_route`：解析 multipart/form-data 中的文件字段，将接收到的数据写入临时文件，调用已有 `Uploader`（`src/upload/uploader.h`）上传；返回 `{ "status": "ok", "local_path": "..." }` 或错误 JSON
- [x] T017 [US3] 修改 `src/http/server.cpp`（**此项目中唯一需要修改的已有文件**）：在文件顶部添加 `#include "file_upload.h"`，在 `run_http_server` 函数体内 `if (opts.on_ready)` 行之前添加 `register_upload_route(svr, opts.db_path, opts.account, opts.retry);`（共 2 行改动）
- [x] T018 [US3] 为 `TransferManager` 新增 `Q_INVOKABLE startUpload(folder, localFilePath)` 方法（`TransferManager.h` 和 `TransferManager.cpp`）：`QHttpMultiPart` 构建 multipart 请求，`QNetworkAccessManager::post()`，连接 `uploadProgress` 更新进度，完成后更新状态
- [x] T019 [US3] 在 `ui/qml/FileListPage.qml` 顶部工具栏添加上传 FAB 按钮（Material `FloatingActionButton` 风格），点击打开 `FileDialog` 选择文件，调用 `TransferManager.startUpload(folder, filePath)`；上传进度复用 `DownloadPage` 的 `TransferTask` 展示

**Checkpoint**: 可完整执行上传流程；上传完成后刷新文件列表可见新文件；进度显示正常。

---

## Phase 6: User Story 4 - 账户配置（Priority: P4）

**Goal**: 用户可在设置页面配置服务器地址、文件夹名和认证信息，配置跨会话持久化。

**Independent Test**: 修改 serverUrl 为局域网 IP 保存后，重启应用，文件列表自动使用新地址加载。

### 实现任务

- [x] T020 [US4] 创建 `ui/qml/SettingsPage.qml`：`import QtCore`，`Settings { id: cfg; property string serverUrl: "http://localhost:8080"; property string folder: ""; property string basicUser: ""; property string basicPass: "" }`；表单含四个 `TextField`（双向绑定到 Settings 属性）；底部"保存"按钮（实际是实时写入 Settings，按钮触发 `fileListPage.reload()`）；保存提示 `Snackbar`（Material Toast）
- [x] T021 [US4] 将 `SettingsPage` 替换 `main.qml` 中设置标签占位 `Item`；将 Settings 对象移至 `main.qml` 顶层（或在 SettingsPage 中声明后通过属性向上传递），使 `FileListPage` 和 `TransferManager` 共享同一份配置；移除 Phase 3 中的硬编码默认值，改为读取 Settings
- [x] T022 [US4] 更新 `ui/src/TransferManager.h/.cpp`：新增 `setBaseUrl(url)`、`setFolder(folder)`、`setAuth(user, pass)` 方法（或构造参数），由 `main.qml` 在 Settings 变更时调用

**Checkpoint**: 四个配置项均可编辑、保存、跨重启持久化；修改地址后文件列表立即切换数据源。

---

## Phase 7: Polish & Cross-Cutting Concerns

**Purpose**: 多故事共用的完善项，在所有目标故事完成后处理。

- [x] T023 [P] 在 `ui/qml/main.qml` 的 `Component.onCompleted` 中添加连接健康检查：向 `serverUrl + "/api/files?folder="` 发 XHR，超时 5 秒无响应则在 `ToolBar` 显示"服务离线"警告条
- [x] T024 [P] 在 `ui/qml/FileListPage.qml` 中实现下拉刷新（`ListView` + `PullToRefresh` / 顶部刷新按钮），调用 `loadFiles()` 重新加载
- [x] T025 [P] 在 `ui/qml/DownloadPage.qml` 中添加"清除已完成"按钮，调用 `TransferManager.clearCompleted()`（需在 `TransferManager` 中新增此方法）
- [x] T026 更新 `specs/002-qt6-qml-ui/quickstart.md`：验证实际构建命令和输出路径与计划一致，补充 Android 真机部署步骤

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: 无依赖，可立即开始
- **Foundational (Phase 2)**: 依赖 Phase 1 完成 — **阻塞所有用户故事**
- **US1 (Phase 3)**: 依赖 Phase 2 完成 — 不依赖其他故事
- **US2 (Phase 4)**: 依赖 Phase 2 完成 — 不依赖 US1（但实际使用时需要 US1 的文件列表触发下载）
- **US3 (Phase 5)**: 依赖 Phase 2 完成 + US2 中 `TransferManager` 的基础结构
- **US4 (Phase 6)**: 依赖 Phase 3/4 完成（需要已有 serverUrl 使用方才有意义）
- **Polish (Phase 7)**: 依赖所有目标故事完成

### User Story Dependencies

- **US1 (P1)**: 独立 — Phase 2 完成后即可实现
- **US2 (P2)**: 基本独立 — `TransferManager` 骨架（T005/T006）是前提
- **US3 (P3)**: 依赖 US2 的 `TransferManager` 扩展接口（T011 需先完成）
- **US4 (P4)**: 依赖 US1/US2 中 serverUrl 的使用方（T009、T011）先存在，才能有意义地连接配置

### Parallel Opportunities

- T003、T006 在 Phase 2 内可并行（不同文件）
- T008、T012 在各自故事内可并行（不同文件）
- T015、T016 在 Phase 5 内可并行（不同文件）
- US1 和 US2 阶段在 Phase 2 完成后可并行（如有多人协作）

---

## Parallel Example: User Story 1

```
同时执行（不同文件，无依赖）:
  T008: 创建 ui/qml/FileItem.qml
  T009: 创建 ui/qml/FileListPage.qml

依赖 T008/T009 完成后:
  T010: 将 FileListPage 接入 main.qml 导航
```

---

## Implementation Strategy

### MVP（仅 User Story 1）

1. Phase 1: 项目结构 (T001–T003)
2. Phase 2: 应用骨架 (T004–T007)
3. Phase 3: 文件列表 (T008–T010)
4. **停止验证**: Windows 本地运行，确认文件目录树展示正常
5. Android 构建，设备上验证

### 增量交付

1. Setup + Foundational → 空白 Material 应用可运行
2. + US1 → 文件浏览 MVP，可演示
3. + US2 → 文件下载，核心功能完整
4. + US3 → 文件上传，读写均支持
5. + US4 → 完整可配置应用

---

## Notes

- [P] = 不同文件，无未完成依赖，可并行
- [USn] 对应 spec.md 用户故事编号，便于追溯
- Phase 2 是硬阻塞点，必须完整完成后才能开展各故事
- US3 是唯一需要修改已有后端文件（`server.cpp` 2 行）的故事，其余故事对现有代码零修改
- `main.qml` 是多故事共享文件，注意各阶段按序修改以避免冲突
- 每完成一个 Phase 后验证 Android 和 Windows 双平台均可编译
