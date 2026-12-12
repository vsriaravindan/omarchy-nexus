import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win

    width: 1120
    height: 700
    minimumWidth: 880
    minimumHeight: 560
    visible: true
    title: qsTr("Nexus")
    color: theme.background

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    readonly property string mono: "JetBrainsMono Nerd Font"
    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft

    property var sectionsData: backend.sections
    property int sectionIndex: 0
    property var flatModel: []
    property int selectedRow: 0
    property string selectedId: ""
    property string searchText: ""
    property string openChoiceId: ""
    property string pendingConfirmId: ""
    property var pendingConfirmValue: null
    property bool toastVisible: false
    property string toastText: ""
    property bool toastError: false
    property var now: new Date()

    readonly property var currentSection: {
        if (!sectionsData || sectionsData.length === 0)
            return null
        var index = Math.max(0, Math.min(sectionIndex, sectionsData.length - 1))
        return sectionsData[index]
    }
    readonly property var currentControl: {
        var entry = flatModel[selectedRow]
        return entry && entry.kind === "item" ? entry.item : null
    }

    function pad2(value) {
        return value < 10 ? "0" + value : "" + value
    }

    function firstItemRow(model) {
        for (var i = 0; i < model.length; ++i)
            if (model[i].kind === "item")
                return i
        return -1
    }

    function rebuild() {
        var next = []
        var query = searchText.trim().toLowerCase()
        if (query !== "") {
            for (var s = 0; s < sectionsData.length; ++s) {
                var section = sectionsData[s]
                var matches = []
                for (var g = 0; g < section.groups.length; ++g) {
                    var items = section.groups[g].items
                    for (var i = 0; i < items.length; ++i) {
                        var control = items[i]
                        var haystack = (control.label + " " + control.description + " "
                            + control.display + " " + control.note).toLowerCase()
                        if (haystack.indexOf(query) >= 0)
                            matches.push(control)
                    }
                }
                if (matches.length > 0) {
                    next.push({ kind: "section", title: section.title, icon: section.icon,
                                count: matches.length })
                    for (var m = 0; m < matches.length; ++m)
                        next.push({ kind: "item", item: matches[m] })
                }
            }
        } else if (sectionsData && sectionsData.length > 0) {
            var activeIndex = Math.max(0, Math.min(sectionIndex, sectionsData.length - 1))
            var activeSection = sectionsData[activeIndex]
            for (var groupIndex = 0; groupIndex < activeSection.groups.length; ++groupIndex) {
                var group = activeSection.groups[groupIndex]
                next.push({ kind: "group", title: group.title })
                for (var itemIndex = 0; itemIndex < group.items.length; ++itemIndex)
                    next.push({ kind: "item", item: group.items[itemIndex] })
            }
        }

        flatModel = next

        var row = -1
        for (var r = 0; r < next.length; ++r)
            if (next[r].kind === "item" && next[r].item.id === selectedId) {
                row = r
                break
            }
        if (row < 0)
            row = firstItemRow(next)
        selectedRow = row
        selectedId = row >= 0 ? next[row].item.id : ""

        Qt.callLater(function() {
            if (list && row >= 0)
                list.positionViewAtIndex(row, ListView.Contain)
        })
    }

    function selectSection(index) {
        if (!sectionsData || sectionsData.length === 0)
            return
        var count = sectionsData.length
        sectionIndex = ((index % count) + count) % count
        selectedId = ""
        if (searchField.text !== "")
            searchField.text = ""
        openChoiceId = ""
        rebuild()
        keyRoot.forceActiveFocus()
        if (list)
            list.positionViewAtBeginning()
    }

    function selectRow(row) {
        if (row < 0 || row >= flatModel.length)
            return
        selectedRow = row
        if (flatModel[row].kind === "item")
            selectedId = flatModel[row].item.id
        if (list)
            list.positionViewAtIndex(row, ListView.Contain)
        keyRoot.forceActiveFocus()
    }

    function selectById(id) {
        for (var i = 0; i < flatModel.length; ++i)
            if (flatModel[i].kind === "item" && flatModel[i].item.id === id) {
                selectRow(i)
                return
            }
    }

    function moveSelection(delta) {
        if (flatModel.length === 0)
            return
        var row = selectedRow
        for (var step = 0; step < flatModel.length; ++step) {
            row += delta
            if (row < 0)
                row = flatModel.length - 1
            if (row >= flatModel.length)
                row = 0
            if (flatModel[row].kind === "item") {
                selectRow(row)
                return
            }
        }
    }

    function activateSelected() {
        var entry = flatModel[selectedRow]
        if (!entry || entry.kind !== "item")
            return
        var control = entry.item
        if (control.type === "toggle") {
            backend.setValue(control.id, control.value !== true)
        } else if (control.type === "choice") {
            openChoice(control)
        } else if (control.type === "action") {
            runAction(control)
        }
    }

    function adjustSelected(delta) {
        var entry = flatModel[selectedRow]
        if (!entry || entry.kind !== "item")
            return
        var control = entry.item
        if (control.type === "slider") {
            var step = Number(control.step) > 0 ? Number(control.step) : 1
            var value = Number(control.value) + delta * step
            value = Math.max(Number(control.min), Math.min(Number(control.max), value))
            if (value !== Number(control.value))
                backend.setValue(control.id, value)
        } else if (control.type === "choice") {
            if (control.confirm === true) {
                openChoice(control)
                return
            }
            var options = control.options || []
            if (options.length === 0)
                return
            var index = 0
            for (var i = 0; i < options.length; ++i)
                if (options[i].value === control.value) {
                    index = i
                    break
                }
            index = (index + delta + options.length) % options.length
            backend.setValue(control.id, options[index].value)
        } else if (control.type === "toggle") {
            if (delta < 0 && control.value === true)
                backend.setValue(control.id, false)
            else if (delta > 0 && control.value !== true)
                backend.setValue(control.id, true)
        }
    }

    function openChoice(control) {
        selectedId = control.id
        openChoiceId = control.id
        keyRoot.forceActiveFocus()
    }

    function setItemValue(control, value) {
        var needsConfirm = control.confirm === true
        if (control.id === "power.idle.action")
            needsConfirm = value === "suspend" || value === "hibernate" || value === "shutdown"

        if (needsConfirm) {
            win.pendingConfirmId = control.id
            win.pendingConfirmValue = value
            win.openChoiceId = ""
            var prompt = control
            if (control.id === "power.idle.action") {
                var labels = {
                    suspend: qsTr("Suspend after idle"),
                    hibernate: qsTr("Hibernate after idle"),
                    shutdown: qsTr("Shut down after idle")
                }
                prompt = {
                    label: labels[value] || control.label,
                    description: qsTr("The Nexus idle service runs this automatically once the machine has been idle for the configured delay."),
                    note: value === "shutdown"
                        ? qsTr("Every app closes automatically; this cannot be undone.")
                        : qsTr("This runs automatically without another prompt."),
                    danger: value === "shutdown"
                }
            } else if (control.id === "system.channel") {
                prompt = {
                    label: qsTr("Switch channel to %1").replace("%1", String(value).toUpperCase()),
                    description: control.description,
                    note: control.note,
                    danger: false
                }
            }
            confirmPopup.ask(prompt)
            keyRoot.forceActiveFocus()
            return
        }

        backend.setValue(control.id, value)
        openChoiceId = ""
        keyRoot.forceActiveFocus()
    }

    function runAction(control) {
        if (control.id === "network.scan") {
            wifiPopup.start()
            return
        }
        if (control.id === "about.help") {
            helpPopup.open()
            return
        }
        if (control.confirm === true) {
            pendingConfirmId = control.id
            confirmPopup.ask(control)
            return
        }
        backend.activate(control.id)
        keyRoot.forceActiveFocus()
    }

    function focusSearch() {
        searchField.forceActiveFocus()
        searchField.cursorPosition = searchField.text.length
    }

    function clearSearch() {
        if (searchField.text !== "") {
            searchField.text = ""
            keyRoot.forceActiveFocus()
        }
    }

    function showToast(message, error) {
        if (!message || message.length === 0)
            return
        toastText = message
        toastError = error === true
        toastVisible = true
        toastTimer.restart()
    }

    function shortKey(index) {
        return index < 10 ? "0" + index : "" + index
    }

    onSectionsDataChanged: {
        if (!sectionsData)
            return
        if (sectionIndex >= sectionsData.length)
            sectionIndex = Math.max(0, sectionsData.length - 1)
        rebuild()
    }

    onSectionIndexChanged: rebuild()

    onSearchTextChanged: {
        selectedId = ""
        if (sectionsData && sectionsData.length > 0)
            rebuild()
    }

    onActiveChanged: {
        if (active && sectionsData && sectionsData.length > 0)
            focusRefresh.start()
    }

    Component.onCompleted: {
        keyRoot.forceActiveFocus()
        if ((typeof startSection !== "undefined" && startSection > 0)
                || (typeof startOverlay !== "undefined" && startOverlay !== ""))
            previewTimer.start()
    }

    function showPreview() {
        if (typeof startSection !== "undefined" && startSection > 0)
            selectSection(startSection)
        if (typeof startOverlay === "undefined" || startOverlay === "")
            return

        switch (startOverlay) {
        case "help":
            helpPopup.open()
            break
        case "wifi":
            wifiPopup.start()
            break
        case "confirm":
            confirmPopup.ask({
                label: qsTr("Reboot this machine"),
                description: qsTr("The session ends and the machine restarts."),
                note: "",
                danger: true
            })
            break
        case "choice":
            selectSection(0)
            selectById("theme")
            Qt.callLater(function() { win.openChoiceId = "theme" })
            break
        case "search":
            searchField.text = "volume"
            focusSearch()
            break
        case "idle":
            selectSection(6)
            Qt.callLater(function() {
                win.selectById("power.idle.timeout")
                if (list)
                    list.positionViewAtIndex(win.selectedRow, ListView.Center)
            })
            break
        case "keys":
            selectSection(3)
            Qt.callLater(function() { backend.activate("keyboard.open") })
            break
        case "keyadd":
            selectSection(3)
            Qt.callLater(function() { backend.activate("keyboard.add") })
            break
        }
    }

    Timer {
        id: previewTimer
        interval: 2800
        onTriggered: win.showPreview()
    }

    Timer {
        interval: 1000
        running: true
        repeat: true
        triggeredOnStart: true
        onTriggered: win.now = new Date()
    }

    Timer {
        id: focusRefresh
        interval: 900
        onTriggered: {
            if (!backend.busy && !backend.loading)
                backend.refresh()
        }
    }

    Timer {
        id: toastTimer
        interval: 4200
        onTriggered: win.toastVisible = false
    }

    Connections {
        target: backend
        function onToast(message, error) { win.showToast(message, error) }
        function onShortcutsRequested(add) {
            if (add)
                keysPopup.openAdd()
            else
                keysPopup.openList()
        }
    }

    HudBackground {
        anchors.fill: parent
    }

    Item {
        id: keyRoot
        anchors.fill: parent
        focus: true

        Keys.onPressed: function(event) {
            if (keysPopup.opened)
                return
            if (searchField.activeFocus)
                return
            var key = event.key
            var shift = (event.modifiers & Qt.ShiftModifier) !== 0
            if (key === Qt.Key_Up || key === Qt.Key_K) {
                win.moveSelection(-1)
                event.accepted = true
            } else if (key === Qt.Key_Down || key === Qt.Key_J) {
                win.moveSelection(1)
                event.accepted = true
            } else if (key === Qt.Key_Left || key === Qt.Key_H) {
                win.adjustSelected(-1)
                event.accepted = true
            } else if (key === Qt.Key_Right || key === Qt.Key_L) {
                win.adjustSelected(1)
                event.accepted = true
            } else if (key === Qt.Key_Return || key === Qt.Key_Enter) {
                win.activateSelected()
                event.accepted = true
            } else if (key === Qt.Key_Space) {
                win.activateSelected()
                event.accepted = true
            } else if (key === Qt.Key_Tab || key === Qt.Key_Backtab) {
                win.selectSection(win.sectionIndex + (shift || key === Qt.Key_Backtab ? -1 : 1))
                event.accepted = true
            } else if (event.text === "?") {
                helpPopup.open()
                event.accepted = true
            } else if (event.text === "/" && (event.modifiers & Qt.ControlModifier) === 0) {
                win.focusSearch()
                event.accepted = true
            } else if (key === Qt.Key_Escape) {
                win.clearSearch()
                event.accepted = true
            } else if (key === Qt.Key_R && (event.modifiers & Qt.ControlModifier) !== 0) {
                backend.refresh()
                event.accepted = true
            } else if (key === Qt.Key_Q && (event.modifiers & Qt.ControlModifier) !== 0) {
                Qt.quit()
                event.accepted = true
            } else if (key === Qt.Key_F && (event.modifiers & Qt.ControlModifier) !== 0) {
                win.focusSearch()
                event.accepted = true
            }
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // ------------------------------------------------------------ header
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 78
                color: Qt.rgba(0.015, 0.02, 0.035, 0.78)

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 1
                    color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.28)
                }

                Rectangle {
                    id: headerPulse
                    y: parent.height - 1
                    width: 130
                    height: 1
                    color: theme.accent
                    opacity: 0.85
                    NumberAnimation on x {
                        from: -headerPulse.width
                        to: win.width
                        duration: 7000
                        loops: Animation.Infinite
                    }
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 22
                    anchors.rightMargin: 22
                    spacing: 18

                    RowLayout {
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 11

                        NexusMark {
                            Layout.preferredWidth: 40
                            Layout.preferredHeight: 40
                        }

                        ColumnLayout {
                            spacing: 0
                            Text {
                                text: "NEXUS"
                                color: theme.brightForeground
                                font.family: win.mono
                                font.pixelSize: 19
                                font.letterSpacing: 6
                                font.weight: Font.DemiBold
                            }
                            Text {
                                text: qsTr("OMARCHY CONTROL CENTER")
                                color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.78)
                                font.family: win.mono
                                font.pixelSize: 8
                                font.letterSpacing: 2.1
                            }
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 170
                        Layout.preferredHeight: 40

                        Rectangle {
                            id: searchBox
                            width: Math.min(340, parent.width - 8)
                            height: 34
                            anchors.centerIn: parent
                            color: "#070c17"
                            border.width: 1
                            border.color: searchField.activeFocus
                                ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.75)
                                : Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.28)
                            radius: Math.min(theme.radius, 2)

                            Behavior on border.color { ColorAnimation { duration: 110 } }

                            Text {
                                anchors.left: parent.left
                                anchors.leftMargin: 10
                                anchors.verticalCenter: parent.verticalCenter
                                text: "\uf002"
                                color: searchField.activeFocus ? theme.accent : theme.softForeground
                                font.family: win.mono
                                font.pixelSize: 11
                            }

                            TextField {
                                id: searchField
                                anchors.fill: parent
                                leftPadding: 30
                                rightPadding: 22
                                color: theme.brightForeground
                                font.family: win.mono
                                font.pixelSize: 10
                                inputMethodHints: Qt.ImhNoPredictiveText
                                selectByMouse: true
                                background: null

                                onTextChanged: win.searchText = text

                                Keys.onPressed: function(event) {
                                    if (event.key === Qt.Key_Escape) {
                                        if (text !== "")
                                            text = ""
                                        else
                                            keyRoot.forceActiveFocus()
                                        event.accepted = true
                                    } else if (event.key === Qt.Key_Down) {
                                        win.moveSelection(1)
                                        keyRoot.forceActiveFocus()
                                        event.accepted = true
                                    } else if (event.key === Qt.Key_Up) {
                                        win.moveSelection(-1)
                                        keyRoot.forceActiveFocus()
                                        event.accepted = true
                                    } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                                        win.activateSelected()
                                        event.accepted = true
                                    }
                                }
                            }

                            Text {
                                anchors.left: parent.left
                                anchors.leftMargin: 30
                                anchors.verticalCenter: parent.verticalCenter
                                text: qsTr("SEARCH SETTINGS")
                                visible: searchField.text.length === 0
                                color: theme.faintForeground
                                font.family: win.mono
                                font.pixelSize: 9
                                font.letterSpacing: 1.2
                            }

                            Text {
                                anchors.right: parent.right
                                anchors.rightMargin: 8
                                anchors.verticalCenter: parent.verticalCenter
                                text: "×"
                                visible: searchField.text.length > 0
                                color: theme.softForeground
                                font.family: win.mono
                                font.pixelSize: 14

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        searchField.text = ""
                                        win.focusSearch()
                                    }
                                }
                            }
                        }
                    }

                    RowLayout {
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 13

                        RowLayout {
                            visible: backend.vitals.batteryPresent === true
                            spacing: 4
                            Text {
                                text: "\uf240"
                                color: backend.vitals.batteryPercent <= 20 ? theme.yellow : theme.green
                                font.family: win.mono
                                font.pixelSize: 11
                            }
                            Text {
                                text: (backend.vitals.batteryPercent !== undefined
                                    ? backend.vitals.batteryPercent : 0) + "%"
                                color: backend.vitals.batteryPercent <= 20 ? theme.yellow : theme.brightForeground
                                font.family: win.mono
                                font.pixelSize: 9
                            }
                        }

                        RowLayout {
                            spacing: 4
                            Text {
                                text: backend.vitals.wifiEnabled === true ? "\uf1eb" : "\uf00d"
                                color: backend.vitals.wifiEnabled === true ? theme.accent : theme.softForeground
                                font.family: win.mono
                                font.pixelSize: 11
                            }
                            Text {
                                text: backend.vitals.wifiEnabled === true
                                    ? (backend.vitals.wifiSignal || 0) + "%"
                                    : qsTr("OFF")
                                color: theme.brightForeground
                                font.family: win.mono
                                font.pixelSize: 9
                            }
                        }

                        RowLayout {
                            spacing: 4
                            Text {
                                text: backend.vitals.muted === true ? "\uf6a9" : "\uf028"
                                color: backend.vitals.muted === true ? theme.yellow : theme.accent
                                font.family: win.mono
                                font.pixelSize: 11
                            }
                            Text {
                                text: backend.vitals.muted === true
                                    ? qsTr("MUTE")
                                    : (backend.vitals.volume || 0) + "%"
                                color: backend.vitals.muted === true ? theme.yellow : theme.brightForeground
                                font.family: win.mono
                                font.pixelSize: 9
                            }
                        }

                        RowLayout {
                            visible: backend.vitals.update !== undefined
                                && backend.vitals.update !== ""
                            spacing: 4
                            Rectangle {
                                width: 4
                                height: 4
                                radius: 2
                                color: theme.magenta
                            }
                            Text {
                                text: qsTr("UPD")
                                color: theme.magenta
                                font.family: win.mono
                                font.pixelSize: 8
                                font.letterSpacing: 1.0
                            }
                        }

                        ColumnLayout {
                            spacing: 0
                            Text {
                                text: Qt.formatTime(win.now, "HH:mm:ss")
                                color: theme.brightForeground
                                font.family: win.mono
                                font.pixelSize: 14
                                font.letterSpacing: 1.0
                            }
                            Text {
                                visible: win.width > 980
                                text: {
                                    var language = translator.language
                                    return Qt.formatDate(win.now, "ddd dd MMM").toUpperCase()
                                }
                                color: theme.softForeground
                                font.family: win.mono
                                font.pixelSize: 7
                                font.letterSpacing: 1.2
                                horizontalAlignment: Text.AlignRight
                            }
                        }
                    }
                }
            }

            // ------------------------------------------------------------ body
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                // Sidebar
                Rectangle {
                    Layout.preferredWidth: 250
                    Layout.fillHeight: true
                    color: Qt.rgba(0.012, 0.018, 0.032, 0.62)

                    Rectangle {
                        width: 1
                        height: parent.height
                        x: win.rtl ? 0 : parent.width - width
                        color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                    }

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        anchors.topMargin: 16
                        anchors.bottomMargin: 12
                        spacing: 8

                        RowLayout {
                            Layout.leftMargin: 10
                            Layout.rightMargin: 10
                            spacing: 6
                            Text {
                                text: qsTr("SECTORS")
                                color: theme.softForeground
                                font.family: win.mono
                                font.pixelSize: 8
                                font.letterSpacing: 2.0
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: sectionsData ? pad2(sectionsData.length) : "00"
                                color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.7)
                                font.family: win.mono
                                font.pixelSize: 8
                            }
                        }

                        ListView {
                            id: sectorList
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 1
                            model: win.sectionsData
                            boundsBehavior: Flickable.StopAtBounds

                            delegate: SidebarItem {
                                number: index + 1
                                title: modelData.title
                                icon: modelData.icon
                                count: modelData.count
                                selected: index === win.sectionIndex
                                onClicked: win.selectSection(index)
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.leftMargin: 10
                            Layout.rightMargin: 10
                            height: 1
                            color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.18)
                        }

                        RowLayout {
                            Layout.leftMargin: 10
                            Layout.rightMargin: 10
                            spacing: 7

                            Rectangle {
                                width: 5
                                height: 5
                                radius: 2
                                color: theme.green
                                SequentialAnimation on opacity {
                                    loops: Animation.Infinite
                                    NumberAnimation { from: 0.35; to: 1.0; duration: 900 }
                                    NumberAnimation { from: 1.0; to: 0.35; duration: 900 }
                                }
                            }

                            Text {
                                text: qsTr("LIVE LINK")
                                color: theme.softForeground
                                font.family: win.mono
                                font.pixelSize: 8
                                font.letterSpacing: 1.4
                            }

                            Item { Layout.fillWidth: true }

                            Text {
                                text: "v1.0"
                                color: theme.faintForeground
                                font.family: win.mono
                                font.pixelSize: 8
                            }
                        }

                        HudButton {
                            Layout.fillWidth: true
                            Layout.leftMargin: 8
                            Layout.rightMargin: 8
                            text: qsTr("?  KEY MAP")
                            compact: true
                            onClicked: helpPopup.open()
                        }
                    }
                }

                // Main pane
                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 0

                        Item {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 108

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 28
                                anchors.rightMargin: 28
                                spacing: 18

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 3

                                    RowLayout {
                                        spacing: 8
                                        Rectangle {
                                            width: 14
                                            height: 2
                                            color: theme.accent
                                        }
                                        Text {
                                            text: win.searchText.trim() !== ""
                                                ? qsTr("QUERY / %1").replace("%1", win.searchText.toUpperCase())
                                                : qsTr("SECTOR %1").replace("%1", win.pad2(win.sectionIndex + 1))
                                            color: theme.accent
                                            font.family: win.mono
                                            font.pixelSize: 8
                                            font.letterSpacing: 2.0
                                            elide: Text.ElideRight
                                        }
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: win.searchText.trim() !== ""
                                            ? qsTr("SEARCH RESULTS")
                                            : (win.currentSection ? win.currentSection.title : qsTr("INITIALIZING"))
                                        color: theme.brightForeground
                                        font.family: win.mono
                                        font.pixelSize: 25
                                        font.letterSpacing: 3.0
                                        font.capitalization: Font.AllUppercase
                                        elide: Text.ElideRight
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: win.searchText.trim() !== ""
                                            ? qsTr("Every matching control across all sectors.")
                                            : (win.currentSection ? win.currentSection.subtitle : qsTr("Establishing a link with Omarchy."))
                                        color: theme.softForeground
                                        font.family: win.mono
                                        font.pixelSize: 10
                                        wrapMode: Text.WordWrap
                                        maximumLineCount: 2
                                        elide: Text.ElideRight
                                    }
                                }

                                ColumnLayout {
                                    Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                                    spacing: 5

                                    Text {
                                        text: win.searchText.trim() !== ""
                                            ? qsTr("%n matches", "", win.flatModel.length - win.sectionResults())
                                            : qsTr("%n controls", "", win.currentSection ? win.currentSection.count : 0)
                                        color: theme.accent
                                        font.family: win.mono
                                        font.pixelSize: 8
                                        font.letterSpacing: 1.6
                                        font.capitalization: Font.AllUppercase
                                        horizontalAlignment: Text.AlignRight
                                    }

                                    Text {
                                        text: backend.busy || backend.loading ? qsTr("SYNCING") : qsTr("SYNCED")
                                        color: backend.busy || backend.loading ? theme.yellow : theme.green
                                        font.family: win.mono
                                        font.pixelSize: 8
                                        font.letterSpacing: 1.2
                                        horizontalAlignment: Text.AlignRight
                                    }

                                    Rectangle {
                                        Layout.alignment: Qt.AlignRight
                                        width: 34
                                        height: 2
                                        color: backend.busy || backend.loading
                                            ? Qt.rgba(theme.yellow.r, theme.yellow.g, theme.yellow.b, 0.6)
                                            : Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.5)
                                    }
                                }
                            }

                            Rectangle {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                height: 1
                                color: Qt.rgba(theme.muted.r, theme.muted.g, theme.muted.b, 0.16)
                            }
                        }

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            ListView {
                                id: list
                                anchors.fill: parent
                                clip: true
                                spacing: 0
                                model: win.flatModel
                                boundsBehavior: Flickable.StopAtBounds
                                cacheBuffer: 900

                                ScrollBar.vertical: ScrollBar {
                                    policy: ScrollBar.AsNeeded
                                    contentItem: Rectangle {
                                        implicitWidth: 3
                                        color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.45)
                                    }
                                    background: Rectangle { color: "transparent" }
                                }

                                delegate: Item {
                                    id: entryDelegate
                                    width: ListView.view.width
                                    height: entryDelegate.entryData && entryData.kind === "item"
                                        ? rowItem.implicitHeight
                                        : groupHeader.implicitHeight

                                    readonly property var entryData: win.flatModel[index] || null
                                    readonly property var itemData: entryData && entryData.item
                                        ? entryData.item : null


                                    HudGroupHeader {
                                        id: groupHeader
                                        width: parent.width
                                        visible: entryData.kind !== "item"
                                        entry: entryDelegate.entryData
                                    }

                                    SettingRow {
                                        id: rowItem
                                        width: parent.width
                                        visible: entryDelegate.entryData && entryData.kind === "item"
                                        entry: entryDelegate.entryData
                                        selected: index === win.selectedRow
                                        choiceOpen: entryDelegate.itemData !== null
                                            && win.openChoiceId === entryDelegate.itemData.id

                                        onSelectedRequested: win.selectRow(index)
                                        onActivateRequested: {
                                            win.selectRow(index)
                                            win.activateSelected()
                                        }
                                        onValueChanged: function(value) {
                                            win.setItemValue(entryDelegate.itemData, value)
                                        }
                                        onChoiceOpenRequested: win.openChoice(entryDelegate.itemData)
                                        onChoiceDismissed: {
                                            if (win.openChoiceId === entryDelegate.itemData.id) {
                                                win.openChoiceId = ""
                                                keyRoot.forceActiveFocus()
                                            }
                                        }
                                    }
                                }
                            }

                            // Initial uplink.
                            ColumnLayout {
                                anchors.centerIn: parent
                                spacing: 12
                                visible: (!win.sectionsData || win.sectionsData.length === 0)
                                    && backend.loading

                                Row {
                                    Layout.alignment: Qt.AlignHCenter
                                    spacing: 6
                                    Repeater {
                                        model: 5
                                        delegate: Rectangle {
                                            width: 5
                                            height: 22
                                            color: theme.accent
                                            opacity: 0.3
                                            SequentialAnimation on opacity {
                                                loops: Animation.Infinite
                                                PauseAnimation { duration: index * 110 }
                                                NumberAnimation { from: 0.2; to: 1.0; duration: 460 }
                                                NumberAnimation { from: 1.0; to: 0.2; duration: 460 }
                                            }
                                        }
                                    }
                                }

                                Text {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: qsTr("ESTABLISHING UPLINK")
                                    color: theme.accent
                                    font.family: win.mono
                                    font.pixelSize: 11
                                    font.letterSpacing: 2.4
                                }
                                Text {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: qsTr("READING THE MACHINE STATE")
                                    color: theme.faintForeground
                                    font.family: win.mono
                                    font.pixelSize: 8
                                    font.letterSpacing: 1.4
                                }
                            }

                            // No matches.
                            ColumnLayout {
                                anchors.centerIn: parent
                                spacing: 10
                                visible: win.searchText.trim() !== "" && win.flatModel.length === 0
                                    && !backend.loading

                                Text {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: "∅"
                                    color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.55)
                                    font.family: win.mono
                                    font.pixelSize: 38
                                }
                                Text {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: qsTr("NO MATCHING CONTROLS")
                                    color: theme.softForeground
                                    font.family: win.mono
                                    font.pixelSize: 10
                                    font.letterSpacing: 1.8
                                }
                            }

                            // Nothing came back at all.
                            ColumnLayout {
                                anchors.centerIn: parent
                                spacing: 10
                                visible: (!win.sectionsData || win.sectionsData.length === 0)
                                    && !backend.loading

                                Text {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: qsTr("NO LINK")
                                    color: theme.red
                                    font.family: win.mono
                                    font.pixelSize: 16
                                    font.letterSpacing: 3.0
                                }
                                Text {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: qsTr("Omarchy's settings commands did not answer. Check that the CLI is installed.")
                                    color: theme.softForeground
                                    font.family: win.mono
                                    font.pixelSize: 9
                                    wrapMode: Text.WordWrap
                                    horizontalAlignment: Text.AlignHCenter
                                }
                                HudButton {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: qsTr("Retry")
                                    compact: true
                                    onClicked: backend.refresh()
                                }
                            }
                        }
                    }
                }
            }

            // ------------------------------------------------------------ footer
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 34
                color: Qt.rgba(0.012, 0.018, 0.032, 0.82)

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 1
                    color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 22
                    anchors.rightMargin: 22
                    spacing: 12

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("↑↓ MOVE   ·   ←→ ADJUST   ·   ENTER APPLY   ·   TAB SECTOR   ·   / SEARCH   ·   ? HELP")
                        color: theme.softForeground
                        font.family: win.mono
                        font.pixelSize: 8
                        font.letterSpacing: 0.7
                        elide: Text.ElideRight
                    }

                    RowLayout {
                        spacing: 6
                        Rectangle {
                            width: 4
                            height: 4
                            radius: 2
                            color: backend.busy || backend.loading ? theme.yellow : theme.green
                        }
                        Text {
                            text: backend.busy || backend.loading ? qsTr("SYNCING") : qsTr("LIVE")
                            color: backend.busy || backend.loading ? theme.yellow : theme.green
                            font.family: win.mono
                            font.pixelSize: 8
                            font.letterSpacing: 1.0
                        }
                    }

                    Text {
                        text: qsTr("REF %1").replace("%1", backend.refreshedAt || "--:--:--")
                        color: theme.faintForeground
                        font.family: win.mono
                        font.pixelSize: 8
                        font.letterSpacing: 0.8
                    }
                }
            }
        }
    }

    function sectionResults() {
        var sections = 0
        for (var i = 0; i < flatModel.length; ++i)
            if (flatModel[i].kind === "section")
                sections++
        return sections
    }

    // The toast floats above the footer, wide enough to read, short enough to
    // stay out of the controls.
    Rectangle {
        id: toast
        visible: win.toastVisible
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 50
        width: Math.min(780, toastLabel.implicitWidth + 44)
        height: 38
        color: "#060a14"
        border.width: 1
        border.color: win.toastError
            ? Qt.rgba(theme.red.r, theme.red.g, theme.red.b, 0.75)
            : Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.65)
        radius: Math.min(theme.radius, 2)
        opacity: win.toastVisible ? 1 : 0
        z: 50

        Behavior on opacity { NumberAnimation { duration: 150 } }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            spacing: 9

            Text {
                text: win.toastError ? "!" : "✓"
                color: win.toastError ? theme.red : theme.green
                font.family: win.mono
                font.pixelSize: 12
            }

            Text {
                id: toastLabel
                Layout.fillWidth: true
                text: win.toastText
                color: win.toastError ? theme.red : theme.brightForeground
                font.family: win.mono
                font.pixelSize: 9
                elide: Text.ElideRight
            }
        }

        MouseArea {
            anchors.fill: parent
            onClicked: win.toastVisible = false
        }
    }

    HudHelp {
        id: helpPopup
        onClosed: keyRoot.forceActiveFocus()
    }

    HudKeys {
        id: keysPopup
        onDismissed: keyRoot.forceActiveFocus()
        onResetAllRequested: {
            win.pendingConfirmId = "keyboard.reset"
            win.pendingConfirmValue = null
            confirmPopup.ask({
                label: qsTr("Reset all shortcuts"),
                description: qsTr("Remove every Nexus shortcut override and custom shortcut."),
                note: qsTr("Omarchy's defaults return; bindings outside the Nexus block stay untouched."),
                danger: true
            })
        }
    }

    HudConfirm {
        id: confirmPopup
        onClosed: {
            win.pendingConfirmId = ""
            win.pendingConfirmValue = null
            if (keysPopup.opened)
                keysPopup.takeFocus()
            else
                keyRoot.forceActiveFocus()
        }
        onConfirmed: {
            if (win.pendingConfirmValue !== null) {
                backend.setValue(win.pendingConfirmId, win.pendingConfirmValue)
            } else if (win.pendingConfirmId !== "") {
                backend.activate(win.pendingConfirmId)
            }
            win.pendingConfirmId = ""
            win.pendingConfirmValue = null
            if (keysPopup.opened)
                keysPopup.takeFocus()
            else
                keyRoot.forceActiveFocus()
        }
    }

    HudWifi {
        id: wifiPopup
        onClosed: keyRoot.forceActiveFocus()
    }
}
