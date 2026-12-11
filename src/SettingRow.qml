import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

// One line item in the control list. The row selects itself; the control on the
// right owns its own interaction, so the same row works for toggles, choices,
// sliders, plain values and actions.
Item {
    id: root

    property var entry: null
    property bool selected: false
    property bool choiceOpen: false

    signal selectedRequested()
    signal activateRequested()
    signal valueChanged(var newValue)
    signal choiceDismissed()
    signal choiceOpenRequested()

    readonly property var controlData: entry && entry.item ? entry.item : ({})
    readonly property string type: controlData.type || ""
    readonly property bool hovered: hover.hovered

    implicitHeight: card.height + 8
    height: implicitHeight
    width: parent ? parent.width : 0

    HoverHandler { id: hover }

    Rectangle {
        id: card
        x: 24
        y: 4
        width: Math.max(0, root.width - 48)
        height: contentRow.implicitHeight + 28
        radius: Math.min(theme.radius, 2)

        color: root.selected
            ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.075)
            : root.hovered
                ? "#080e1b"
                : "#060a12"
        border.width: 1
        border.color: root.selected
            ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.50)
            : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.18)

        Behavior on color { ColorAnimation { duration: 110 } }
        Behavior on border.color { ColorAnimation { duration: 110 } }

        Rectangle {
            // Accent rail on the leading edge, mirrored for right-to-left.
            width: 2
            height: parent.height
            x: Qt.application.layoutDirection === Qt.RightToLeft ? parent.width - width : 0
            color: root.selected ? theme.accent : "transparent"
        }

        // Corner brackets, only on the focused row.
        Rectangle {
            visible: root.selected
            width: 9
            height: 1
            x: 0
            y: 0
            color: theme.accent
            opacity: 0.75
        }
        Rectangle {
            visible: root.selected
            width: 1
            height: 9
            x: 0
            y: 0
            color: theme.accent
            opacity: 0.75
        }
        Rectangle {
            visible: root.selected
            width: 9
            height: 1
            x: parent.width - width
            y: parent.height - height
            color: theme.accent
            opacity: 0.75
        }
        Rectangle {
            visible: root.selected
            width: 1
            height: 9
            x: parent.width - width
            y: parent.height - height
            color: theme.accent
            opacity: 0.75
        }

        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: root.selectedRequested()
            onDoubleClicked: root.activateRequested()
        }

        RowLayout {
            id: contentRow
            x: 16
            y: 14
            width: card.width - 32
            height: implicitHeight
            spacing: 18

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                spacing: 3

                Text {
                    Layout.fillWidth: true
                    text: root.controlData.label ? root.controlData.label.toUpperCase() : ""
                    color: root.selected ? theme.foreground : theme.foreground
                    font.family: "JetBrainsMono Nerd Font"
                    font.pixelSize: 12
                    font.letterSpacing: 1.1
                    font.weight: Font.Medium
                    elide: Text.ElideRight
                    horizontalAlignment: Qt.application.layoutDirection === Qt.RightToLeft
                        ? Text.AlignRight : Text.AlignLeft
                }

                Text {
                    Layout.fillWidth: true
                    visible: text !== ""
                    text: root.controlData.description || ""
                    color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.95)
                    font.family: "JetBrainsMono Nerd Font"
                    font.pixelSize: 10
                    wrapMode: Text.WordWrap
                    maximumLineCount: 3
                    elide: Text.ElideRight
                    horizontalAlignment: Qt.application.layoutDirection === Qt.RightToLeft
                        ? Text.AlignRight : Text.AlignLeft
                }

                Text {
                    Layout.fillWidth: true
                    visible: root.type === "action"
                        && (root.controlData.display || "") !== ""
                    text: root.controlData.display || ""
                    color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.85)
                    font.family: "JetBrainsMono Nerd Font"
                    font.pixelSize: 10
                    elide: Text.ElideRight
                    horizontalAlignment: Qt.application.layoutDirection === Qt.RightToLeft
                        ? Text.AlignRight : Text.AlignLeft
                }

                Text {
                    Layout.fillWidth: true
                    visible: (root.controlData.note || "") !== ""
                    text: root.controlData.note || ""
                    color: Qt.rgba(theme.yellow.r, theme.yellow.g, theme.yellow.b, 0.9)
                    font.family: "JetBrainsMono Nerd Font"
                    font.pixelSize: 9
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    horizontalAlignment: Qt.application.layoutDirection === Qt.RightToLeft
                        ? Text.AlignRight : Text.AlignLeft
                }
            }

            Item {
                id: controlHost
                Layout.preferredWidth: Math.min(320, Math.max(190, card.width * 0.34))
                Layout.minimumWidth: 170
                Layout.alignment: Qt.AlignVCenter

                implicitHeight: Math.max(toggleControl.implicitHeight,
                                         Math.max(choiceControl.implicitHeight,
                                                  Math.max(sliderControl.implicitHeight,
                                                           Math.max(actionControl.implicitHeight,
                                                                    infoLayout.implicitHeight))))
                height: implicitHeight

                HudToggle {
                    id: toggleControl
                    visible: root.type === "toggle"
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    value: root.controlData.value === true
                    onToggled: function(newValue) { root.valueChanged(newValue) }
                }

                HudChoice {
                    id: choiceControl
                    visible: root.type === "choice"
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    height: 32
                    options: root.controlData.options || []
                    currentValue: root.controlData.value
                    title: root.controlData.label || qsTr("Select")
                    displayLabel: root.controlData.display || ""
                    open: root.choiceOpen
                    onOpenRequested: root.choiceOpenRequested()
                    onChosen: function(value) { root.valueChanged(value) }
                    onDismissed: root.choiceDismissed()
                }

                HudSlider {
                    id: sliderControl
                    visible: root.type === "slider"
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    value: Number(root.controlData.value)
                    minimumValue: Number(root.controlData.min)
                    maximumValue: Number(root.controlData.max)
                    stepSize: Math.max(1, Number(root.controlData.step))
                    unit: root.controlData.unit || ""
                    onCommitted: function(value) { root.valueChanged(value) }
                }

                HudButton {
                    id: actionControl
                    visible: root.type === "action"
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: root.controlData.actionLabel || qsTr("Apply")
                    danger: root.controlData.danger === true
                    onClicked: root.activateRequested()
                }

                RowLayout {
                    id: infoLayout
                    visible: root.type === "info"
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 8

                    Rectangle {
                        visible: (root.controlData.status || "") !== ""
                        Layout.alignment: Qt.AlignTop
                        Layout.topMargin: 5
                        width: 4
                        height: 4
                        radius: 2
                        color: {
                            var status = root.controlData.status
                            if (status === "warn")
                                return theme.yellow
                            if (status === "ok")
                                return theme.green
                            return theme.muted
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        text: root.controlData.display || ""
                        color: {
                            var status = root.controlData.status
                            if (status === "warn")
                                return Qt.rgba(theme.yellow.r, theme.yellow.g, theme.yellow.b, 0.95)
                            return theme.foreground
                        }
                        font.family: "JetBrainsMono Nerd Font"
                        font.pixelSize: 11
                        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                        horizontalAlignment: Qt.application.layoutDirection === Qt.RightToLeft
                            ? Text.AlignRight : Text.AlignRight
                    }
                }
            }
        }
    }
}
