# Research: Qt6 QML 跨平台 UI

**Branch**: `002-qt6-qml-ui` | **Date**: 2026-04-24

---

## R-001: UI 模块独立性策略

**Decision**: `ui/` 作为独立 CMake 项目，不挂在根 `CMakeLists.txt` 下。  
**Rationale**: 规格要求尽量不修改已有文件。UI 与后端仅通过 HTTP 通信，无需共享 C++ 代码，独立项目完全可行。构建时进入 `ui/` 单独运行 CMake，零修改已有文件。  
**Alternatives considered**: 在根 `CMakeLists.txt` 加 `option(BUILD_UI)` + `add_subdirectory(ui)` — 需改动根文件，被排除。

---

## R-002: Qt6 Quick + Material 样式配置

**Decision**: `QQuickStyle::setStyle("Material")` 在 `main.cpp` 中于 `QQmlApplicationEngine` 加载前调用；QML 中 `import QtQuick.Controls`（Controls 2 自动选用 Material 主题）。  
**Rationale**: Qt 6.5 LTS Material 样式开箱即用，Android/Windows 共用同一 QML，只需 `find_package(Qt6 COMPONENTS Quick Controls)`。  
**Alternatives considered**: Fusion / Universal 样式 — 不符合安卓 Material 风格要求。

---

## R-003: HTTP 通信方式

**Decision**: QML 层用 `XMLHttpRequest`（内建，无需额外模块）做 GET `/api/files`；文件下载用 C++ `QNetworkAccessManager` + `QNetworkReply` 暴露进度信号到 QML（因需精确进度和写磁盘）。  
**Rationale**: 文件列表请求小而简单，XHR 足够。下载需要流式写文件 + 进度回调，C++ bridge 必要。  
**Alternatives considered**: 全 C++ bridge — 增加代码量，对简单 GET 请求无优势。

---

## R-004: 文件选择器（Android）

**Decision**: 使用 `Qt.labs.platform.FileDialog`（Qt 6.5 已支持 Android Scoped Storage API 30+）。  
**Rationale**: Qt 官方方案，跨平台接口一致，无需手写 JNI/SAF 代码。  
**Alternatives considered**: 直接调用 Android SAF via JNI — 复杂，非必要。

---

## R-005: 文件上传（P3）

**Decision**: 后端新增 `POST /upload` HTTP 端点（新文件 `src/http/file_upload.h/cpp`），仅需在 `server.cpp` 增加两行注册路由；UI 侧用 `QHttpMultiPart` 发送文件。  
**Rationale**: 现有后端无上传 HTTP 端点，P3 功能需最小化改动现有代码；`server.cpp` 变更仅 2 行（`#include` + `svr.Post(...)` 调用），符合"尽量不改"原则。  
**Alternatives considered**: UI 调用 CLI 命令行工具 — 在 Android 上不可行，排除。

---

## R-006: 配置持久化

**Decision**: 使用 `import QtCore; Settings { ... }` (Qt 6.4+ 新 QtCore QML 模块，替代 `Qt.labs.settings`)。  
**Rationale**: 纯 QML 方案，零 C++ 代码，自动映射到 Android SharedPreferences / Windows 注册表。  
**Alternatives considered**: QSettings C++ context property — 功能相同但需额外 C++ 代码，不符合"精简"要求。

---

## R-007: 现有 HTTP API 结构

从 `src/http/server.cpp` 和 `file_list.cpp` 读取确认：

| 端点 | 方法 | 参数 | 返回 |
|------|------|------|------|
| `/api/files` | GET | `folder` (必填) | JSON 树（`type/name/local_path/file_size/create_time`） |
| `/download` | GET | `folder`, `path` | 二进制流，支持 Range |

JSON 树结构：
```json
{
  "type": "root",
  "children": {
    "dirname": {
      "type": "dir", "name": "dirname",
      "children": {
        "file.txt": {
          "type": "file", "name": "file.txt",
          "local_path": "dirname/file.txt",
          "file_size": 1024, "create_time": 1700000000
        }
      }
    }
  }
}
```

---

## R-008: CMake 最小配置（Qt6 + Android + Windows）

```cmake
find_package(Qt6 6.5 REQUIRED COMPONENTS Gui Quick Network Core)
qt_add_executable(mailfs-ui src/main.cpp)
qt_add_qml_module(mailfs-ui
    URI MailfsUI VERSION 1.0
    QML_FILES qml/main.qml qml/FileListPage.qml
              qml/SettingsPage.qml qml/DownloadPage.qml
)
target_link_libraries(mailfs-ui PRIVATE Qt6::Gui Qt6::Quick Qt6::Network Qt6::Core)
# Android: 需设置 QT_ANDROID_PACKAGE_SOURCE_DIR
if(ANDROID)
    set(QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
endif()
```

Qt6 模块清单：`Qt6::Gui`（窗口）`Qt6::Quick`（QML/Qt Quick）`Qt6::Network`（HTTP 下载）`Qt6::Core`（QSettings/文件I/O）。
