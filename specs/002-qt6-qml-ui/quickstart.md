# Quickstart: Qt6 QML UI 构建与运行

**Branch**: `002-qt6-qml-ui` | **Date**: 2026-04-24

---

## 前置条件

| 工具 | 版本 | 说明 |
|------|------|------|
| Qt 6.5 LTS | ≥ 6.5.0 | 安装时勾选 Qt Quick / Qt Quick Controls / Android 工具链 |
| CMake | ≥ 3.20 | Qt 安装包自带或系统安装 |
| Android NDK | r25c + | Qt 安装向导配置 |
| JDK | 17 | Android 构建必需 |
| Ninja | 任意 | 推荐构建系统 |

Qt 安装路径示例：`C:\Qt\6.5.3\msvc2019_64`（Windows）

---

## Windows 桌面构建

```bash
cd ui
cmake -B build -G Ninja \
  -DCMAKE_PREFIX_PATH="C:/Qt/6.5.3/msvc2019_64" \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/mailfs-ui.exe
```

---

## Android 构建（命令行）

```bash
cd ui
cmake -B build-android -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-24 \
  -DQT_ANDROID_BUILD_ALL_ABIS=ON \
  -DCMAKE_PREFIX_PATH="C:/Qt/6.5.3/android_arm64_v8a" \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-android --target mailfs-ui_apk
```

APK 输出：`build-android/android-build/build/outputs/apk/release/android-build-release-unsigned.apk`

---

## Qt Creator（推荐开发环境）

1. File → Open Project → 选择 `ui/CMakeLists.txt`
2. Kit 选择：`Qt 6.5.x (Desktop)` 或 `Qt 6.5.x (Android arm64-v8a)`
3. Run → 直接部署到设备或模拟器

---

## 运行前提：启动 mailfs HTTP 服务

```bash
# 在项目根目录（已构建 mailfs CLI）
./build/mailfs serve --host 0.0.0.0 --port 8080
```

Android 真机测试时，将 `serverUrl` 设置为电脑的局域网 IP（如 `http://192.168.1.100:8080`）。

---

## 配置界面

首次启动进入设置页，填写：
- **Server URL**: `http://<host>:<port>`（默认 `http://localhost:8080`）
- **Folder**: mailfs 邮箱文件夹名（如 `INBOX.mailfs`）
- **Username / Password**: Basic Auth（可留空）

配置自动持久化，下次启动无需重填。

---

## 目录结构（已实现）

```text
ui/
├── CMakeLists.txt            # 独立 Qt6 项目，不依赖根 CMakeLists.txt
├── src/
│   ├── main.cpp              # QGuiApp + QQuickStyle("Material") + QQmlEngine
│   ├── TransferManager.h     # 下载/上传管理器接口
│   └── TransferManager.cpp   # QNetworkAccessManager 实现，流式下载/上传
├── qml/
│   ├── main.qml              # ApplicationWindow + StackLayout + TabBar + Settings
│   ├── FileItem.qml          # 文件/目录列表行组件（含下载按钮）
│   ├── FileListPage.qml      # XHR 文件树 + 目录展开/折叠 + 上传 FAB
│   ├── DownloadPage.qml      # 传输任务列表 + 进度条
│   └── SettingsPage.qml      # 服务器配置表单 + Toast 提示
└── android/
    └── AndroidManifest.xml   # 权限: INTERNET, READ_MEDIA_*
```

## 后端变更（最小化）

`src/http/file_upload.h/cpp` 新增（POST /upload 端点）；  
`src/http/server.cpp` 增加 1 行 include + 1 行路由注册；  
`src/CMakeLists.txt` 增加 `http/file_upload.cpp` 到源列表。
