import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: root
    visible: true
    width: 400
    height: 700
    title: "mailfs"

    Material.theme: Material.Light
    Material.background: "#F2F4F8"
    Material.primary: "#4D7AFF"
    Material.accent: "#4D7AFF"

    Settings {
        id: cfg
        property string serverUrl: "http://localhost:8080"
        property string imapHost:  "imap.qq.com"
        property int    imapPort:  993
        property string email:     ""
        property string authCode:  ""
        property string folder:    "其他文件夹/codex测试"
    }

    function syncTransferManager() { transferManager.setBaseUrl(cfg.serverUrl) }

    property bool serverOnline: false
    property bool checking:     false

    function checkConnection() {
        if (checking || cfg.serverUrl === "") return
        checking = true
        var xhr = new XMLHttpRequest()
        xhr.open("GET", cfg.serverUrl + "/api/files?folder=")
        xhr.timeout = 5000
        xhr.ontimeout  = function() { serverOnline = false; checking = false }
        xhr.onerror    = function() { serverOnline = false; checking = false }
        xhr.onreadystatechange = function() {
            if (xhr.readyState !== XMLHttpRequest.DONE) return
            var wasOnline = root.serverOnline
            root.serverOnline = xhr.status > 0
            if (!wasOnline && root.serverOnline) fileListPage.reload()
            checking = false
        }
        xhr.send()
    }

    function pushImapConfig(host, port, user, pass) {
        if (cfg.serverUrl === "") return
        var xhr = new XMLHttpRequest()
        xhr.open("POST", cfg.serverUrl + "/config")
        xhr.setRequestHeader("Content-Type", "application/json")
        xhr.send(JSON.stringify({host: host, port: port, user: user, pass: pass}))
    }

    function autoStartServer() {
        var exe = Qt.application.arguments[0].replace(/\\/g, "/")
        var dir = exe.substring(0, exe.lastIndexOf("/") + 1)
        serverManager.start(dir + "mailfs" + (Qt.platform.os === "windows" ? ".exe" : ""))
    }

    Component.onCompleted: {
        syncTransferManager()
        autoStartServer()
        serverStartTimer.start()
    }

    Timer { id: serverStartTimer; interval: 1500; repeat: false; onTriggered: checkConnection() }
    Timer { id: pollTimer; interval: 5000; repeat: true; running: true; onTriggered: checkConnection() }
    Timer {
        id: serverRestartTimer; interval: 1000; repeat: false
        onTriggered: { autoStartServer(); serverStartTimer.start(); fileListPage.reload() }
    }

    // ── Window background ─────────────────────────────────────────────────
    background: Rectangle { color: "#F2F4F8" }

    // ── Header ────────────────────────────────────────────────────────────
    header: Rectangle {
        width: parent.width
        height: 56
        color: "#FFFFFF"

        // Bottom shadow line
        Rectangle {
            anchors { bottom: parent.bottom; left: parent.left; right: parent.right }
            height: 1; color: "#E0E4EF"
        }

        // App name
        Row {
            anchors.centerIn: parent
            spacing: 8

            // Logo mark
            Rectangle {
                width: 24; height: 24; radius: 6
                anchors.verticalCenter: parent.verticalCenter
                gradient: Gradient {
                    orientation: Gradient.Vertical
                    GradientStop { position: 0.0; color: "#4D7AFF" }
                    GradientStop { position: 1.0; color: "#7C4DFF" }
                }
                Label {
                    anchors.centerIn: parent
                    text: "M"; font.pixelSize: 12; font.weight: Font.Bold
                    color: "white"
                }
            }

            Label {
                text: "mailfs"
                font.pixelSize: 17
                font.weight: Font.Medium
                font.letterSpacing: 1
                color: "#1A2040"
                anchors.verticalCenter: parent.verticalCenter
            }
        }

        // Status indicator
        Row {
            anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
            spacing: 5
            visible: !root.checking

            Rectangle {
                width: 8; height: 8; radius: 4
                anchors.verticalCenter: parent.verticalCenter
                color: root.serverOnline ? "#22C55E" : "#EF4444"
            }
            Label {
                text: root.serverOnline ? "在线" : "离线"
                font.pixelSize: 11
                color: root.serverOnline ? "#16A34A" : "#DC2626"
                anchors.verticalCenter: parent.verticalCenter
            }
        }

        BusyIndicator {
            anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
            running: root.checking; visible: root.checking
            width: 22; height: 22
        }
    }

    // ── Pages ─────────────────────────────────────────────────────────────
    StackLayout {
        anchors { top: parent.top; left: parent.left; right: parent.right; bottom: tabBar.top }
        currentIndex: tabBar.currentIndex

        FileListPage {
            id: fileListPage
            serverUrl: cfg.serverUrl
            folder:    cfg.folder
        }

        DownloadPage {}

        SettingsPage {
            initialServerUrl: cfg.serverUrl
            initialImapHost:  cfg.imapHost
            initialImapPort:  cfg.imapPort
            initialEmail:     cfg.email
            initialAuthCode:  cfg.authCode
            initialFolder:    cfg.folder

            onSaved: function(serverUrl, imapHost, imapPort, email, authCode, folder) {
                cfg.serverUrl = serverUrl
                cfg.imapHost  = imapHost
                cfg.imapPort  = imapPort
                cfg.email     = email
                cfg.authCode  = authCode
                cfg.folder    = folder
                syncTransferManager()
                pushImapConfig(imapHost, imapPort, email, authCode)
                serverManager.stop()
                serverRestartTimer.start()
            }
        }
    }

    // ── Tab bar ───────────────────────────────────────────────────────────
    Rectangle {
        id: tabBar
        anchors { bottom: parent.bottom; left: parent.left; right: parent.right }
        height: 58
        color: "#FFFFFF"
        property int currentIndex: 0

        // Top shadow line
        Rectangle {
            anchors { top: parent.top; left: parent.left; right: parent.right }
            height: 1; color: "#E0E4EF"
        }

        Row {
            anchors.fill: parent

            Repeater {
                model: [
                    { icon: "☰", label: "文件" },
                    { icon: "↕", label: "传输" },
                    { icon: "⚙", label: "设置" }
                ]

                delegate: Item {
                    width: tabBar.width / 3
                    height: tabBar.height

                    // Ripple bg on press
                    Rectangle {
                        anchors.fill: parent
                        color: tabTap.pressed ? "#F0F4FF" : "transparent"
                        Behavior on color { ColorAnimation { duration: 80 } }
                    }

                    Column {
                        anchors.centerIn: parent
                        spacing: 2

                        // Icon pill — filled when active
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: 48; height: 26; radius: 13
                            color: tabBar.currentIndex === index ? "#E8EEFF" : "transparent"
                            Behavior on color { ColorAnimation { duration: 150 } }

                            Label {
                                anchors.centerIn: parent
                                text: modelData.icon
                                font.pixelSize: 16
                                color: tabBar.currentIndex === index ? "#4D7AFF" : "#9AA8CC"
                                Behavior on color { ColorAnimation { duration: 150 } }
                            }
                        }

                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: modelData.label
                            font.pixelSize: 10
                            font.weight: tabBar.currentIndex === index ? Font.Medium : Font.Normal
                            color: tabBar.currentIndex === index ? "#4D7AFF" : "#9AA8CC"
                            Behavior on color { ColorAnimation { duration: 150 } }
                        }
                    }

                    MouseArea {
                        id: tabTap
                        anchors.fill: parent
                        onClicked: tabBar.currentIndex = index
                    }
                }
            }
        }
    }
}
