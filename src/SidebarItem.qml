import QtQuick
import QtQuick.Layouts

// One sector in the left rail. The index keeps the HUD's coordinate feel; the
// accent rail and glow mark the sector currently in view.
Item {
    id: root

    property int number: 1
    property string title: ""
    property string icon: ""
    property int count: 0
    property bool selected: false
    readonly property bool hovered: mouse.containsMouse

    signal clicked()

    implicitHeight: 48
    height: implicitHeight
    width: parent ? parent.width : 240

    Rectangle {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        radius: Math.min(theme.radius, 2)
        color: root.selected
            ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.09)
            : root.hovered
                ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.035)
                : "transparent"
        border.width: root.selected ? 1 : 0
        border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.28)

        Behavior on color { ColorAnimation { duration: 110 } }

        Rectangle {
            width: 2
            height: parent.height - 12
            y: 6
            x: Qt.application.layoutDirection === Qt.RightToLeft ? parent.width - width : 0
            color: root.selected ? theme.accent : "transparent"
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            spacing: 9

            Text {
                text: root.number < 10 ? "0" + root.number : "" + root.number
                color: root.selected
                    ? theme.accent
                    : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.85)
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 8
                font.letterSpacing: 1.0
            }

            Text {
                text: root.icon
                color: root.selected ? theme.accent : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.95)
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 13
                width: 18
            }

            Text {
                Layout.fillWidth: true
                text: root.title.toUpperCase()
                color: root.selected ? theme.foreground : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.72)
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 10
                font.letterSpacing: 1.3
                elide: Text.ElideRight
                horizontalAlignment: Qt.application.layoutDirection === Qt.RightToLeft
                    ? Text.AlignRight : Text.AlignLeft
            }

            Text {
                text: root.count > 0 ? "" + root.count : ""
                color: root.selected
                    ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.9)
                    : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.65)
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 8
            }
        }

        MouseArea {
            id: mouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.clicked()
        }
    }
}
