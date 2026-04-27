import QtQuick
import QtQuick.Controls
import Qt.labs.platform as Platform

Page {
    id: root

    property string serverUrl:  "http://localhost:8080"
    property string folder:     ""
    property string basicUser:  ""
    property string basicPass:  ""

    function reload() { loadFiles() }

    property var    treeData:     ({})
    property int    loadState:    0
    property string errorMsg:     ""
    property string selectedPath: ""

    ListModel { id: fileModel }

    Component.onCompleted: loadFiles()

    background: Rectangle { color: "#F2F4F8" }

    // ── Load ──────────────────────────────────────────────────────────────
    function loadFiles() {
        if (folder === "") { loadState = 3; errorMsg = "请先在设置中填写邮箱文件夹"; return }
        loadState = 1
        fileModel.clear()
        var xhr = new XMLHttpRequest()
        xhr.open("GET", serverUrl + "/api/files?folder=" + encodeURIComponent(folder))
        xhr.timeout = 20000
        if (basicUser !== "")
            xhr.setRequestHeader("Authorization", "Basic " + Qt.btoa(basicUser + ":" + basicPass))
        xhr.ontimeout = function() { loadState = 3; errorMsg = "连接超时" }
        xhr.onerror   = function() { loadState = 3; errorMsg = "无法连接服务器" }
        xhr.onreadystatechange = function() {
            if (xhr.readyState !== XMLHttpRequest.DONE) return
            if (xhr.status === 200) {
                try {
                    treeData = JSON.parse(xhr.responseText)
                    autoExpand(treeData)
                    refreshModel()
                    loadState = 2
                } catch(e) { loadState = 3; errorMsg = "解析失败: " + e }
            } else if (xhr.status === 0) {
                loadState = 3; errorMsg = "无法连接服务器"
            } else {
                loadState = 3; errorMsg = "HTTP " + xhr.status
            }
        }
        xhr.send()
    }

    function autoExpand(node) {
        var ch = node.children
        if (!ch) return
        var keys = Object.keys(ch)
        var hasFile = keys.some(function(k) { return ch[k].type === "file" })
        if (!hasFile && keys.length > 0) node._expanded = true
        for (var i = 0; i < keys.length; i++)
            if (ch[keys[i]].type === "dir") autoExpand(ch[keys[i]])
    }

    function refreshModel() {
        fileModel.clear()
        buildVisible(treeData, 0, "")
    }

    function buildVisible(node, depth, parentPath) {
        var ch = node.children
        if (!ch) return
        var keys = Object.keys(ch).sort()
        for (var i = 0; i < keys.length; i++) {
            var name  = keys[i]
            var child = ch[name]
            var fullPath = parentPath !== "" ? (parentPath + "/" + name) : name
            fileModel.append({
                itemName:  name,
                itemType:  child.type,
                localPath: child.type === "file" ? (child.local_path || "") : fullPath,
                fileSize:  child.file_size || 0,
                depth:     depth,
                expanded:  child._expanded || false
            })
            if (child.type === "dir" && child._expanded)
                buildVisible(child, depth + 1, fullPath)
        }
    }

    function toggleDir(treePath) {
        var parts = treePath.split("/").filter(function(p) { return p !== "" })
        var node = treeData
        for (var i = 0; i < parts.length; i++) {
            if (!node.children || !node.children[parts[i]]) return
            node = node.children[parts[i]]
        }
        node._expanded = !node._expanded
        refreshModel()
    }

    // ── Dialogs ───────────────────────────────────────────────────────────
    property string pendingFileName:  ""
    property string pendingLocalPath: ""

    Platform.FolderDialog {
        id: saveFolderDialog
        title: "选择保存目录"
        onAccepted: {
            var dir = folder.toString().replace("file:///", "").replace("file://", "/")
            transferManager.startDownload(
                root.folder, root.pendingLocalPath,
                root.pendingFileName, dir + "/" + root.pendingFileName)
        }
    }

    Platform.FileDialog {
        id: uploadDialog
        title: "选择要上传的文件"
        onAccepted: {
            var path = file.toString().replace("file:///", "").replace("file://", "/")
            transferManager.startUpload(root.folder, path)
        }
    }

    // ── Header ────────────────────────────────────────────────────────────
    header: Rectangle {
        width: parent.width
        height: 50
        color: "#FFFFFF"

        Rectangle {
            anchors { bottom: parent.bottom; left: parent.left; right: parent.right }
            height: 1; color: "#E0E4EF"
        }

        Row {
            anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
            spacing: 8

            Label {
                text: "📁"
                font.pixelSize: 16
                anchors.verticalCenter: parent.verticalCenter
            }

            Label {
                text: root.folder ? root.folder.split("/").pop() : "文件"
                font.pixelSize: 15; font.weight: Font.Medium
                color: "#1A2040"
                anchors.verticalCenter: parent.verticalCenter
                elide: Text.ElideRight
                width: root.width - 100
            }
        }

        // Refresh button
        Item {
            anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
            width: 36; height: 36

            Rectangle {
                anchors.fill: parent; radius: 18
                color: rfArea.containsMouse ? "#EEF2FF" : "transparent"
                Behavior on color { ColorAnimation { duration: 100 } }
            }
            Label {
                anchors.centerIn: parent
                text: loadState === 1 ? "…" : "↺"
                font.pixelSize: 16
                color: rfArea.containsMouse ? "#4D7AFF" : "#9AA8CC"
                Behavior on color { ColorAnimation { duration: 100 } }
            }
            MouseArea {
                id: rfArea
                anchors.fill: parent
                hoverEnabled: true
                enabled: loadState !== 1
                onClicked: loadFiles()
            }
        }
    }

    // ── Loading ───────────────────────────────────────────────────────────
    Item {
        anchors.fill: parent
        visible: loadState === 1

        Column {
            anchors.centerIn: parent
            spacing: 16

            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 32; height: 32; radius: 16
                color: "transparent"
                border.color: "#4D7AFF"; border.width: 2
                opacity: 0.7

                RotationAnimation on rotation {
                    from: 0; to: 360; duration: 1200
                    loops: Animation.Infinite; running: true
                }

                Rectangle {
                    width: 8; height: 8; radius: 4
                    color: "#4D7AFF"
                    anchors { top: parent.top; horizontalCenter: parent.horizontalCenter }
                    anchors.topMargin: -4
                }
            }

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "同步中…"
                font.pixelSize: 13
                color: "#8090B8"
            }
        }
    }

    // ── Error / Empty ─────────────────────────────────────────────────────
    Item {
        anchors.fill: parent
        visible: loadState === 3 || (loadState === 2 && fileModel.count === 0)

        Column {
            anchors.centerIn: parent
            spacing: 14
            width: parent.width - 48

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: loadState === 3 ? "⚠" : "◻"
                font.pixelSize: 40
                color: loadState === 3 ? "#E04040" : "#C0C8DC"
            }
            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: loadState === 3 ? errorMsg : "文件夹为空"
                font.pixelSize: 13
                color: loadState === 3 ? "#CC3030" : "#8090B8"
                wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
            }
            Item {
                visible: loadState === 3
                anchors.horizontalCenter: parent.horizontalCenter
                width: retryBtn.implicitWidth + 32; height: 36

                Rectangle {
                    anchors.fill: parent; radius: 8
                    color: retryArea.containsMouse ? "#E8EEFF" : "#F0F2FA"
                    border.color: retryArea.containsMouse ? "#4D7AFF" : "#C8D0E8"
                    border.width: 1
                    Behavior on color { ColorAnimation { duration: 100 } }
                }
                Label {
                    id: retryBtn
                    anchors.centerIn: parent
                    text: "重试"
                    font.pixelSize: 13
                    color: retryArea.containsMouse ? "#3D6AEA" : "#6878A8"
                    Behavior on color { ColorAnimation { duration: 100 } }
                }
                MouseArea {
                    id: retryArea; anchors.fill: parent
                    hoverEnabled: true; onClicked: loadFiles()
                }
            }
        }
    }

    // ── File list ─────────────────────────────────────────────────────────
    ListView {
        id: listView
        anchors.fill: parent
        model: fileModel
        visible: loadState === 2 && fileModel.count > 0
        clip: true
        Rectangle { anchors.fill: parent; color: "#F2F4F8"; z: -1 }
        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
            contentItem: Rectangle {
                implicitWidth: 4; radius: 2
                color: "#2A3D6A"
                opacity: parent.active ? 1.0 : 0.5
            }
            background: Rectangle { color: "transparent" }
        }

        delegate: FileItem {
            depth:      model.depth
            itemType:   model.itemType
            itemName:   model.itemName
            localPath:  model.localPath
            fileSize:   model.fileSize
            expanded:   model.expanded
            isSelected: model.localPath === root.selectedPath && model.itemType === "file"

            onDownloadRequested: {
                root.pendingFileName  = model.itemName
                root.pendingLocalPath = model.localPath
                saveFolderDialog.open()
            }
            onToggleRequested: toggleDir(model.localPath)
            onSelectRequested: root.selectedPath = model.localPath
        }
    }

    // ── Upload FAB ────────────────────────────────────────────────────────
    Item {
        anchors { bottom: parent.bottom; right: parent.right; margins: 16 }
        width: 48; height: 48
        visible: loadState === 2

        // Glow halo
        Rectangle {
            anchors { fill: parent; margins: -4 }
            radius: 28
            color: "transparent"
            border.color: "#4D7AFF"
            border.width: 1
            opacity: fabArea.containsMouse ? 0.5 : 0.2
            Behavior on opacity { NumberAnimation { duration: 150 } }
        }

        Rectangle {
            anchors.fill: parent; radius: 24
            gradient: Gradient {
                orientation: Gradient.Vertical
                GradientStop { position: 0.0; color: fabArea.containsMouse ? "#4D7AFF" : "#2A4AB0" }
                GradientStop { position: 1.0; color: fabArea.containsMouse ? "#7C4DFF" : "#3D2A80" }
            }
            Behavior on gradient { ColorAnimation { duration: 150 } }
        }

        Label {
            anchors.centerIn: parent
            text: "＋"
            font.pixelSize: 22; font.weight: Font.Light
            color: "white"
        }

        MouseArea {
            id: fabArea; anchors.fill: parent
            hoverEnabled: true; cursorShape: Qt.PointingHandCursor
            onClicked: uploadDialog.open()
        }
    }
}
