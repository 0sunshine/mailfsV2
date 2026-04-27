import QtQuick
import QtQuick.Controls

ItemDelegate {
    id: root

    property int    depth:      0
    property string itemType:   "file"
    property string itemName:   ""
    property string localPath:  ""
    property int    fileSize:   0
    property bool   expanded:   false
    property bool   isSelected: false

    signal downloadRequested()
    signal toggleRequested()
    signal selectRequested()

    width:  parent ? parent.width : 0
    height: 44
    padding: 0
    highlighted: false
    hoverEnabled: true

    // ── Tree connector lines ───────────────────────────────────────────────
    Repeater {
        model: root.depth
        Rectangle {
            x: 14 + index * 20 + 9
            y: 0; width: 1; height: root.height
            color: "#D8DEF0"
        }
    }

    // ── Selection left bar ─────────────────────────────────────────────────
    Rectangle {
        visible: root.isSelected
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
        width: 2
        color: "#4D7AFF"
        Rectangle {
            x: -3; y: 0; width: 10; height: parent.height
            color: "#4D7AFF"; opacity: 0.12
        }
    }

    // ── Content row ───────────────────────────────────────────────────────
    contentItem: Row {
        anchors {
            left:  parent.left;  leftMargin:  14 + root.depth * 20
            right: parent.right; rightMargin: 8
            verticalCenter: parent.verticalCenter
        }
        spacing: 8

        // Icon badge
        Rectangle {
            width: 22; height: 22
            radius: root.itemType === "dir" ? 5 : 4
            anchors.verticalCenter: parent.verticalCenter
            color:        iconBg()
            border.color: iconBorder()
            border.width: 1

            Label {
                anchors.centerIn: parent
                text:      iconText()
                color:     iconColor()
                font.pixelSize: root.itemType === "dir" ? 11 : 9
                font.weight: Font.Bold
                font.family: "Consolas, Courier New, monospace"
            }
        }

        // Name + size
        Column {
            anchors.verticalCenter: parent.verticalCenter
            spacing: 1
            width: parent.width - 22 - 8 - (root.itemType === "file" ? 34 : 0)
            clip: true

            Label {
                text: root.itemName
                font.pixelSize: 13
                color: root.isSelected ? "#1A2BCC"
                     : root.itemType === "dir" ? "#2A4AB0"
                     : "#1A2040"
                elide: Text.ElideRight
                width: parent.width
            }
            Label {
                visible: root.itemType === "file" && root.fileSize > 0
                text: formatSize(root.fileSize)
                font.pixelSize: 10
                color: "#9AA8CC"
            }
        }
    }

    // ── Download button ────────────────────────────────────────────────────
    Item {
        visible: root.itemType === "file"
        anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
        width: 26; height: 26

        Rectangle {
            anchors.fill: parent; radius: 13
            color:        dlArea.containsMouse ? "#E0E8FF" : "transparent"
            border.color: dlArea.containsMouse ? "#8AACEE" : "transparent"
            border.width: 1
        }
        Label {
            anchors.centerIn: parent
            text: "↓"; font.pixelSize: 13
            color: dlArea.containsMouse ? "#3D6AEA" : "#B0BEDC"
        }
        MouseArea {
            id: dlArea; anchors.fill: parent; hoverEnabled: true
            onClicked: { mouse.accepted = true; root.downloadRequested() }
        }
    }

    // ── Divider ───────────────────────────────────────────────────────────
    Rectangle {
        anchors { bottom: parent.bottom; left: parent.left; right: parent.right }
        height: 1; color: "#ECF0F8"
    }

    // ── Background ────────────────────────────────────────────────────────
    background: Rectangle {
        color: root.isSelected ? "#DDE6FF"
             : root.pressed    ? "#D4DCFF"
             : root.hovered    ? "#E8EEFF"
             : "#F2F4F8"
        Behavior on color { ColorAnimation { duration: 80 } }
    }

    onClicked: {
        if (root.itemType === "dir") root.toggleRequested()
        else root.selectRequested()
    }

    // ── Icon helpers ──────────────────────────────────────────────────────
    function iconBg() {
        if (root.itemType === "dir")                                     return "#E0EAFF"
        if (/\.(cpp|cc|cxx)$/i.test(root.itemName))                     return "#FFF0E8"
        if (/\.(h|hpp|hxx)$/i.test(root.itemName))                      return "#F5E8FF"
        if (/\.(md|markdown)$/i.test(root.itemName))                     return "#E8FFF0"
        if (/\.(mp4|mov|avi|mkv|flv)$/i.test(root.itemName))            return "#FFE8E8"
        if (/\.(jpg|jpeg|png|gif|bmp|webp|svg)$/i.test(root.itemName))  return "#E8FFF8"
        if (/\.(zip|rar|7z|tar|gz|bz2)$/i.test(root.itemName))         return "#F0E8FF"
        if (/\.(exe|msi|apk|dmg)$/i.test(root.itemName))               return "#FFF0E0"
        if (/\.(py)$/i.test(root.itemName))                             return "#E8F4FF"
        if (/\.(js|ts|jsx|tsx)$/i.test(root.itemName))                  return "#FFFAE8"
        return "#EDF0F8"
    }
    function iconBorder() {
        if (root.itemType === "dir")                                     return "#8AACEE"
        if (/\.(cpp|cc|cxx)$/i.test(root.itemName))                     return "#F08060"
        if (/\.(h|hpp|hxx)$/i.test(root.itemName))                      return "#CC80EE"
        if (/\.(md|markdown)$/i.test(root.itemName))                     return "#60C080"
        if (/\.(mp4|mov|avi|mkv|flv)$/i.test(root.itemName))            return "#EE6060"
        if (/\.(jpg|jpeg|png|gif|bmp|webp|svg)$/i.test(root.itemName))  return "#50C0A0"
        if (/\.(zip|rar|7z|tar|gz|bz2)$/i.test(root.itemName))         return "#A070DD"
        if (/\.(exe|msi|apk|dmg)$/i.test(root.itemName))               return "#EE8040"
        if (/\.(py)$/i.test(root.itemName))                             return "#50A0DD"
        if (/\.(js|ts|jsx|tsx)$/i.test(root.itemName))                  return "#D0A020"
        return "#C0C8E0"
    }
    function iconColor() {
        if (root.itemType === "dir")                                     return "#3D6AEA"
        if (/\.(cpp|cc|cxx)$/i.test(root.itemName))                     return "#E05020"
        if (/\.(h|hpp|hxx)$/i.test(root.itemName))                      return "#A040CC"
        if (/\.(md|markdown)$/i.test(root.itemName))                     return "#208050"
        if (/\.(mp4|mov|avi|mkv|flv)$/i.test(root.itemName))            return "#CC2020"
        if (/\.(jpg|jpeg|png|gif|bmp|webp|svg)$/i.test(root.itemName))  return "#1A9070"
        if (/\.(zip|rar|7z|tar|gz|bz2)$/i.test(root.itemName))         return "#7030BB"
        if (/\.(exe|msi|apk|dmg)$/i.test(root.itemName))               return "#CC5010"
        if (/\.(py)$/i.test(root.itemName))                             return "#2070BB"
        if (/\.(js|ts|jsx|tsx)$/i.test(root.itemName))                  return "#A07000"
        return "#6878A8"
    }
    function iconText() {
        if (root.itemType === "dir")                   return root.expanded ? "▾" : "▸"
        if (/\.(cpp|cc|cxx)$/i.test(root.itemName))   return "C+"
        if (/\.(h|hpp|hxx)$/i.test(root.itemName))    return "H"
        if (/\.(md|markdown)$/i.test(root.itemName))   return "M"
        if (/\.(mp4|mov|avi|mkv|flv)$/i.test(root.itemName)) return "▶"
        if (/\.(jpg|jpeg|png|gif|bmp|webp|svg)$/i.test(root.itemName)) return "◉"
        if (/\.(zip|rar|7z|tar|gz|bz2)$/i.test(root.itemName)) return "⊡"
        if (/\.(exe|msi|apk|dmg)$/i.test(root.itemName)) return "⚙"
        if (/\.(py)$/i.test(root.itemName))            return "Py"
        if (/\.(js|ts)$/i.test(root.itemName))         return "JS"
        if (/\.(tsx|jsx)$/i.test(root.itemName))       return "⚛"
        return "·"
    }
    function formatSize(bytes) {
        if (bytes <= 0)         return ""
        if (bytes < 1024)       return bytes + " B"
        if (bytes < 1048576)    return (bytes/1024).toFixed(1) + " KB"
        if (bytes < 1073741824) return (bytes/1048576).toFixed(1) + " MB"
        return (bytes/1073741824).toFixed(2) + " GB"
    }
}
