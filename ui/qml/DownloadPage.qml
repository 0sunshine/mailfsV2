import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Page {
    id: root
    background: Rectangle { color: "#F2F4F8" }

    header: Rectangle {
        width: parent.width
        height: 50
        color: "#FFFFFF"

        Rectangle {
            anchors { bottom: parent.bottom; left: parent.left; right: parent.right }
            height: 1; color: "#E0E4EF"
        }

        Label {
            anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
            text: "传输队列"
            font.pixelSize: 15; font.weight: Font.Medium
            color: "#1A2040"
        }

        Item {
            visible: transferManager.tasks.length > 0
            anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
            width: 36; height: 36

            Rectangle {
                anchors.fill: parent; radius: 18
                color: clearArea.containsMouse ? "#FFF0F2" : "transparent"
                Behavior on color { ColorAnimation { duration: 100 } }
            }
            Label {
                anchors.centerIn: parent
                text: "✕"; font.pixelSize: 13
                color: clearArea.containsMouse ? "#E04060" : "#9AA8CC"
                Behavior on color { ColorAnimation { duration: 100 } }
            }
            MouseArea {
                id: clearArea; anchors.fill: parent; hoverEnabled: true
                onClicked: transferManager.clearCompleted()
            }
        }
    }

    // Empty state
    Item {
        anchors.fill: parent
        visible: transferManager.tasks.length === 0

        Column {
            anchors.centerIn: parent
            spacing: 14

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "↕"
                font.pixelSize: 44
                color: "#C0C8DC"
            }
            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "暂无传输任务"
                font.pixelSize: 13
                color: "#8090B8"
            }
        }
    }

    ListView {
        anchors.fill: parent
        model: transferManager.tasks
        visible: transferManager.tasks.length > 0
        clip: true
        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
            contentItem: Rectangle { implicitWidth: 4; radius: 2; color: "#2A3D6A" }
            background: Rectangle { color: "transparent" }
        }

        delegate: Item {
            width: parent ? parent.width : 0
            height: 76

            Rectangle {
                anchors { fill: parent; leftMargin: 10; rightMargin: 10; topMargin: 4; bottomMargin: 4 }
                radius: 8
                color: "#FFFFFF"
                border.color: modelData.status === 3 ? "#F8CCCC"
                            : modelData.status === 2 ? "#C0E8D0"
                            : "#E0E5F0"
                border.width: 1

                ColumnLayout {
                    anchors { fill: parent; margins: 12 }
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        // Status icon
                        Rectangle {
                            width: 28; height: 28; radius: 14
                            color: modelData.status === 3 ? "#FFF0F0"
                                 : modelData.status === 2 ? "#EDFAF3"
                                 : modelData.status === 1 ? "#EEF2FF"
                                 : "#F4F5FA"
                            border.color: modelData.status === 3 ? "#E08080"
                                        : modelData.status === 2 ? "#50B878"
                                        : modelData.status === 1 ? "#6A9AFF"
                                        : "#C0C8E0"
                            border.width: 1

                            Label {
                                anchors.centerIn: parent
                                text:  modelData.status === 3 ? "✗"
                                     : modelData.status === 2 ? "✓"
                                     : modelData.status === 1 ? "↓"
                                     : "…"
                                font.pixelSize: 12
                                color: modelData.status === 3 ? "#D03030"
                                     : modelData.status === 2 ? "#30A060"
                                     : modelData.status === 1 ? "#3D6AEA"
                                     : "#9AA8CC"
                            }
                        }

                        Label {
                            text: modelData.fileName
                            font.pixelSize: 13
                            color: "#1A2040"
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }

                        // Status chip
                        Rectangle {
                            radius: 9; height: 20
                            width: chipLbl.implicitWidth + 14
                            color: modelData.status === 2 ? "#EDFAF3"
                                 : modelData.status === 3 ? "#FFF0F0"
                                 : modelData.status === 1 ? "#EEF2FF"
                                 : "#F4F5FA"
                            border.color: modelData.status === 2 ? "#50B878"
                                        : modelData.status === 3 ? "#E08080"
                                        : modelData.status === 1 ? "#8AACEE"
                                        : "#C0C8E0"
                            border.width: 1

                            Label {
                                id: chipLbl
                                anchors.centerIn: parent
                                text:  modelData.status === 0 ? "等待"
                                     : modelData.status === 1 ? "传输中"
                                     : modelData.status === 2 ? "完成"
                                     :                          "失败"
                                font.pixelSize: 10
                                color: modelData.status === 2 ? "#30A060"
                                     : modelData.status === 3 ? "#D03030"
                                     : modelData.status === 1 ? "#3D6AEA"
                                     : "#9AA8CC"
                            }
                        }

                        Item {
                            visible: modelData.status === 1
                            width: 22; height: 22

                            Rectangle {
                                anchors.fill: parent; radius: 11
                                color: cancelArea.containsMouse ? "#FFE8EC" : "transparent"
                                border.color: cancelArea.containsMouse ? "#E04060" : "transparent"
                                border.width: 1
                            }
                            Label {
                                anchors.centerIn: parent
                                text: "✕"; font.pixelSize: 10
                                color: cancelArea.containsMouse ? "#CC2040" : "#C0C8DC"
                            }
                            MouseArea {
                                id: cancelArea; anchors.fill: parent; hoverEnabled: true
                                onClicked: transferManager.cancelTask(modelData.id)
                            }
                        }
                    }

                    ProgressBar {
                        Layout.fillWidth: true
                        Layout.leftMargin: 38
                        value: (modelData.bytesTotal > 0)
                               ? modelData.bytesTransferred / modelData.bytesTotal
                               : (modelData.status === 2 ? 1 : 0)
                        indeterminate: modelData.status === 1 && modelData.bytesTotal <= 0

                        background: Rectangle {
                            implicitHeight: 3; radius: 1.5
                            color: "#E4E8F4"
                        }
                        contentItem: Rectangle {
                            width: parent.visualPosition * parent.width
                            height: 3; radius: 1.5
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0.0; color: modelData.status === 3 ? "#CC2020" : "#4D7AFF" }
                                GradientStop { position: 1.0; color: modelData.status === 3 ? "#FF4040" : "#8457E6" }
                            }
                        }
                    }

                    Label {
                        visible: modelData.status === 3 && modelData.errorString !== ""
                        Layout.fillWidth: true; Layout.leftMargin: 38
                        text: modelData.errorString
                        font.pixelSize: 11; color: "#CC2020"
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}
