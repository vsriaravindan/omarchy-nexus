import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A value selector. The compact button opens a centered, filterable list so
// long catalogs (50 languages, 25 themes) stay usable with the keyboard.
Item {
    id: root

    property var options: []
    property var currentValue: null
    property string title: ""
    property string displayLabel: ""
    property bool open: false

    signal openRequested()
    signal chosen(var value)
    signal dismissed()

    implicitWidth: 252
    implicitHeight: 32

    property var shown: []
    property int current: 0

    Rectangle {
        id: button
        anchors.fill: parent
        color: rootMouse.containsMouse
            ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.10)
            : "#070c17"
        border.width: 1
        border.color: rootMouse.containsMouse
            ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.70)
            : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.35)
        radius: Math.min(theme.radius, 2)

        Behavior on color { ColorAnimation { duration: 110 } }
        Behavior on border.color { ColorAnimation { duration: 110 } }

        Text {
            anchors.left: parent.left
            anchors.leftMargin: 10
            anchors.right: chevron.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            text: root.displayLabel !== "" ? root.displayLabel : qsTr("Choose")
            color: theme.foreground
            font.family: "JetBrainsMono Nerd Font"
            font.pixelSize: 11
            elide: Text.ElideRight
        }

        Text {
            id: chevron
            anchors.right: parent.right
            anchors.rightMargin: 9
            anchors.verticalCenter: parent.verticalCenter
            text: "▾"
            color: theme.accent
            font.family: "JetBrainsMono Nerd Font"
            font.pixelSize: 12
        }

        MouseArea {
            id: rootMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.openRequested()
        }
    }

    function rebuild() {
        var query = filterText.text.trim().toLowerCase()
        var list = []
        for (var i = 0; i < root.options.length; ++i) {
            var item = root.options[i]
            var label = String(item.label)
            var value = String(item.value)
            if (query === "" || label.toLowerCase().indexOf(query) >= 0
                    || value.toLowerCase().indexOf(query) >= 0)
                list.push(item)
        }
        root.shown = list
        var index = 0
        for (var j = 0; j < list.length; ++j)
            if (list[j].value === root.currentValue) {
                index = j
                break
            }
        root.current = list.length === 0 ? -1 : index
        Qt.callLater(function() {
            root.current = list.length === 0 ? -1 : index
            root.ensureCurrent()
        })
    }

    function ensureCurrent() {
        if (root.current < 0)
            return
        var rowTop = root.current * 46
        var target = rowTop - Math.max(0, (optionsView.height - 44) / 2)
        var maximum = Math.max(0, optionsView.contentHeight - optionsView.height)
        optionsView.contentY = Math.max(0, Math.min(maximum, target))
    }

    function moveCurrent(delta) {
        if (root.shown.length === 0)
            return
        root.current = Math.max(0, Math.min(root.shown.length - 1, root.current + delta))
        ensureCurrent()
    }

    function prepare() {
        filterText.text = ""
        rebuild()
        picker.open()
        Qt.callLater(function() {
            root.ensureCurrent()
            if (root.options.length > 8)
                filterText.forceActiveFocus()
            else
                optionsView.forceActiveFocus()
        })
    }

    function choose(value) {
        root.chosen(value)
        picker.close()
    }

    Component.onCompleted: if (open) Qt.callLater(prepare)

    onOpenChanged: {
        if (open && !picker.opened)
            prepare()
        else if (!open && picker.opened)
            picker.close()
    }

    Popup {
        id: picker
        parent: Overlay.overlay
        width: Math.min(560, parent.width - 96)
        height: Math.min(540, parent.height - 120)
        x: (parent.width - width) / 2
        y: (parent.height - height) / 2
        modal: true
        dim: true
        focus: true
        padding: 0
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        Overlay.modal: Rectangle { color: "#c9010206" }

        background: Rectangle {
            color: "#060a14"
            border.width: 1
            border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.55)
            radius: Math.min(theme.radius, 2)
        }

        contentItem: Item {
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 20
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Text {
                        text: root.title.toUpperCase()
                        color: theme.accent
                        font.family: "JetBrainsMono Nerd Font"
                        font.pixelSize: 13
                        font.letterSpacing: 2.4
                    }

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("%1 OPTIONS").replace("%1", root.options.length)
                        color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.9)
                        font.family: "JetBrainsMono Nerd Font"
                        font.pixelSize: 8
                        font.letterSpacing: 1.2
                        horizontalAlignment: Text.AlignRight
                    }

                    Text {
                        text: qsTr("ESC")
                        color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.9)
                        font.family: "JetBrainsMono Nerd Font"
                        font.pixelSize: 8
                        font.letterSpacing: 1.2
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 1
                    color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.22)
                }

                TextField {
                    id: filterText
                    Layout.fillWidth: true
                    visible: root.options.length > 8
                    color: theme.foreground
                    font.family: "JetBrainsMono Nerd Font"
                    font.pixelSize: 12
                    leftPadding: 10
                    rightPadding: 10
                    topPadding: 8
                    bottomPadding: 8
                    inputMethodHints: Qt.ImhNoPredictiveText
                    background: Rectangle {
                        color: "#070c17"
                        border.width: 1
                        border.color: filterText.activeFocus
                            ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.70)
                            : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.30)
                        radius: Math.min(theme.radius, 2)
                    }
                    onTextChanged: rebuild()
                    onAccepted: {
                        if (root.current >= 0 && root.shown.length > 0)
                            root.choose(root.shown[root.current].value)
                    }
                    Keys.onDownPressed: {
                        optionsView.forceActiveFocus()
                        if (root.current < 0)
                            root.current = 0
                        root.ensureCurrent()
                    }
                    Keys.onUpPressed: optionsView.forceActiveFocus()
                    Keys.onEscapePressed: picker.close()

                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 11
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("FILTER")
                        visible: filterText.text.length === 0
                        color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.8)
                        font.family: "JetBrainsMono Nerd Font"
                        font.pixelSize: 10
                        font.letterSpacing: 1.2
                    }
                }

                Flickable {
                    id: optionsView
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    focus: true
                    boundsBehavior: Flickable.StopAtBounds

                    contentWidth: width
                    contentHeight: optionColumn.height
                    interactive: true

                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                        contentItem: Rectangle {
                            implicitWidth: 3
                            color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.55)
                        }
                        background: Rectangle { color: "transparent" }
                    }

                    Column {
                        id: optionColumn
                        width: optionsView.width
                        spacing: 2

                        Repeater {
                            model: root.shown

                            delegate: Rectangle {
                                id: optionRow
                                readonly property var optionEntry: root.shown[index] || ({})
                                width: optionColumn.width
                                height: 44
                                color: index === root.current
                                    ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.10)
                                    : (optionMouse.containsMouse
                                        ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.035)
                                        : "transparent")
                                border.width: index === root.current ? 1 : 0
                                border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.45)
                                radius: Math.min(theme.radius, 2)

                                Text {
                                    anchors.left: parent.left
                                    anchors.leftMargin: 12
                                    anchors.right: mark.left
                                    anchors.rightMargin: 10
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: optionRow.optionEntry.label || ""
                                    color: index === root.current ? theme.accent : theme.foreground
                                    font.family: "JetBrainsMono Nerd Font"
                                    font.pixelSize: 12
                                    elide: Text.ElideRight
                                }

                                Text {
                                    id: mark
                                    anchors.right: parent.right
                                    anchors.rightMargin: 12
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: optionRow.optionEntry.value === root.currentValue ? "◆" : ""
                                    color: theme.magenta
                                    font.family: "JetBrainsMono Nerd Font"
                                    font.pixelSize: 10
                                }

                                MouseArea {
                                    id: optionMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    preventStealing: true
                                    onClicked: {
                                        root.current = index
                                        root.choose(optionRow.optionEntry.value)
                                    }
                                }
                            }
                        }
                    }

                    Keys.onUpPressed: root.moveCurrent(-1)
                    Keys.onDownPressed: root.moveCurrent(1)
                    Keys.onReturnPressed: if (root.current >= 0 && root.shown.length > 0)
                        root.choose(root.shown[root.current].value)
                    Keys.onEnterPressed: if (root.current >= 0 && root.shown.length > 0)
                        root.choose(root.shown[root.current].value)
                    Keys.onEscapePressed: picker.close()
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTr("↑ ↓ SELECT   ·   ENTER APPLY   ·   ESC CLOSE")
                    color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.85)
                    font.family: "JetBrainsMono Nerd Font"
                    font.pixelSize: 8
                    font.letterSpacing: 1.0
                }
            }
        }

        onClosed: root.dismissed()
    }
}
