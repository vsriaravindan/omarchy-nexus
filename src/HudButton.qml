import QtQuick

// A hard-edged HUD button with a bracket outline. Used for row actions and
// dialog controls.
Rectangle {
    id: root

    property string text: ""
    property bool danger: false
    property bool compact: false
    signal clicked()

    readonly property bool hovered: area.containsMouse

    implicitWidth: label.implicitWidth + (compact ? 24 : 34)
    implicitHeight: compact ? 26 : 32
    width: implicitWidth
    height: implicitHeight

    color: {
        if (!enabled)
            return "transparent"
        if (danger)
            return hovered ? Qt.rgba(theme.red.r, theme.red.g, theme.red.b, 0.18)
                           : Qt.rgba(theme.red.r, theme.red.g, theme.red.b, 0.06)
        return hovered ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                       : Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.04)
    }
    border.width: 1
    border.color: danger
        ? Qt.rgba(theme.red.r, theme.red.g, theme.red.b, hovered ? 0.95 : 0.55)
        : Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, hovered ? 0.95 : 0.45)
    radius: Math.min(theme.radius, 2)
    opacity: enabled ? 1 : 0.4

    Behavior on color { ColorAnimation { duration: 110 } }

    Text {
        id: label
        anchors.centerIn: parent
        text: root.text.toUpperCase()
        color: root.danger ? theme.red : (root.hovered ? theme.brightForeground : theme.accent)
        font.family: "JetBrainsMono Nerd Font"
        font.pixelSize: root.compact ? 9 : 10
        font.letterSpacing: 1.2
        font.weight: Font.Medium
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        enabled: root.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
