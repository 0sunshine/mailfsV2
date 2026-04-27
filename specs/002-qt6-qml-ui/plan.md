# Implementation Plan: Qt6 QML 跨平台图形界面

**Branch**: `002-qt6-qml-ui` | **Date**: 2026-04-24 | **Spec**: [spec.md](spec.md)  
**Input**: Feature specification from `specs/002-qt6-qml-ui/spec.md`

---

## Summary

在 `ui/` 目录下新建独立 Qt6 Quick 应用，通过现有 mailfs HTTP API（`/api/files`、`/download`）实现文件浏览和下载；共用一套 QML 代码，Android/Windows 双平台构建；界面采用 Qt Quick Controls 2 Material 主题（安卓风格）。后端代码零修改（P3 上传功能需向 `server.cpp` 追加 2 行）。

---

## Technical Context

**Language/Version**: C++17（桥接层）+ QML（UI 层）；Qt 6.5 LTS  
**Primary Dependencies**:

| 模块 | CMake 目标 | 用途 |
|------|-----------|------|
| Qt6::Gui | Qt6::Gui | QGuiApplication、窗口管理 |
| Qt6::Quick | Qt6::Quick | QML 引擎、Qt Quick、Controls 2 Material |
| Qt6::Network | Qt6::Network | QNetworkAccessManager（下载/上传） |
| Qt6::Core | Qt6::Core | QSettings（通过 QtCore.Settings QML 类型） |

**Storage**: QSettings（OS 原生：Android SharedPreferences / Windows 注册表），无本地数据库  
**Testing**: Qt Test（QML TestCase），手动设备测试  
**Target Platform**: Android API 24+（arm64-v8a）/ Windows 10 64-bit  
**Project Type**: 独立 Qt Quick 移动/桌面应用  
**Performance Goals**: 文件列表加载 ≤3 s；滚动 500 条目 60 fps；下载进度更新 ≥1 Hz  
**Constraints**: 零修改现有 `src/` 代码（P1/P2）；单套 QML 文件同时构建两平台；`ui/` 为独立 CMake 项目  
**Scale/Scope**: 个人使用，同一时间 ≤5 并发传输任务

---

## Constitution Check

项目 constitution 模板尚未填写，无 constitution 门控规则适用。无违例。

---

## Project Structure

### Documentation (this feature)

```text
specs/002-qt6-qml-ui/
├── plan.md          ← 本文件
├── research.md      ← Phase 0：技术选型决策
├── data-model.md    ← Phase 1：数据模型与 C++ 桥接类设计
├── quickstart.md    ← Phase 1：构建/配置/运行指南
├── contracts/
│   └── http-api.md  ← Phase 1：现有 API 契约 + 新增上传端点
└── tasks.md         ← Phase 2（由 /speckit-tasks 生成）
```

### Source Code

```text
ui/                              # 独立 CMake 项目（不挂根 CMakeLists.txt）
├── CMakeLists.txt               # find_package Qt6, qt_add_qml_module
├── src/
│   ├── main.cpp                 # QGuiApp + QQuickStyle("Material") + QQmlEngine
│   └── TransferManager.cpp/.h  # QObject 单例：下载/上传队列，暴露到 QML 上下文
└── qml/
    ├── main.qml                 # ApplicationWindow + StackView + BottomNavBar
    ├── FileListPage.qml         # XHR GET /api/files → 递归 ListModel 展示
    ├── SettingsPage.qml         # QtCore.Settings 持久化 serverUrl/folder/auth
    └── DownloadPage.qml         # TransferManager.tasks 列表 + 进度条

android/                         # 在 ui/ 内
└── android/
    └── AndroidManifest.xml      # INTERNET + READ_MEDIA_IMAGES/VIDEO/AUDIO 权限

# ── 已有文件（P1/P2 零修改）─────────────────────────────────────────
src/http/server.cpp              # P3 上传时追加 2 行（#include + svr.Post 注册）
src/http/file_upload.h/cpp       # P3 新增：multipart 解析 + 调用现有 uploader

# ── 已有文件（完全不动）──────────────────────────────────────────────
CMakeLists.txt                   # 根构建文件，不修改
src/ （其余所有文件）            # 不修改
```

**Structure Decision**: `ui/` 独立 CMake 项目，与后端完全解耦。UI 通过 HTTP 与 mailfs 服务通信，无 C++ 代码共享，零修改约束最易满足。P3 上传功能在 `src/http/` 新增文件，`server.cpp` 仅 2 行变更。

---

## Complexity Tracking

> 无 constitution 违例，本节无需填写。
