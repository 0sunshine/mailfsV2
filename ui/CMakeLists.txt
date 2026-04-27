cmake_minimum_required(VERSION 3.20)
project(mailfs-ui VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Gui Quick QuickControls2 Network Core)
qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(mailfs-ui
    src/main.cpp
    src/TransferManager.cpp
    src/ServerManager.cpp
)

qt_add_qml_module(mailfs-ui
    URI MailfsUI
    VERSION 1.0
    QML_FILES
        qml/main.qml
        qml/FileListPage.qml
        qml/DownloadPage.qml
        qml/SettingsPage.qml
        qml/FileItem.qml
)

target_link_libraries(mailfs-ui PRIVATE
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Network
    Qt6::Core
)

set_target_properties(mailfs-ui PROPERTIES
    MACOSX_BUNDLE TRUE
)

if(ANDROID)
    set(QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
    set_target_properties(mailfs-ui PROPERTIES
        QT_ANDROID_TARGET_SDK_VERSION 34
        QT_ANDROID_MIN_SDK_VERSION 24
    )
endif()
