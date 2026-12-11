import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The full keyboard map. Opened with ?, closed with ?, Esc, or the pointer.
Popup {
    id: popup

    parent: Overlay.overlay
    width: Math.min(620, parent.width - 100)
    height: Math.min(540, parent.height - 100)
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

    property var shortcuts: [
        { keys: "↑ ↓   /   J K", text: qsTr("Move between controls") },
        { keys: "← →   /   H L", text: qsTr("Change the selected value") },
        { keys: qsTr("ENTER  /  SPACE"), text: qsTr("Apply, open, or toggle") },
        { keys: qsTr("TAB  /  SHIFT+TAB"), text: qsTr("Next or previous section") },
        { keys: "/   /   CTRL+F", text: qsTr("Search every control") },
        { keys: "?", text: qsTr("Show this keyboard map") },
        { keys: qsTr("CTRL+R"), text: qsTr("Re-read the whole machine") },
        { keys: qsTr("CTRL+Q"), text: qsTr("Close Nexus") },
        { keys: "ESC", text: qsTr("Clear search, close an overlay") },
        { keys: "Y", text: qsTr("Confirm a dangerous action") }
    ]

    contentItem: Item {
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 22
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                NexusMark { Layout.preferredWidth: 26; Layout.preferredHeight: 26 }

                ColumnLayout {
                    spacing: 2
                    Text {
                        text: qsTr("KEYBOARD PROTOCOL")
                        color: theme.accent
                        font.family: "JetBrainsMono Nerd Font"
                        font.pixelSize: 14
                        font.letterSpacing: 2.6
                    }
                    Text {
                        text: qsTr("Every control is reachable without the pointer.")
                        color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.9)
                        font.family: "JetBrainsMono Nerd Font"
                        font.pixelSize: 9
                    }
                }

                Item { Layout.fillWidth: true }

                HudButton { text: qsTr("Close"); compact: true; onClicked: popup.close() }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.25)
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 3
                model: popup.shortcuts
                boundsBehavior: Flickable.StopAtBounds

                delegate: Item {
                    width: ListView.view.width
                    height: 37

                    Rectangle {
                        anchors.fill: parent
                        color: index % 2 === 0
                            ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.022)
                            : "transparent"
                        border.width: 0
                    }

                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        width: 190
                        text: modelData.keys
                        color: theme.accent
                        font.family: "JetBrainsMono Nerd Font"
                        font.pixelSize: 10
                        font.letterSpacing: 0.8
                    }

                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 206
                        anchors.right: parent.right
                        anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.text
                        color: theme.foreground
                        font.family: "JetBrainsMono Nerd Font"
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                text: qsTr("PRESS ? OR ESC TO RETURN")
                color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.85)
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 8
                font.letterSpacing: 1.4
            }
        }
    }
}
