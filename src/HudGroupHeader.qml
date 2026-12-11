import QtQuick

// Section and group dividers for the control list. A search result gets the
// section treatment; a normal section gets a quieter group label.
Item {
    id: root

    property var entry: null
    property bool search: false

    readonly property bool isSection: entry && entry.kind === "section"
    implicitHeight: isSection ? 58 : 40
    height: implicitHeight
    width: parent ? parent.width : 0

    Item {
        anchors.fill: parent
        anchors.leftMargin: 24
        anchors.rightMargin: 24

        Row {
            anchors.verticalCenter: parent.verticalCenter
            spacing: 10
            visible: root.isSection

            Text {
                text: root.isSection && root.entry ? (root.entry.icon || "") : ""
                color: theme.accent
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 14
                anchors.verticalCenter: parent.verticalCenter
            }

            Text {
                text: root.entry && root.entry.title ? root.entry.title.toUpperCase() : ""
                color: theme.accent
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 11
                font.letterSpacing: 2.2
                anchors.verticalCenter: parent.verticalCenter
            }

            Text {
                text: root.isSection && root.entry ? qsTr("%n matches", "", root.entry.count || 0) : ""
                color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.9)
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 9
                anchors.verticalCenter: parent.verticalCenter
            }
        }

        Row {
            id: groupRow
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8
            visible: !root.isSection

            Rectangle {
                width: 8
                height: 1
                color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.55)
                anchors.verticalCenter: parent.verticalCenter
            }

            Text {
                id: groupTitle
                text: root.entry && root.entry.title ? root.entry.title.toUpperCase() : ""
                color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.95)
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 9
                font.letterSpacing: 1.8
                anchors.verticalCenter: parent.verticalCenter
            }
        }

        Rectangle {
            visible: !root.isSection
            anchors.left: groupRow.right
            anchors.leftMargin: 12
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            height: 1
            color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.16)
        }
    }
}
