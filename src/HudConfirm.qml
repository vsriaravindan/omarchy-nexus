import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Confirmation for actions that can end a session or change the package
// channel. Destructive actions default to Cancel.
Popup {
    id: popup

    parent: Overlay.overlay
    width: Math.min(520, parent.width - 110)
    height: Math.min(360, parent.height - 130)
    x: (parent.width - width) / 2
    y: (parent.height - height) / 2
    modal: true
    dim: true
    focus: true
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    property string headline: ""
    property string detail: ""
    property string note: ""
    property bool danger: false
    property int focusButton: 0

    signal confirmed()

    function ask(control) {
        headline = control.label || ""
        detail = control.description || ""
        note = control.note || ""
        danger = control.danger === true
        focusButton = 0
        open()
    }

    function accept() {
        popup.confirmed()
        close()
    }

    Overlay.modal: Rectangle { color: "#d4010206" }

    background: Rectangle {
        color: "#060a14"
        border.width: 1
        border.color: popup.danger
            ? Qt.rgba(theme.red.r, theme.red.g, theme.red.b, 0.65)
            : Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.55)
        radius: Math.min(theme.radius, 2)
    }

    contentItem: Item {
        id: content
        focus: true

        Keys.onPressed: function(event) {
            if (event.key === Qt.Key_Left || event.key === Qt.Key_Right
                    || (event.key === Qt.Key_Tab)) {
                popup.focusButton = popup.focusButton === 0 ? 1 : 0
                event.accepted = true
            } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                if (popup.focusButton === 1)
                    popup.accept()
                else
                    popup.close()
                event.accepted = true
            } else if (event.text.toLowerCase() === "y") {
                popup.accept()
                event.accepted = true
            } else if (event.key === Qt.Key_Escape) {
                popup.close()
                event.accepted = true
            }
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 22
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Text {
                    text: "!"
                    color: popup.danger ? theme.red : theme.yellow
                    font.family: "JetBrainsMono Nerd Font"
                    font.pixelSize: 18
                    font.weight: Font.Bold
                }

                Text {
                    text: qsTr("CONFIRM ACTION")
                    color: popup.danger ? theme.red : theme.yellow
                    font.family: "JetBrainsMono Nerd Font"
                    font.pixelSize: 12
                    font.letterSpacing: 2.4
                }

                Item { Layout.fillWidth: true }

                Text {
                    text: qsTr("ESC TO CANCEL")
                    color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.85)
                    font.family: "JetBrainsMono Nerd Font"
                    font.pixelSize: 8
                    font.letterSpacing: 1.0
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: popup.danger
                    ? Qt.rgba(theme.red.r, theme.red.g, theme.red.b, 0.30)
                    : Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.25)
            }

            Text {
                Layout.fillWidth: true
                text: popup.headline.toUpperCase()
                color: theme.foreground
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 17
                font.letterSpacing: 1.4
                wrapMode: Text.WordWrap
            }

            Text {
                Layout.fillWidth: true
                text: popup.detail
                color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.98)
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 10
                wrapMode: Text.WordWrap
            }

            Text {
                Layout.fillWidth: true
                visible: popup.note !== ""
                text: popup.note
                color: Qt.rgba(theme.yellow.r, theme.yellow.g, theme.yellow.b, 0.92)
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 9
                wrapMode: Text.WordWrap
            }

            Item { Layout.fillHeight: true }

            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Text {
                    Layout.fillWidth: true
                    text: qsTr("← → CHOOSE   ·   ENTER RUN   ·   Y CONFIRM")
                    color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.8)
                    font.family: "JetBrainsMono Nerd Font"
                    font.pixelSize: 8
                    font.letterSpacing: 0.8
                }

                Rectangle {
                    width: 96
                    height: 32
                    radius: Math.min(theme.radius, 2)
                    color: popup.focusButton === 0
                        ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.10)
                        : "transparent"
                    border.width: 1
                    border.color: popup.focusButton === 0
                        ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.55)
                        : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.35)
                    Text {
                        anchors.centerIn: parent
                        text: qsTr("CANCEL")
                        color: theme.foreground
                        font.family: "JetBrainsMono Nerd Font"
                        font.pixelSize: 9
                        font.letterSpacing: 1.2
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: popup.close()
                    }
                }

                Rectangle {
                    width: 112
                    height: 32
                    radius: Math.min(theme.radius, 2)
                    color: popup.focusButton === 1
                        ? (popup.danger
                            ? Qt.rgba(theme.red.r, theme.red.g, theme.red.b, 0.26)
                            : Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.22))
                        : "transparent"
                    border.width: 1
                    border.color: popup.danger
                        ? Qt.rgba(theme.red.r, theme.red.g, theme.red.b, popup.focusButton === 1 ? 0.95 : 0.55)
                        : Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.65)
                    Text {
                        anchors.centerIn: parent
                        text: qsTr("CONFIRM")
                        color: popup.danger ? theme.red : theme.accent
                        font.family: "JetBrainsMono Nerd Font"
                        font.pixelSize: 9
                        font.letterSpacing: 1.2
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: popup.accept()
                    }
                }
            }
        }
    }

    onOpened: content.forceActiveFocus()
}
