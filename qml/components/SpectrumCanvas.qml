import QtQuick

Canvas {
    id: root

    property color lowColor: "#ff5a7a"
    property color highColor: "#ffb36b"

    onPaint: {
        var ctx = getContext("2d")
        ctx.reset()
        ctx.clearRect(0, 0, width, height)

        var values = spectrum.levels
        if (!values || values.length === 0)
            return

        var count = values.length
        var barWidth = width / count
        var gap = barWidth > 3 ? 1.5 : 0.6
        for (var i = 0; i < count; ++i) {
            var level = Math.max(0.02, Math.min(1, values[i]))
            var barHeight = level * (height - 6)
            var gradient = ctx.createLinearGradient(0, height, 0, height - barHeight)
            gradient.addColorStop(0, root.lowColor)
            gradient.addColorStop(1, root.highColor)
            ctx.fillStyle = gradient
            ctx.fillRect(i * barWidth + gap / 2, height - barHeight,
                         Math.max(0.8, barWidth - gap), barHeight)
        }
    }

    Connections {
        target: spectrum
        function onLevelsChanged() {
            root.requestPaint()
        }
    }

    Timer {
        interval: 70
        running: true
        repeat: true
        onTriggered: {
            spectrum.decay()
            root.requestPaint()
        }
    }

    Component.onCompleted: root.requestPaint()
}
