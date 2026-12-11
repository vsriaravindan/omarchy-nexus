import QtQuick

// The room behind the interface: a near-black field, a perspective grid that
// falls away from a cyan horizon, and a slow telemetry sweep. Painted once per
// size/theme change, never per frame.
Item {
    id: root

    property color accent: theme.accent
    property color alert: theme.magenta
    property color base: theme.background
    property color ink: theme.brightForeground

    Canvas {
        id: canvas
        anchors.fill: parent

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            var w = width
            var h = height
            var horizon = h * 0.74

            var sky = ctx.createLinearGradient(0, 0, 0, h)
            sky.addColorStop(0, root.base)
            sky.addColorStop(0.55, Qt.darker(root.base, 0.72))
            sky.addColorStop(1, "#010206")
            ctx.fillStyle = sky
            ctx.fillRect(0, 0, w, h)

            // Horizon bloom.
            var glow = ctx.createRadialGradient(w * 0.5, horizon, 0, w * 0.5, horizon, w * 0.62)
            glow.addColorStop(0, Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.20))
            glow.addColorStop(0.35, Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.055))
            glow.addColorStop(1, "transparent")
            ctx.fillStyle = glow
            ctx.fillRect(0, 0, w, h)

            // Perspective floor: verticals converge on the vanishing point,
            // horizontals compress toward the horizon.
            ctx.lineWidth = 1
            ctx.strokeStyle = Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.10)
            for (var i = -16; i <= 16; ++i) {
                var bottomX = w * 0.5 + i * (w * 0.11)
                ctx.beginPath()
                ctx.moveTo(w * 0.5, horizon)
                ctx.lineTo(bottomX, h)
                ctx.stroke()
            }
            for (var row = 1; row <= 16; ++row) {
                var t = row / 16
                var y = horizon + Math.pow(t, 2.25) * (h - horizon)
                ctx.globalAlpha = 0.30 + t * 0.55
                ctx.beginPath()
                ctx.moveTo(0, y)
                ctx.lineTo(w, y)
                ctx.stroke()
            }
            ctx.globalAlpha = 1

            // Horizon and the magenta edge pulse.
            var line = ctx.createLinearGradient(0, 0, w, 0)
            line.addColorStop(0, "transparent")
            line.addColorStop(0.2, Qt.rgba(root.alert.r, root.alert.g, root.alert.b, 0.30))
            line.addColorStop(0.5, Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.75))
            line.addColorStop(0.8, Qt.rgba(root.alert.r, root.alert.g, root.alert.b, 0.30))
            line.addColorStop(1, "transparent")
            ctx.fillStyle = line
            ctx.fillRect(0, horizon - 1, w, 1.5)

            // Faint upper dot field.
            ctx.fillStyle = Qt.rgba(root.ink.r, root.ink.g, root.ink.b, 0.10)
            var step = 34
            for (var x = step; x < w; x += step) {
                for (var y = step; y < horizon - 40; y += step) {
                    ctx.beginPath()
                    ctx.arc(x, y, 0.8, 0, Math.PI * 2)
                    ctx.fill()
                }
            }
        }

        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()

        Connections {
            target: theme
            function onChanged() { canvas.requestPaint() }
        }
    }

    // Vignette.
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(0, 0, 0, 0.55) }
            GradientStop { position: 0.22; color: "transparent" }
            GradientStop { position: 0.78; color: "transparent" }
            GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.72) }
        }
    }

    // One slow sweep, low enough contrast to sit behind text.
    Rectangle {
        id: sweep
        width: parent.width
        height: 90
        y: -height
        opacity: 0.045
        gradient: Gradient {
            orientation: Gradient.Vertical
            GradientStop { position: 0.0; color: "transparent" }
            GradientStop { position: 0.5; color: root.accent }
            GradientStop { position: 1.0; color: "transparent" }
        }
        NumberAnimation on y {
            from: -sweep.height
            to: root.height
            duration: 9000
            loops: Animation.Infinite
            running: true
        }
    }
}
