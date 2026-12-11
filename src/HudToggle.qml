import QtQuick

// A rectangular switch with a sliding block. The state is also written as a
// word, so it reads at a glance from across the desk.
Item {
    id: root

    property bool value: false
    signal toggled(bool newValue)

    implicitWidth: 92
    implicitHeight: 30
    width: implicitWidth
    height: implicitHeight

    Text {
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left
        text: root.value ? qsTr("ON") : qsTr("OFF")
        color: root.value
            ? theme.accent
            : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.9)
        font.family: "JetBrainsMono Nerd Font"
        font.pixelSize: 9
        font.letterSpacing: 1.2
    }

    Rectangle {
        id: track
        width: 42
        height: 20
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        radius: Math.min(2, theme.radius)
        color: root.value
            ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
            : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.10)
        border.width: 1
        border.color: root.value
            ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.75)
            : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.35)

        Rectangle {
            id: knob
            width: 14
            height: 14
            y: 2
            x: root.value ? parent.width - width - 3 : 3
            color: root.value ? theme.accent : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.75)
            radius: Math.min(1, theme.radius)

            Behavior on x { NumberAnimation { duration: 130; easing.type: Easing.OutCubic } }
            Behavior on color { ColorAnimation { duration: 130 } }
        }

        // Status LED on the track's far side.
        Rectangle {
            width: 3
            height: 3
            radius: 1.5
            x: root.value ? 5 : parent.width - 8
            y: parent.height / 2 - 1.5
            color: root.value ? theme.accent : "transparent"
            opacity: 0.9
        }
    }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.toggled(!root.value)
    }
}
