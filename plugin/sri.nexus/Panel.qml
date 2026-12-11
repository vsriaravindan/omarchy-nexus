import QtQuick
import qs.Commons as Commons
import qs.Ui

// The bar entry point for Nexus. Left-click raises the window (the app is
// single-instance, so repeated clicks never open a second copy); right-click
// opens the Omarchy menu, which is handy next to a settings button.
BarWidget {
    id: root
    moduleName: "sri.nexus"

    implicitWidth: button.implicitWidth
    implicitHeight: button.implicitHeight

    BarIconButton {
        id: button
        anchors.fill: parent
        bar: root.bar
        text: "\uf013"
        foreground: Commons.Color.accent
        tooltipText: qsTr("Nexus — Omarchy settings")

        onPressed: function(mouseButton) {
            if (!root.bar)
                return
            if (mouseButton === Qt.RightButton)
                root.bar.run("omarchy-shell shell toggle omarchy.menu '{\"menu\":\"root\"}'")
            else
                root.bar.run("nexus")
        }
    }
}
