import QtQuick

// A thin HUD level bar. Dragging previews locally and commits once on release,
// so a slide does not launch a command for every pixel.
Item {
    id: root

    property real value: 0
    property real minimumValue: 0
    property real maximumValue: 100
    property real stepSize: 1
    property string unit: ""
    property color activeColor: theme.accent
    signal committed(real newValue)

    property bool dragging: false
    property real pendingValue: value

    implicitWidth: 250
    implicitHeight: 40
    height: implicitHeight

    onValueChanged: if (!dragging)
        pendingValue = value

    function applyAt(px) {
        var usable = track.width - handle.width
        var ratio = usable <= 0 ? 0 : Math.max(0, Math.min(1, (px - handle.width / 2) / usable))
        var raw = minimumValue + ratio * (maximumValue - minimumValue)
        var snapped = Math.round((raw - minimumValue) / stepSize) * stepSize + minimumValue
        return Math.max(minimumValue, Math.min(maximumValue, snapped))
    }

    Text {
        id: readout
        anchors.top: parent.top
        anchors.right: parent.right
        text: Math.round(root.pendingValue) + (root.unit === "%" ? "%" : " " + root.unit)
        color: root.dragging ? theme.accent : theme.foreground
        font.family: "JetBrainsMono Nerd Font"
        font.pixelSize: 13
        font.letterSpacing: 0.5
    }

    Text {
        anchors.top: parent.top
        anchors.left: parent.left
        text: qsTr("LEVEL")
        color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.9)
        font.family: "JetBrainsMono Nerd Font"
        font.pixelSize: 8
        font.letterSpacing: 1.5
    }

    Rectangle {
        id: track
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 4
        color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.18)
    }

    // Ticks.
    Repeater {
        model: 5
        delegate: Rectangle {
            x: index / 4 * (track.width - 1)
            anchors.bottom: track.top
            anchors.bottomMargin: 3
            width: 1
            height: 4
            color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.45)
        }
    }

    Rectangle {
        anchors.left: track.left
        anchors.bottom: track.bottom
        height: track.height
        width: handle.x + handle.width / 2
        color: root.activeColor
        opacity: 0.9
    }

    Rectangle {
        id: handle
        width: 7
        height: 16
        y: track.y + track.height / 2 - height / 2
        x: {
            var ratio = (root.pendingValue - root.minimumValue)
                / Math.max(1, root.maximumValue - root.minimumValue)
            return ratio * (track.width - width)
        }
        color: root.dragging ? theme.foreground : root.activeColor
        radius: Math.min(1, theme.radius)

        Behavior on color { ColorAnimation { duration: 90 } }
    }

    MouseArea {
        id: mouse
        anchors.left: track.left
        anchors.right: track.right
        height: 28
        y: track.y + track.height / 2 - height / 2
        cursorShape: Qt.PointingHandCursor
        preventStealing: true
        onPressed: function(mouse) {
            root.dragging = true
            root.pendingValue = root.applyAt(mouse.x)
        }
        onPositionChanged: function(mouse) {
            if (root.dragging)
                root.pendingValue = root.applyAt(mouse.x)
        }
        onReleased: {
            root.dragging = false
            root.committed(root.pendingValue)
        }
    }
}
