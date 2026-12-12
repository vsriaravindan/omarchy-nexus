import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The keyboard shortcut editor. It reads every effective binding from the
// backend, captures a new chord, and writes only Nexus's managed block.
Popup {
    id: popup

    parent: Overlay.overlay
    width: Math.min(1040, parent.width - 80)
    height: Math.min(680, parent.height - 80)
    x: (parent.width - width) / 2
    y: (parent.height - height) / 2
    modal: true
    dim: true
    focus: true
    padding: 0
    closePolicy: Popup.CloseOnPressOutside

    property string filterText: ""
    property var viewModel: []
    property int selectedIndex: -1
    property string selectedId: ""
    property int bindingCount: 0

    property bool adding: false
    property bool addMode: false
    property bool capturing: false
    property bool captureForAdd: false
    property string pendingKeys: ""
    property string modifierHint: ""
    property string captureTarget: ""
    property string captureWarning: ""
    property string errorText: ""

    signal dismissed()
    signal resetAllRequested()

    function openList() {
        addMode = false
        adding = false
        capturing = false
        pendingKeys = ""
        modifierHint = ""
        captureWarning = ""
        errorText = ""
        selectedId = ""
        filterText = ""
        if (searchInput)
            searchInput.text = ""
        if (!opened) {
            open()
        } else {
            backend.refreshShortcuts()
            rebuild()
            content.forceActiveFocus()
        }
    }

    function openAdd() {
        openList()
        addMode = true
        startAdd()
    }

    function takeFocus() {
        if (capturing) {
            captureFocus.forceActiveFocus()
        } else if (adding) {
            nameInput.forceActiveFocus()
        } else {
            content.forceActiveFocus()
        }
    }

    function firstBindingRow(model) {
        for (var i = 0; i < model.length; ++i)
            if (!model[i].header)
                return i
        return -1
    }

    function rebuild() {
        var source = backend.shortcuts || []
        var query = filterText.trim().toLowerCase()
        var next = []
        var previousCategory = ""
        var count = 0

        for (var i = 0; i < source.length; ++i) {
            var binding = source[i]
            var haystack = (binding.description + " " + binding.displayKeys + " "
                + binding.category + " " + (binding.custom ? "custom" : "")
                + (binding.overridden ? "overridden" : "")).toLowerCase()
            if (query !== "" && haystack.indexOf(query) < 0)
                continue
            if (binding.category !== previousCategory) {
                next.push({ header: true, title: binding.category })
                previousCategory = binding.category
            }
            next.push({ header: false, binding: binding })
            ++count
        }

        viewModel = next
        bindingCount = count

        var index = -1
        for (var row = 0; row < next.length; ++row) {
            if (!next[row].header && next[row].binding.id === selectedId) {
                index = row
                break
            }
        }
        if (index < 0)
            index = firstBindingRow(next)

        selectedIndex = index
        selectedId = index >= 0 ? next[index].binding.id : ""
        if (list && index >= 0) {
            list.currentIndex = index
            Qt.callLater(function() { list.positionViewAtIndex(index, ListView.Contain) })
        }
    }

    function selectRow(index) {
        if (index < 0 || index >= viewModel.length || viewModel[index].header)
            return
        selectedIndex = index
        selectedId = viewModel[index].binding.id
        errorText = ""
        if (list) {
            list.currentIndex = index
            list.positionViewAtIndex(index, ListView.Contain)
        }
    }

    function moveSelection(delta) {
        var index = selectedIndex
        for (var step = 0; step < 200; ++step) {
            index += delta
            if (index < 0 || index >= viewModel.length)
                return
            if (!viewModel[index].header) {
                selectRow(index)
                return
            }
        }
    }

    function selectedBinding() {
        if (selectedIndex < 0 || selectedIndex >= viewModel.length)
            return null
        var entry = viewModel[selectedIndex]
        return entry && !entry.header ? entry.binding : null
    }

    function editSelected() {
        var binding = selectedBinding()
        if (!binding)
            return
        if (!binding.editable) {
            errorText = qsTr("This is a shared or hold binding; edit it in bindings.lua.")
            return
        }
        beginCapture(false)
    }

    function startAdd() {
        if (capturing)
            return
        adding = true
        addMode = true
        pendingKeys = ""
        modifierHint = ""
        captureWarning = ""
        errorText = ""
        if (nameInput)
            nameInput.text = ""
        if (commandInput)
            commandInput.text = ""
        Qt.callLater(function() { nameInput.forceActiveFocus() })
    }

    function cancelAdd() {
        adding = false
        addMode = false
        pendingKeys = ""
        modifierHint = ""
        errorText = ""
        content.forceActiveFocus()
    }

    function beginCapture(forAdd) {
        var binding = selectedBinding()
        if (!forAdd && !binding)
            return
        if (!forAdd && !binding.editable) {
            errorText = qsTr("This action is read-only in Nexus.")
            return
        }
        captureForAdd = forAdd
        captureTarget = forAdd ? "" : binding.description
        captureWarning = (!forAdd && binding.shared)
            ? qsTr("This chord also triggers other actions. They stay unbound until Reset all.")
            : ""
        capturing = true
        pendingKeys = ""
        modifierHint = ""
        errorText = ""
        Qt.callLater(function() { captureFocus.forceActiveFocus() })
    }

    function cancelCapture() {
        capturing = false
        pendingKeys = ""
        modifierHint = ""
        captureTarget = ""
        captureWarning = ""
        errorText = ""
        if (adding)
            Qt.callLater(function() { nameInput.forceActiveFocus() })
        else
            content.forceActiveFocus()
    }

    function applyCapture() {
        if (pendingKeys === "") {
            errorText = qsTr("Press a key combination first.")
            return
        }
        if (captureForAdd) {
            capturing = false
            adding = true
            Qt.callLater(function() { nameInput.forceActiveFocus() })
            return
        }
        var binding = selectedBinding()
        if (!binding)
            return
        var error = backend.reassignShortcut(binding.id, pendingKeys)
        if (error !== "") {
            errorText = error
            return
        }
        capturing = false
        pendingKeys = ""
        captureTarget = ""
        captureWarning = ""
        errorText = ""
        content.forceActiveFocus()
    }

    function submitAdd() {
        if (pendingKeys === "") {
            errorText = qsTr("Record a key combination for this shortcut.")
            return
        }
        var error = backend.addShortcut(pendingKeys, nameInput.text, commandInput.text)
        if (error !== "") {
            errorText = error
            return
        }
        adding = false
        addMode = false
        pendingKeys = ""
        errorText = ""
        content.forceActiveFocus()
    }

    function resetSelected() {
        var binding = selectedBinding()
        if (!binding)
            return
        var error = backend.resetShortcut(binding.id)
        if (error !== "")
            errorText = error
        else
            errorText = ""
    }

    function resetAll() {
        resetAllRequested()
    }

    function modifiersText(modifiers) {
        var parts = []
        if (modifiers & Qt.MetaModifier)
            parts.push("SUPER")
        if (modifiers & Qt.ControlModifier)
            parts.push("CTRL")
        if (modifiers & Qt.AltModifier)
            parts.push("ALT")
        if (modifiers & Qt.ShiftModifier)
            parts.push("SHIFT")
        return parts.join(" + ")
    }

    function keyName(event) {
        var key = event.key
        if (key >= Qt.Key_A && key <= Qt.Key_Z)
            return String.fromCharCode(key).toUpperCase()
        if (key >= Qt.Key_0 && key <= Qt.Key_9)
            return String.fromCharCode(key)
        if (key >= Qt.Key_F1 && key <= Qt.Key_F12)
            return "F" + (key - Qt.Key_F1 + 1)

        switch (key) {
        case Qt.Key_Return:
        case Qt.Key_Enter: return "RETURN"
        case Qt.Key_Space: return "SPACE"
        case Qt.Key_Tab: return "TAB"
        case Qt.Key_Backspace: return "BACKSPACE"
        case Qt.Key_Escape: return "ESCAPE"
        case Qt.Key_Delete: return "DELETE"
        case Qt.Key_Insert: return "INSERT"
        case Qt.Key_Home: return "HOME"
        case Qt.Key_End: return "END"
        case Qt.Key_PageUp: return "PAGEUP"
        case Qt.Key_PageDown: return "PAGEDOWN"
        case Qt.Key_Left: return "LEFT"
        case Qt.Key_Right: return "RIGHT"
        case Qt.Key_Up: return "UP"
        case Qt.Key_Down: return "DOWN"
        case Qt.Key_Print: return "PRINT"
        case Qt.Key_Menu: return "MENU"
        case Qt.Key_Comma: return "COMMA"
        case Qt.Key_Period: return "PERIOD"
        case Qt.Key_Slash: return "SLASH"
        case Qt.Key_Minus: return "MINUS"
        case Qt.Key_Equal: return "EQUAL"
        case Qt.Key_QuoteLeft: return "GRAVE"
        case Qt.Key_Semicolon: return "SEMICOLON"
        case Qt.Key_Apostrophe: return "APOSTROPHE"
        case Qt.Key_BracketLeft: return "BRACKETLEFT"
        case Qt.Key_BracketRight: return "BRACKETRIGHT"
        case Qt.Key_Backslash: return "BACKSLASH"
        case Qt.Key_Colon: return "SEMICOLON"
        case Qt.Key_Question: return "SLASH"
        case Qt.Key_Plus: return "EQUAL"
        case Qt.Key_Underscore: return "MINUS"
        case Qt.Key_Exclam: return "1"
        case Qt.Key_At: return "2"
        case Qt.Key_NumberSign: return "3"
        case Qt.Key_Dollar: return "4"
        case Qt.Key_Percent: return "5"
        case Qt.Key_AsciiCircum: return "6"
        case Qt.Key_Ampersand: return "7"
        case Qt.Key_Asterisk: return "8"
        case Qt.Key_ParenLeft: return "9"
        case Qt.Key_ParenRight: return "0"
        case Qt.Key_QuoteDbl: return "APOSTROPHE"
        case Qt.Key_Less: return "COMMA"
        case Qt.Key_Greater: return "PERIOD"
        case Qt.Key_Bar: return "BACKSLASH"
        case Qt.Key_BraceLeft: return "BRACKETLEFT"
        case Qt.Key_BraceRight: return "BRACKETRIGHT"
        case Qt.Key_AsciiTilde: return "GRAVE"
        case Qt.Key_MediaPlay: return "XF86AudioPlay"
        case Qt.Key_MediaPause: return "XF86AudioPause"
        case Qt.Key_MediaNext: return "XF86AudioNext"
        case Qt.Key_MediaPrevious: return "XF86AudioPrev"
        case Qt.Key_MediaStop: return "XF86AudioStop"
        case Qt.Key_VolumeUp: return "XF86AudioRaiseVolume"
        case Qt.Key_VolumeDown: return "XF86AudioLowerVolume"
        case Qt.Key_VolumeMute: return "XF86AudioMute"
        }

        if (event.text.length === 1 && event.text.trim() !== "")
            return event.text.toUpperCase()
        return ""
    }

    function chordFor(event) {
        var name = keyName(event)
        if (name === "")
            return ""
        var parts = []
        if (event.modifiers & Qt.MetaModifier)
            parts.push("SUPER")
        if (event.modifiers & Qt.ControlModifier)
            parts.push("CTRL")
        if (event.modifiers & Qt.AltModifier)
            parts.push("ALT")
        if (event.modifiers & Qt.ShiftModifier)
            parts.push("SHIFT")
        parts.push(name)
        return parts.join(" + ")
    }

    function badgesFor(binding) {
        var badges = []
        if (binding.custom)
            badges.push({ text: "CUSTOM", color: theme.green })
        if (binding.overridden)
            badges.push({ text: "OVERRIDDEN", color: theme.accent })
        if (binding.shared)
            badges.push({ text: "SHARED", color: theme.yellow })
        if (!binding.editable)
            badges.push({ text: "READ-ONLY", color: theme.red })
        return badges
    }

    Overlay.modal: Rectangle { color: "#d4010206" }

    background: Rectangle {
        color: "#060a14"
        border.width: 1
        border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.55)
        radius: Math.min(theme.radius, 2)
    }

    onOpened: {
        backend.refreshShortcuts()
        rebuild()
        content.forceActiveFocus()
        if (addMode)
            startAdd()
    }

    onClosed: {
        adding = false
        addMode = false
        capturing = false
        pendingKeys = ""
        modifierHint = ""
        captureTarget = ""
        captureWarning = ""
        errorText = ""
        dismissed()
    }

    Connections {
        target: backend
        function onShortcutsChanged() { popup.rebuild() }
    }

    contentItem: Item {
        id: content
        focus: true

        Keys.onPressed: function(event) {
            if (popup.capturing)
                return
            if (popup.adding && (nameInput.activeFocus || commandInput.activeFocus))
                return
            if (searchInput.activeFocus)
                return

            var key = event.key
            if (key === Qt.Key_Up || key === Qt.Key_K) {
                popup.moveSelection(-1)
                event.accepted = true
            } else if (key === Qt.Key_Down || key === Qt.Key_J) {
                popup.moveSelection(1)
                event.accepted = true
            } else if (key === Qt.Key_Return || key === Qt.Key_Enter) {
                popup.editSelected()
                event.accepted = true
            } else if (key === Qt.Key_R && (event.modifiers & Qt.ControlModifier) !== 0) {
                backend.refreshShortcuts()
                event.accepted = true
            } else if (key === Qt.Key_R) {
                popup.resetSelected()
                event.accepted = true
            } else if (key === Qt.Key_N || key === Qt.Key_A) {
                popup.startAdd()
                event.accepted = true
            } else if (event.text === "/") {
                searchInput.forceActiveFocus()
                event.accepted = true
            } else if (key === Qt.Key_Escape) {
                if (popup.adding)
                    popup.cancelAdd()
                else if (popup.filterText !== "") {
                    searchInput.text = ""
                    popup.filterText = ""
                    popup.rebuild()
                    content.forceActiveFocus()
                } else {
                    popup.close()
                }
                event.accepted = true
            }
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                NexusMark { Layout.preferredWidth: 28; Layout.preferredHeight: 28 }

                ColumnLayout {
                    spacing: 2
                    Text {
                        text: qsTr("KEYBOARD SHORTCUTS")
                        color: theme.accent
                        font.family: popup.mono
                        font.pixelSize: 14
                        font.letterSpacing: 2.6
                    }
                    Text {
                        text: qsTr("Every binding Omarchy loads, including yours.")
                        color: theme.softForeground
                        font.family: popup.mono
                        font.pixelSize: 9
                    }
                }

                Item { Layout.fillWidth: true }

                Text {
                    text: qsTr("%1 ACTIONS").arg(popup.bindingCount)
                    color: theme.accent
                    font.family: popup.mono
                    font.pixelSize: 9
                    font.letterSpacing: 1.2
                }

                HudButton {
                    text: qsTr("Add")
                    compact: true
                    onClicked: popup.startAdd()
                }
                HudButton {
                    text: qsTr("Reset all")
                    compact: true
                    danger: true
                    onClicked: popup.resetAll()
                }
                HudButton {
                    text: qsTr("Close")
                    compact: true
                    onClicked: popup.close()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 34
                color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.025)
                border.width: 1
                border.color: searchInput.activeFocus
                    ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.75)
                    : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.3)
                radius: Math.min(theme.radius, 2)

                Text {
                    visible: searchInput.text === "" && !searchInput.activeFocus
                    z: 1
                    text: qsTr("SEARCH SHORTCUTS OR ACTIONS")
                    color: theme.faintForeground
                    font.family: popup.mono
                    font.pixelSize: 9
                    anchors.left: parent.left
                    anchors.leftMargin: 36
                    anchors.verticalCenter: parent.verticalCenter
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 8

                    Text {
                        text: "\uf002"
                        color: searchInput.activeFocus ? theme.accent : theme.softForeground
                        font.family: popup.mono
                        font.pixelSize: 10
                    }

                    TextInput {
                        id: searchInput
                        Layout.fillWidth: true
                        color: theme.brightForeground
                        selectionColor: theme.selection
                        selectedTextColor: theme.background
                        font.family: popup.mono
                        font.pixelSize: 10
                        clip: true
                        activeFocusOnPress: true

                        onTextChanged: {
                            popup.filterText = text
                            popup.rebuild()
                        }

                        Keys.onDownPressed: {
                            content.forceActiveFocus()
                            popup.moveSelection(1)
                        }
                        Keys.onUpPressed: {
                            content.forceActiveFocus()
                            popup.moveSelection(-1)
                        }
                        Keys.onEscapePressed: {
                            if (text !== "") {
                                text = ""
                            } else {
                                content.forceActiveFocus()
                            }
                        }
                        Keys.onReturnPressed: content.forceActiveFocus()
                    }

                    Item { Layout.fillWidth: true }

                    Text {
                        text: qsTr("%1 / %2").arg(popup.bindingCount)
                            .arg((backend.shortcuts || []).length)
                        color: theme.faintForeground
                        font.family: popup.mono
                        font.pixelSize: 8
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.25)
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ListView {
                    id: list
                    anchors.fill: parent
                    clip: true
                    model: popup.viewModel
                    spacing: 0
                    boundsBehavior: Flickable.StopAtBounds
                    currentIndex: popup.selectedIndex

                    delegate: Item {
                        width: list.width
                        height: modelData.header ? 28 : 50

                        Item {
                            visible: modelData.header
                            anchors.fill: parent

                            Text {
                                anchors.left: parent.left
                                anchors.leftMargin: 6
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.header ? modelData.title.toUpperCase() : ""
                                color: theme.accent
                                font.family: popup.mono
                                font.pixelSize: 9
                                font.letterSpacing: 1.8
                            }

                            Rectangle {
                                anchors.left: parent.left
                                anchors.leftMargin: 6
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                height: 1
                                color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                            }
                        }

                        Rectangle {
                            id: row
                            visible: !modelData.header
                            anchors.fill: parent
                            color: modelData.binding && popup.selectedId === modelData.binding.id
                                ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.075)
                                : (hover.hovered
                                    ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.03)
                                    : "transparent")

                            Rectangle {
                                anchors.left: parent.left
                                anchors.top: parent.top
                                anchors.bottom: parent.bottom
                                width: 2
                                color: modelData.binding && popup.selectedId === modelData.binding.id
                                    ? theme.accent : "transparent"
                            }

                            Text {
                                id: chord
                                x: 18
                                width: 278
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.binding ? modelData.binding.displayKeys : ""
                                color: modelData.binding && popup.selectedId === modelData.binding.id
                                    ? theme.accent : theme.brightForeground
                                font.family: popup.mono
                                font.pixelSize: 10
                                font.letterSpacing: 0.4
                                elide: Text.ElideRight
                            }

                            Text {
                                id: description
                                x: 308
                                width: Math.max(80, parent.width - 308 - badges.width - 34)
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.binding ? modelData.binding.description : ""
                                color: theme.brightForeground
                                font.family: popup.mono
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }

                            Row {
                                id: badges
                                anchors.right: parent.right
                                anchors.rightMargin: 18
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 5

                                Repeater {
                                    model: modelData.binding ? popup.badgesFor(modelData.binding) : []
                                    delegate: Rectangle {
                                        width: badgeLabel.implicitWidth + 10
                                        height: 17
                                        color: "transparent"
                                        border.width: 1
                                        border.color: modelData.color
                                        radius: Math.min(theme.radius, 2)

                                        Text {
                                            id: badgeLabel
                                            anchors.centerIn: parent
                                            text: modelData.text
                                            color: modelData.color
                                            font.family: popup.mono
                                            font.pixelSize: 7
                                            font.letterSpacing: 0.8
                                        }
                                    }
                                }
                            }

                            Rectangle {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                height: 1
                                color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.12)
                            }

                            MouseArea {
                                id: hover
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    popup.selectRow(index)
                                    content.forceActiveFocus()
                                }
                                onDoubleClicked: {
                                    popup.selectRow(index)
                                    popup.editSelected()
                                }
                            }
                        }
                    }
                }

                Column {
                    anchors.centerIn: parent
                    spacing: 8
                    visible: popup.bindingCount === 0

                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: backend.shortcutsLoading
                            ? qsTr("READING OMARCHY'S BINDINGS…")
                            : (backend.shortcutsError !== ""
                                ? backend.shortcutsError
                                : qsTr("NO SHORTCUTS FOUND"))
                        color: backend.shortcutsError !== ""
                            ? theme.yellow : theme.softForeground
                        font.family: popup.mono
                        font.pixelSize: 10
                        width: 600
                        wrapMode: Text.Wrap
                        horizontalAlignment: Text.AlignHCenter
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Text {
                    Layout.fillWidth: true
                    text: qsTr("↑↓ MOVE   ·   ENTER REBIND   ·   R RESET   ·   N ADD   ·   / SEARCH   ·   ESC CLOSE")
                    color: theme.faintForeground
                    font.family: popup.mono
                    font.pixelSize: 8
                    elide: Text.ElideRight
                }

                Text {
                    visible: popup.errorText !== ""
                    text: popup.errorText
                    color: theme.red
                    font.family: popup.mono
                    font.pixelSize: 8
                    elide: Text.ElideRight
                    Layout.maximumWidth: 420
                    horizontalAlignment: Text.AlignRight
                }

                Text {
                    visible: popup.errorText === "" && backend.shortcutsError !== ""
                    text: backend.shortcutsError
                    color: theme.yellow
                    font.family: popup.mono
                    font.pixelSize: 8
                    elide: Text.ElideRight
                    Layout.maximumWidth: 360
                    horizontalAlignment: Text.AlignRight
                }
            }
        }

        Rectangle {
            id: addPanel
            anchors.fill: parent
            visible: popup.adding && !popup.capturing
            z: 5
            color: "#060a14"
            border.width: 1
            border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.55)
            radius: Math.min(theme.radius, 2)

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 38
                spacing: 14

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: qsTr("NEW CUSTOM SHORTCUT")
                        color: theme.accent
                        font.family: popup.mono
                        font.pixelSize: 14
                        font.letterSpacing: 2.4
                    }
                    Item { Layout.fillWidth: true }
                    HudButton { text: qsTr("Cancel"); compact: true; onClicked: popup.cancelAdd() }
                }

                Text {
                    text: qsTr("Bind a command to a chord. The command runs exactly as written; use uwsm-app -- for GUI programs.")
                    color: theme.softForeground
                    font.family: popup.mono
                    font.pixelSize: 10
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Text {
                        text: qsTr("NAME")
                        color: theme.softForeground
                        font.family: popup.mono
                        font.pixelSize: 8
                        font.letterSpacing: 1.4
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        height: 38
                        color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.03)
                        border.width: 1
                        border.color: nameInput.activeFocus
                            ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.75)
                            : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.35)
                        radius: Math.min(theme.radius, 2)
                        TextInput {
                            id: nameInput
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            color: theme.brightForeground
                            selectionColor: theme.selection
                            selectedTextColor: theme.background
                            font.family: popup.mono
                            font.pixelSize: 11
                            clip: true
                            activeFocusOnPress: true
                            onAccepted: commandInput.forceActiveFocus()
                            Keys.onEscapePressed: popup.cancelAdd()
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Text {
                        text: qsTr("COMMAND")
                        color: theme.softForeground
                        font.family: popup.mono
                        font.pixelSize: 8
                        font.letterSpacing: 1.4
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        height: 38
                        color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.03)
                        border.width: 1
                        border.color: commandInput.activeFocus
                            ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.75)
                            : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.35)
                        radius: Math.min(theme.radius, 2)
                        TextInput {
                            id: commandInput
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            color: theme.brightForeground
                            selectionColor: theme.selection
                            selectedTextColor: theme.background
                            font.family: popup.mono
                            font.pixelSize: 11
                            clip: true
                            activeFocusOnPress: true
                            onAccepted: popup.submitAdd()
                            Keys.onEscapePressed: popup.cancelAdd()
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Text {
                        text: qsTr("KEY COMBINATION")
                        color: theme.softForeground
                        font.family: popup.mono
                        font.pixelSize: 8
                        font.letterSpacing: 1.4
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Text {
                            Layout.fillWidth: true
                            text: popup.pendingKeys !== ""
                                ? popup.pendingKeys : qsTr("NOT RECORDED")
                            color: popup.pendingKeys !== ""
                                ? theme.accent : theme.faintForeground
                            font.family: popup.mono
                            font.pixelSize: 12
                            font.letterSpacing: 0.6
                        }
                        HudButton {
                            text: qsTr("Record keys")
                            compact: true
                            onClicked: popup.beginCapture(true)
                        }
                    }
                }

                Text {
                    visible: popup.errorText !== ""
                    text: popup.errorText
                    color: theme.red
                    font.family: popup.mono
                    font.pixelSize: 9
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }

                Item { Layout.fillHeight: true }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Item { Layout.fillWidth: true }
                    HudButton {
                        text: qsTr("Add shortcut")
                        onClicked: popup.submitAdd()
                        enabled: popup.pendingKeys !== "" && nameInput.text.trim() !== ""
                            && commandInput.text.trim() !== ""
                    }
                }
            }
        }

        Rectangle {
            id: capturePanel
            anchors.fill: parent
            visible: popup.capturing
            z: 6
            color: "#060a14"
            border.width: 1
            border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.65)
            radius: Math.min(theme.radius, 2)

            FocusScope {
                id: captureFocus
                anchors.fill: parent
                focus: popup.capturing

                Keys.onPressed: function(event) {
                    event.accepted = true
                    if (event.key === Qt.Key_Escape) {
                        popup.cancelCapture()
                        return
                    }
                    if (event.key === Qt.Key_Backspace) {
                        popup.pendingKeys = ""
                        popup.modifierHint = ""
                        return
                    }
                    if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                        popup.applyCapture()
                        return
                    }
                    if (event.key === Qt.Key_Shift || event.key === Qt.Key_Control
                        || event.key === Qt.Key_Alt || event.key === Qt.Key_Meta) {
                        var held = popup.modifiersText(event.modifiers)
                        popup.modifierHint = held !== "" ? held + " + …" : qsTr("PRESS A COMBINATION")
                        return
                    }
                    var chord = popup.chordFor(event)
                    if (chord !== "") {
                        popup.pendingKeys = chord
                        popup.modifierHint = ""
                        popup.errorText = ""
                    }
                }

                ColumnLayout {
                    anchors.centerIn: parent
                    width: Math.min(620, parent.width - 80)
                    spacing: 14

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: popup.captureForAdd
                            ? qsTr("RECORD A KEY COMBINATION")
                            : qsTr("REASSIGN SHORTCUT")
                        color: theme.accent
                        font.family: popup.mono
                        font.pixelSize: 13
                        font.letterSpacing: 2.2
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: !popup.captureForAdd
                        text: popup.captureTarget
                        color: theme.softForeground
                        font.family: popup.mono
                        font.pixelSize: 10
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideRight
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 94
                        color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.05)
                        border.width: 1
                        border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.45)
                        radius: Math.min(theme.radius, 2)

                        Text {
                            anchors.centerIn: parent
                            width: parent.width - 30
                            text: popup.pendingKeys !== ""
                                ? popup.pendingKeys
                                : (popup.modifierHint !== ""
                                    ? popup.modifierHint
                                    : qsTr("PRESS A COMBINATION"))
                            color: popup.pendingKeys !== "" ? theme.accent : theme.softForeground
                            font.family: popup.mono
                            font.pixelSize: 18
                            font.letterSpacing: 1.2
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.Wrap
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("ENTER APPLY   ·   BACKSPACE CLEAR   ·   ESC CANCEL")
                        color: theme.faintForeground
                        font.family: popup.mono
                        font.pixelSize: 9
                        horizontalAlignment: Text.AlignHCenter
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: popup.captureWarning !== ""
                        text: popup.captureWarning
                        color: theme.yellow
                        font.family: popup.mono
                        font.pixelSize: 9
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: popup.errorText !== ""
                        text: popup.errorText
                        color: theme.red
                        font.family: popup.mono
                        font.pixelSize: 9
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                    }
                }
            }
        }
    }

    // Main.qml provides the monospace family through this alias.
    property string mono: "JetBrainsMono Nerd Font"
}
