import QtQuick
import Quickshell
import Quickshell.Io
import Quickshell.Wayland
import qs.Commons

// Optional idle power action for Nexus. The native Omarchy idle service owns
// the screensaver and lock timers; this service only runs a power action
// (display off, suspend, hibernate, shutdown) after its own delay.
Item {
    id: root

    property var shell: null

    readonly property string home: Quickshell.env("HOME")
    readonly property string configDir: home + "/.config/nexus"
    readonly property string configPath: configDir + "/idle.json"
    readonly property string stayAwakePath: home + "/.local/state/omarchy/indicators/stay-awake"

    property string action: "nothing"
    property int seconds: 900
    property bool enabled: false
    property bool stayAwakeSeen: false
    property string lastEvent: "starting"

    readonly property bool active: enabled && action !== "nothing" && seconds > 0

    function log(message) {
        root.lastEvent = message
        console.log("nexus idle " + message)
    }

    function loadConfig(raw) {
        try {
            var data = JSON.parse(String(raw || "{}"))
            var nextAction = String(data.action || "nothing")
            if (["nothing", "off", "suspend", "hibernate", "shutdown"].indexOf(nextAction) < 0)
                nextAction = "nothing"
            root.action = nextAction
            root.seconds = Math.max(0, Number(data.seconds) || 900)
            root.enabled = data.enabled === true && root.action !== "nothing" && root.seconds > 0
            log("config " + root.action + " " + root.seconds + " enabled=" + root.enabled)
        } catch (error) {
            root.action = "nothing"
            root.seconds = 900
            root.enabled = false
            log("config-invalid")
        }
    }

    FileView {
        id: configFile
        path: root.configPath
        watchChanges: true
        printErrors: false
        onLoaded: root.loadConfig(text())
        onFileChanged: reload()
        onLoadFailed: function(error) {
            root.action = "nothing"
            root.enabled = false
            root.log("config-missing")
        }
    }

    // A first save creates the file; watching the directory keeps the service
    // live even when it started before Nexus ever wrote a config.
    FileView {
        id: configDirWatcher
        path: root.configDir
        watchChanges: true
        printErrors: false
        onFileChanged: configFile.reload()
    }

    IdleMonitor {
        id: idleMonitor
        enabled: root.active
        timeout: Math.max(1, root.seconds)
        respectInhibitors: true
        onIsIdleChanged: {
            root.log("idle=" + idleMonitor.isIdle)
            if (idleMonitor.isIdle)
                root.checkStayAwake()
            else if (root.action === "off")
                root.runCommand(["/usr/bin/omarchy", "system", "wake"], "wake")
        }
    }

    Process {
        id: stayAwakeCheck
        command: ["/usr/bin/test", "-f", root.stayAwakePath]
        onExited: function(exitCode) {
            root.stayAwakeSeen = exitCode === 0
            if (exitCode === 0)
                root.log("stay-awake-skip")
            else
                root.runAction()
        }
    }

    Process {
        id: actionProcess
        onExited: function(exitCode, exitStatus) {
            root.log("action-exit " + exitCode)
        }
    }

    function checkStayAwake() {
        if (!root.active || stayAwakeCheck.running)
            return
        stayAwakeCheck.running = true
    }

    function runAction() {
        if (!root.active)
            return
        if (root.action === "off")
            root.runCommand(["/usr/bin/omarchy", "brightness", "display", "off"], "display-off")
        else if (root.action === "suspend")
            root.runCommand(["/usr/bin/bash", "-lc",
                             "omarchy-system-sleep-lock && systemctl suspend"], "suspend")
        else if (root.action === "hibernate")
            root.runCommand(["/usr/bin/bash", "-lc",
                             "omarchy-system-sleep-lock && systemctl hibernate"], "hibernate")
        else if (root.action === "shutdown")
            root.runCommand(["/usr/bin/omarchy", "system", "shutdown"], "shutdown")
    }

    function runCommand(command, label) {
        if (actionProcess.running) {
            root.log("busy-skip " + label)
            return
        }
        root.log("run " + label)
        actionProcess.command = command
        actionProcess.running = true
    }

    Component.onCompleted: {
        log("service-ready")
        configFile.reload()
    }

    ShellIpc {
        target: "sri.nexus.idle"

        function status(): string {
            return JSON.stringify({
                action: root.action,
                seconds: root.seconds,
                enabled: root.enabled,
                active: root.active,
                idle: idleMonitor.isIdle,
                stayAwake: root.stayAwakeSeen,
                lastEvent: root.lastEvent
            })
        }
    }
}
