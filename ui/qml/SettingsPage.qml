import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Page {
    id: root

    property string initialServerUrl: "http://localhost:8080"
    property string initialImapHost:  "imap.qq.com"
    property int    initialImapPort:  993
    property string initialEmail:     ""
    property string initialAuthCode:  ""
    property string initialFolder:    "其他文件夹/codex测试"

    signal saved(string serverUrl, string imapHost, int imapPort,
                 string email, string authCode, string folder)

    property string editServerUrl: initialServerUrl
    property string editImapHost:  initialImapHost
    property int    editImapPort:  initialImapPort
    property string editEmail:     initialEmail
    property string editAuthCode:  initialAuthCode
    property string editFolder:    initialFolder

    onInitialServerUrlChanged: editServerUrl = initialServerUrl
    onInitialImapHostChanged:  editImapHost  = initialImapHost
    onInitialImapPortChanged:  editImapPort  = initialImapPort
    onInitialEmailChanged:     editEmail     = initialEmail
    onInitialAuthCodeChanged:  editAuthCode  = initialAuthCode
    onInitialFolderChanged:    editFolder    = initialFolder

    background: Rectangle { color: "#F2F4F8" }

    header: Rectangle {
        width: parent.width; height: 50
        color: "#FFFFFF"
        Rectangle {
            anchors { bottom: parent.bottom; left: parent.left; right: parent.right }
            height: 1; color: "#E0E4EF"
        }
        Label {
            anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
            text: "账户配置"
            font.pixelSize: 15; font.weight: Font.Medium; color: "#1A2040"
        }
    }

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true
        background: Rectangle { color: "#F2F4F8" }

        ColumnLayout {
            width: parent.width
            spacing: 0

            Item { height: 14 }

            // ── IMAP card ──────────────────────────────────────────────────
            Rectangle {
                Layout.fillWidth: true
                Layout.leftMargin: 12; Layout.rightMargin: 12
                radius: 8; color: "#FFFFFF"
                border.color: "#E0E5F0"; border.width: 1
                height: imapCol.implicitHeight + 20

                ColumnLayout {
                    id: imapCol
                    anchors { fill: parent; margins: 14 }
                    spacing: 10

                    // Section title
                    Row {
                        spacing: 8
                        Rectangle {
                            width: 3; height: 14; radius: 1.5
                            gradient: Gradient {
                                GradientStop { position: 0.0; color: "#4D7AFF" }
                                GradientStop { position: 1.0; color: "#8457E6" }
                            }
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Label {
                            text: "IMAP 邮箱"
                            font.pixelSize: 12; font.weight: Font.Medium
                            color: "#4A6AAA"
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }

                    DarkField { label: "邮箱地址";    text: root.editEmail;    placeholder: "xxxxxxxx@qq.com";    onEdited: function(v){ root.editEmail    = v }; hints: Qt.ImhEmailCharactersOnly }
                    DarkField { label: "授权码";      text: root.editAuthCode; placeholder: "16 位授权码";         onEdited: function(v){ root.editAuthCode = v }; password: true }
                    DarkField { label: "邮箱文件夹";  text: root.editFolder;   placeholder: "其他文件夹/codex测试"; onEdited: function(v){ root.editFolder   = v } }

                    RowLayout {
                        Layout.fillWidth: true; spacing: 8

                        ColumnLayout {
                            Layout.fillWidth: true; spacing: 4
                            Label { text: "IMAP 服务器"; font.pixelSize: 11; color: "#8090B8" }
                            DarkTextField {
                                Layout.fillWidth: true
                                text: root.editImapHost
                                placeholderText: text.length > 0 ? "" : "imap.qq.com"
                                inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoPredictiveText
                                onTextChanged: root.editImapHost = text
                            }
                        }
                        ColumnLayout {
                            width: 80; spacing: 4
                            Label { text: "端口"; font.pixelSize: 11; color: "#8090B8" }
                            DarkTextField {
                                width: 80
                                text: root.editImapPort
                                placeholderText: text.length > 0 ? "" : "993"
                                inputMethodHints: Qt.ImhDigitsOnly
                                onTextChanged: { var n = parseInt(text); if (!isNaN(n)) root.editImapPort = n }
                            }
                        }
                    }
                }
            }

            Item { height: 10 }

            // ── Advanced card ──────────────────────────────────────────────
            Rectangle {
                Layout.fillWidth: true
                Layout.leftMargin: 12; Layout.rightMargin: 12
                radius: 8; color: "#FFFFFF"
                border.color: "#EAECF4"; border.width: 1
                height: advCol.implicitHeight + 20

                ColumnLayout {
                    id: advCol
                    anchors { fill: parent; margins: 14 }
                    spacing: 10

                    Row {
                        spacing: 8
                        Rectangle {
                            width: 3; height: 14; radius: 1.5
                            color: "#C8D0E8"
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Label {
                            text: "高级设置"
                            font.pixelSize: 12; font.weight: Font.Medium
                            color: "#8090B8"
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }

                    DarkField { label: "HTTP 服务地址"; text: root.editServerUrl; placeholder: "http://localhost:8080"; onEdited: function(v){ root.editServerUrl = v } }
                }
            }

            Item { height: 16 }

            // ── Save button ────────────────────────────────────────────────
            Item {
                Layout.fillWidth: true
                Layout.leftMargin: 12; Layout.rightMargin: 12
                height: 44

                Rectangle {
                    anchors.fill: parent; radius: 8
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: saveArea.containsMouse ? "#2A4AB0" : "#1A3280" }
                        GradientStop { position: 1.0; color: saveArea.containsMouse ? "#5A30A0" : "#3A2070" }
                    }
                    border.color: saveArea.containsMouse ? "#4D7AFF" : "#2A3A80"
                    border.width: 1
                    Behavior on border.color { ColorAnimation { duration: 120 } }

                    // Glow halo
                    Rectangle {
                        anchors { fill: parent; margins: -3 }
                        radius: 11; color: "transparent"
                        border.color: "#4D7AFF"; border.width: 1
                        opacity: saveArea.containsMouse ? 0.3 : 0
                        Behavior on opacity { NumberAnimation { duration: 150 } }
                    }
                }

                Label {
                    anchors.centerIn: parent
                    text: "保存并应用"
                    font.pixelSize: 14; font.weight: Font.Medium
                    color: saveArea.containsMouse ? "#FFFFFF" : "#8AACEE"
                    Behavior on color { ColorAnimation { duration: 120 } }
                }

                MouseArea {
                    id: saveArea; anchors.fill: parent; hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.saved(root.editServerUrl, root.editImapHost, root.editImapPort,
                                   root.editEmail, root.editAuthCode, root.editFolder)
                        toast.show()
                    }
                }
            }

            Item { height: 10 }

            Label {
                Layout.fillWidth: true
                Layout.leftMargin: 12; Layout.rightMargin: 12
                text: "保存后 mailfs 服务将自动重启"
                font.pixelSize: 11; color: "#9AA8CC"
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
            }

            Item { height: 20 }
        }
    }

    // ── Toast ─────────────────────────────────────────────────────────────
    Rectangle {
        id: toast
        anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter; bottomMargin: 20 }
        width: toastLbl.implicitWidth + 36; height: 36; radius: 18
        color: "#EEF2FF"; opacity: 0; visible: opacity > 0
        border.color: "#8AACEE"; border.width: 1

        function show() { opacity = 1; toastTimer.restart() }

        Label {
            id: toastLbl; anchors.centerIn: parent
            text: "✓  配置已保存"
            font.pixelSize: 13; color: "#3D6AEA"
        }
        Behavior on opacity { NumberAnimation { duration: 200 } }
    }
    Timer { id: toastTimer; interval: 2200; onTriggered: toast.opacity = 0 }

    // ── Inline components ─────────────────────────────────────────────────
    component DarkField: ColumnLayout {
        property alias label:       lbl.text
        property alias text:        tf.text
        property string placeholder: ""
        property alias hints:       tf.inputMethodHints
        property bool  password:    false
        signal edited(string val)

        Layout.fillWidth: true
        spacing: 4
        Label { id: lbl; font.pixelSize: 11; color: "#8090B8" }
        DarkTextField {
            id: tf
            Layout.fillWidth: true
            // Only show placeholder when field is empty — prevents Material floating label overlap
            placeholderText: text.length > 0 ? "" : parent.placeholder
            echoMode: password ? TextInput.Password : TextInput.Normal
            onTextChanged: parent.edited(text)
        }
    }

    component DarkTextField: TextField {
        font.pixelSize: 13
        color: "#1A2040"
        placeholderTextColor: "#A0AACE"
        leftPadding: 10; rightPadding: 10

        background: Rectangle {
            radius: 6
            color: parent.activeFocus ? "#EEF2FF" : "#F8F9FC"
            border.color: parent.activeFocus ? "#5878CC" : "#D0D8EE"
            border.width: 1
            Behavior on border.color { ColorAnimation { duration: 120 } }
        }
    }
}
