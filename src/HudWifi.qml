import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The in-app wireless picker. Scanning and joining stay in Nexus; the backend
// owns nmcli so errors and secrets never touch the shell.
Popup {
    id: popup

    parent: Overlay.overlay
    width: Math.min(660, parent.width - 100)
    height: Math.min(580, parent.height - 110)
    x: (parent.width - width) / 2
    y: (parent.height - height) / 2
    modal: true
    dim: true
    focus: true
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    property string errorText: ""
    property string expandedSsid: ""

    signal startRequested()

    function start() {
        errorText = ""
        expandedSsid = ""
        open()
        backend.scanWifi()
    }

    function join(ssid, password) {
        errorText = ""
        backend.connectWifi(ssid, password)
    }

    Overlay.modal: Rectangle { color: "#d4010206" }

    background: Rectangle {
        color: "#060a14"
        border.width: 1
        border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.55)
        radius: Math.min(theme.radius, 2)
    }

    onOpened: {
        content.forceActiveFocus()
        backend.scanWifi()
    }

    Connections {
        target: backend
        function onWifiConnectFinished(ok, message) {
            if (ok) {
                popup.close()
            } else {
                popup.errorText = message
            }
        }
    }

    contentItem: Item {
        id: content
        focus: true

        Keys.onEscapePressed: popup.close()

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Text {
                    text: qsTr("WIRELESS NETWORKS")
                    color: theme.accent
                    font.family: "JetBrainsMono Nerd Font"
                    font.pixelSize: 13
                    font.letterSpacing: 2.4
                }

                Item { Layout.fillWidth: true }

                HudButton {
                    text: backend.scanningWifi ? qsTr("Scanning…") : qsTr("Rescan")
                    compact: true
                    enabled: !backend.scanningWifi && !backend.wifiBusy
                    onClicked: {
                        popup.errorText = ""
                        backend.scanWifi()
                    }
                }

                HudButton { text: qsTr("Close"); compact: true; onClicked: popup.close() }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.24)
            }

            Text {
                Layout.fillWidth: true
                visible: popup.errorText !== ""
                text: popup.errorText
                color: theme.red
                font.family: "JetBrainsMono Nerd Font"
                font.pixelSize: 9
                wrapMode: Text.WordWrap
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ListView {
                    id: networkList
                    anchors.fill: parent
                    clip: true
                    spacing: 4
                    model: backend.wifiNetworks
                    boundsBehavior: Flickable.StopAtBounds

                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                        contentItem: Rectangle {
                            implicitWidth: 3
                            color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.55)
                        }
                        background: Rectangle { color: "transparent" }
                    }

                    delegate: Item {
                        id: networkRow

                        readonly property var network: modelData
                        readonly property bool expanded: popup.expandedSsid === network.ssid
                        readonly property bool active: network.active === true
                        readonly property bool secured: String(network.security).length > 0

                        width: networkList.width
                        height: expanded ? 118 : 62

                        Rectangle {
                            anchors.fill: parent
                            color: networkRow.active
                                ? Qt.rgba(theme.green.r, theme.green.g, theme.green.b, 0.055)
                                : networkRow.expanded
                                    ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.065)
                                    : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.022)
                            border.width: 1
                            border.color: networkRow.expanded
                                ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.45)
                                : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.16)
                            radius: Math.min(theme.radius, 2)
                        }

                        Item {
                            id: topRow
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            height: 60

                            MouseArea {
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: networkRow.active ? Qt.ArrowCursor : Qt.PointingHandCursor
                                onClicked: {
                                    if (networkRow.active)
                                        return
                                    if (networkRow.secured) {
                                        popup.expandedSsid = networkRow.expanded ? "" : networkRow.network.ssid
                                        Qt.callLater(function() {
                                            if (networkRow.expanded)
                                                passwordField.forceActiveFocus()
                                        })
                                    } else {
                                        backend.connectWifi(networkRow.network.ssid, "")
                                    }
                                }
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                spacing: 12

                                Item {
                                    width: 18
                                    height: 18
                                    Layout.alignment: Qt.AlignVCenter

                                    Row {
                                        anchors.bottom: parent.bottom
                                        spacing: 2

                                        Repeater {
                                            model: 4
                                            delegate: Rectangle {
                                                width: 2
                                                height: 4 + index * 3
                                                y: 14 - height
                                                color: networkRow.network.signal > (index * 22)
                                                    ? theme.accent
                                                    : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.30)
                                            }
                                        }
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 1

                                    Text {
                                        Layout.fillWidth: true
                                        text: networkRow.network.ssid
                                        color: theme.foreground
                                        font.family: "JetBrainsMono Nerd Font"
                                        font.pixelSize: 11
                                        elide: Text.ElideRight
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: networkRow.active
                                            ? qsTr("LINKED") + "  ·  " + networkRow.network.signal + "%"
                                            : (networkRow.secured
                                                ? qsTr("SECURED") + "  ·  " + networkRow.network.security
                                                : qsTr("OPEN") + "  ·  " + networkRow.network.signal + "%")
                                        color: networkRow.active
                                            ? theme.green
                                            : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.9)
                                        font.family: "JetBrainsMono Nerd Font"
                                        font.pixelSize: 8
                                        elide: Text.ElideRight
                                    }
                                }

                                Text {
                                    visible: networkRow.active
                                    text: "●"
                                    color: theme.green
                                    font.family: "JetBrainsMono Nerd Font"
                                    font.pixelSize: 10
                                }

                                HudButton {
                                    visible: !networkRow.active
                                    text: networkRow.secured ? qsTr("Join") : qsTr("Connect")
                                    compact: true
                                    enabled: !backend.wifiBusy
                                    onClicked: {
                                        if (networkRow.secured) {
                                            popup.expandedSsid = networkRow.expanded ? "" : networkRow.network.ssid
                                            Qt.callLater(function() {
                                                if (networkRow.expanded)
                                                    passwordField.forceActiveFocus()
                                            })
                                        } else {
                                            backend.connectWifi(networkRow.network.ssid, "")
                                        }
                                    }
                                }
                            }
                        }

                        RowLayout {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            anchors.leftMargin: 14
                            anchors.rightMargin: 14
                            anchors.bottomMargin: 12
                            height: 32
                            visible: networkRow.expanded

                            TextField {
                                id: passwordField
                                Layout.fillWidth: true
                                echoMode: TextInput.Password
                                color: theme.foreground
                                font.family: "JetBrainsMono Nerd Font"
                                font.pixelSize: 11
                                leftPadding: 10
                                rightPadding: 10
                                inputMethodHints: Qt.ImhNoPredictiveText
                                background: Rectangle {
                                    color: "#070c17"
                                    border.width: 1
                                    border.color: passwordField.activeFocus
                                        ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.7)
                                        : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.3)
                                    radius: Math.min(theme.radius, 2)
                                }
                                onAccepted: {
                                    if (text.length > 0)
                                        popup.join(networkRow.network.ssid, text)
                                }
                                Keys.onEscapePressed: popup.expandedSsid = ""

                                Text {
                                    anchors.left: parent.left
                                    anchors.leftMargin: 11
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: qsTr("NETWORK PASSWORD")
                                    visible: passwordField.text.length === 0
                                    color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.8)
                                    font.family: "JetBrainsMono Nerd Font"
                                    font.pixelSize: 9
                                    font.letterSpacing: 1.0
                                }
                            }

                            HudButton {
                                text: qsTr("Join")
                                compact: true
                                enabled: passwordField.text.length > 0 && !backend.wifiBusy
                                onClicked: popup.join(networkRow.network.ssid, passwordField.text)
                            }
                        }
                    }
                }

                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 12
                    visible: !backend.scanningWifi && backend.wifiNetworks.length === 0

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "⌁"
                        color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.6)
                        font.family: "JetBrainsMono Nerd Font"
                        font.pixelSize: 34
                    }
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("NO NETWORKS IN RANGE")
                        color: theme.muted
                        font.family: "JetBrainsMono Nerd Font"
                        font.pixelSize: 10
                        font.letterSpacing: 1.6
                    }
                    HudButton {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("Scan again")
                        compact: true
                        onClicked: backend.scanWifi()
                    }
                }

                RowLayout {
                    anchors.centerIn: parent
                    spacing: 10
                    visible: backend.scanningWifi

                    Rectangle {
                        width: 8
                        height: 8
                        color: theme.accent
                        SequentialAnimation on opacity {
                            loops: Animation.Infinite
                            NumberAnimation { from: 0.25; to: 1.0; duration: 480 }
                            NumberAnimation { from: 1.0; to: 0.25; duration: 480 }
                        }
                    }

                    Text {
                        text: qsTr("SCANNING FOR NETWORKS…")
                        color: theme.accent
                        font.family: "JetBrainsMono Nerd Font"
                        font.pixelSize: 10
                        font.letterSpacing: 1.6
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true

                Text {
                    Layout.fillWidth: true
                    text: qsTr("SECRETS GO STRAIGHT TO NETWORKMANAGER  ·  ESC CLOSE")
                    color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.8)
                    font.family: "JetBrainsMono Nerd Font"
                    font.pixelSize: 8
                    font.letterSpacing: 1.0
                }

                Text {
                    visible: backend.wifiBusy
                    text: qsTr("JOINING…")
                    color: theme.yellow
                    font.family: "JetBrainsMono Nerd Font"
                    font.pixelSize: 8
                    font.letterSpacing: 1.2
                }
            }
        }
    }

    onClosed: {
        expandedSsid = ""
        errorText = ""
    }
}
