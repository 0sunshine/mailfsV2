# Feature Specification: Qt6 QML 跨平台图形界面

**Feature Branch**: `002-qt6-qml-ui`  
**Created**: 2026-04-24  
**Status**: Draft  
**Input**: 为 mailfs 项目添加 Qt6 QML 界面，支持安卓和 Windows 桌面，采用安卓 Material 风格，UI 作为独立模块。

---

## User Scenarios & Testing *(mandatory)*

### User Story 1 - 浏览和管理文件列表 (Priority: P1)

用户打开应用后，进入主界面，看到存储在邮箱中的所有文件的目录树。用户可以按路径浏览层级目录，查看每个文件的名称、大小和修改时间。

**Why this priority**: 文件列表是所有操作的入口，也是验证 UI 与后端 HTTP API 集成的基础场景。

**Independent Test**: 启动应用后连接到运行中的 mailfs HTTP 服务，验证文件目录树正确展示层级结构，即可独立验证此场景。

**Acceptance Scenarios**:

1. **Given** 应用已启动且 mailfs HTTP 服务在线，**When** 用户打开主界面，**Then** 显示文件目录树，每个条目包含文件名和大小。
2. **Given** 目录树已展示，**When** 用户点击某个目录节点，**Then** 该目录展开/折叠，显示或隐藏子条目。
3. **Given** 目录树为空，**When** 用户打开主界面，**Then** 显示空状态提示（如"暂无文件"）。

---

### User Story 2 - 下载文件到本地 (Priority: P2)

用户在文件列表中选中一个文件后，点击下载按钮，应用通过 HTTP API 下载该文件到设备本地存储，并显示下载进度。

**Why this priority**: 下载是核心读取操作，依赖 P1 的文件列表，优先级次之。

**Independent Test**: 选中列表中某个文件，触发下载，验证本地文件存在且内容完整，即可独立测试。

**Acceptance Scenarios**:

1. **Given** 已选中一个文件，**When** 用户点击下载，**Then** 显示下载进度条，完成后提示成功。
2. **Given** 下载过程中网络中断，**When** 连接恢复，**Then** 提示下载失败并允许重试。

---

### User Story 3 - 上传本地文件 (Priority: P3)

用户从设备存储中选择一个或多个文件，触发上传操作，应用调用后端将文件分块存入邮箱，并显示上传进度。

**Why this priority**: 写入操作在读取基础上构建，复杂度较高，作为第三优先级实现。

**Independent Test**: 选择本地文件后触发上传，验证文件出现在文件列表中，即可独立验证。

**Acceptance Scenarios**:

1. **Given** 用户选择了一个本地文件，**When** 点击上传，**Then** 显示上传进度，完成后文件出现在列表中。
2. **Given** 上传进行中，**When** 用户点击取消，**Then** 上传中止，列表中不出现不完整文件。

---

### User Story 4 - 账户配置 (Priority: P4)

用户首次启动或进入设置页面时，可以填写邮箱账户信息（服务器地址、端口、用户名、密码），保存后应用连接到对应的 mailfs 服务。

**Why this priority**: 账户配置是连接后端的前提，但可在开发阶段通过硬编码默认值绕过，因此优先级排后。

**Independent Test**: 在设置页填写并保存账户信息，重新加载文件列表验证连接切换成功。

**Acceptance Scenarios**:

1. **Given** 设置页面已打开，**When** 用户填写有效账户信息并保存，**Then** 应用尝试连接并显示连接结果。
2. **Given** 填写了无效的服务器地址，**When** 用户保存，**Then** 提示配置错误，不保存无效配置。

---

### Edge Cases

- 文件列表加载中断（HTTP 服务未启动）时，显示明确的错误提示和重试按钮。
- 下载大文件（>1 GB）时，进度显示不应卡顿或无响应。
- 设备旋转（横竖屏切换）时，界面布局正确适配，不丢失当前状态。
- 在安卓设备上，应用切换到后台时，进行中的上传/下载任务状态需保持（不因 Activity 重建而丢失）。

---

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: 系统 MUST 提供独立的 UI 模块（独立目录和构建目标），不修改现有 `src/` 源文件。
- **FR-002**: UI MUST 通过 HTTP API（`/api/files`、`/download`）与后端通信，不直接调用 C++ 后端代码。
- **FR-003**: UI MUST 展示文件目录树，支持多级展开/折叠。
- **FR-004**: 用户 MUST 能够选择文件并触发下载，下载期间显示进度。
- **FR-005**: 用户 MUST 能够从设备选择文件并触发上传，上传期间显示进度。
- **FR-006**: UI MUST 提供账户/连接设置页面，允许用户配置 HTTP 服务地址。
- **FR-007**: 所有 QML 代码 MUST 同时支持 Android 和 Windows 桌面，共用同一套 QML 代码。
- **FR-008**: 界面风格 MUST 采用 Material Design 样式（Android 标准），在 Windows 上保持相同视觉规范。
- **FR-009**: 构建系统 MUST 支持通过同一 CMakeLists.txt 分别生成 Android APK 和 Windows 可执行文件。
- **FR-010**: UI 模块 MUST 将用户配置（服务地址等）持久化到本地，跨会话保留。

### Key Entities

- **FileEntry**: 代表一个文件或目录条目，包含名称、路径、大小、是否为目录。
- **TransferTask**: 代表一个上传或下载任务，包含进度、状态（进行中/完成/失败）、文件路径。
- **AccountConfig**: 后端 HTTP 服务的连接配置，包含服务器地址和端口。

---

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 用户从启动应用到看到文件列表的时间不超过 3 秒（在已连接的网络环境下）。
- **SC-002**: 同一套 QML 代码无条件编译分支地构建出 Android 和 Windows 两个平台的可执行产物。
- **SC-003**: 新增 UI 模块不修改现有 `src/`、`tests/`、`CMakeLists.txt`（根文件）中的任何已有代码行。
- **SC-004**: 文件列表支持展示至少 500 个条目而不出现明显卡顿（滚动流畅）。
- **SC-005**: 下载进度更新频率不低于每秒 1 次，在 1 GB 文件下载过程中界面保持响应。

---

## Assumptions

- mailfs HTTP 服务（`/api/files`、`/download`）已在目标设备可访问，UI 不负责启动后端进程。
- Android 目标版本为 API 24（Android 7.0）及以上。
- Windows 目标版本为 Windows 10 64-bit 及以上。
- Qt6 版本为 6.5 LTS 或更高，使用 Qt Quick Controls 2（Material 主题）。
- 上传功能在 Android 上通过系统文件选择器（Storage Access Framework）获取文件路径。
- UI 模块不实现加密功能，加密/解密由后端 HTTP 服务负责。
- 不实现离线缓存，所有文件列表数据均实时从 HTTP API 获取。
