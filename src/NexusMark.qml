import QtQuick

// The Nexus mark: a hexagonal frame around a hard-edged N, with a magenta
// telemetry node. Drawn rather than loaded so it always follows the accent.
Canvas {
    id: canvas

    property color accent: theme.accent
    property color alert: theme.magenta
    property color ink: theme.brightForeground

    implicitWidth: 40
    implicitHeight: 40

    onPaint: {
        var ctx = getContext("2d")
        ctx.reset()
        var w = width
        var h = height
        var cx = w / 2
        var cy = h / 2
        var r = Math.min(w, h) * 0.45

        ctx.lineWidth = Math.max(1, w * 0.035)
        ctx.strokeStyle = canvas.accent
        ctx.globalAlpha = 0.9
        ctx.beginPath()
        for (var i = 0; i < 6; ++i) {
            var angle = (-90 + i * 60) * Math.PI / 180
            var x = cx + Math.cos(angle) * r
            var y = cy + Math.sin(angle) * r
            if (i === 0)
                ctx.moveTo(x, y)
            else
                ctx.lineTo(x, y)
        }
        ctx.closePath()
        ctx.stroke()

        // Inner framing hexagon.
        ctx.globalAlpha = 0.22
        ctx.strokeStyle = canvas.accent
        ctx.beginPath()
        for (var j = 0; j < 6; ++j) {
            var innerAngle = (-90 + j * 60) * Math.PI / 180
            var ix = cx + Math.cos(innerAngle) * r * 0.72
            var iy = cy + Math.sin(innerAngle) * r * 0.72
            if (j === 0)
                ctx.moveTo(ix, iy)
            else
                ctx.lineTo(ix, iy)
        }
        ctx.closePath()
        ctx.stroke()

        // The N.
        var p = r * 0.34
        ctx.globalAlpha = 1
        ctx.strokeStyle = canvas.ink
        ctx.lineWidth = Math.max(1.5, w * 0.052)
        ctx.beginPath()
        ctx.moveTo(cx - p, cy + p * 1.15)
        ctx.lineTo(cx - p, cy - p * 1.15)
        ctx.lineTo(cx + p, cy + p * 1.15)
        ctx.lineTo(cx + p, cy - p * 1.15)
        ctx.stroke()

        ctx.fillStyle = canvas.alert
        ctx.beginPath()
        ctx.arc(cx + r * 0.7, cy - r * 0.62, Math.max(1.4, w * 0.035), 0, Math.PI * 2)
        ctx.fill()
    }

    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    Connections {
        target: theme
        function onChanged() { canvas.requestPaint() }
    }
}
