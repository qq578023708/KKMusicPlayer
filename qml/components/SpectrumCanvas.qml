import QtQuick

Canvas {
    id: root

    property color lowColor: "#ff5a7a"
    property color highColor: "#ffb36b"
    // 柱顶峰值标记颜色（比柱体更亮，形成截图里那种脱离柱顶的小方块）
    property color peakColor: "#ffffff"
    // 峰值每帧下坠比例
    property real fallSpeed: 0.010
    // 每个频段保持的峰值高度
    property var peaks: []

    onPaint: {
        var ctx = getContext("2d")
        ctx.reset()
        ctx.clearRect(0, 0, width, height)

        var values = spectrum.levels
        if (!values || values.length === 0)
            return
        var count = values.length

        updatePeaks(values)

        var barWidth = width / count
        var gap = barWidth > 3 ? 1.5 : 0.6
        var barW = Math.max(0.8, barWidth - gap)
        var usable = height - 6

        for (var i = 0; i < count; ++i) {
            var level = Math.max(0.02, Math.min(1, values[i]))
            var barHeight = level * usable
            var x = i * barWidth + gap / 2

            // 柱体
            var gradient = ctx.createLinearGradient(0, height, 0, height - barHeight)
            gradient.addColorStop(0, rgba(root.lowColor, 0.92))
            gradient.addColorStop(1, rgba(root.highColor, 1.0))
            ctx.fillStyle = gradient
            ctx.fillRect(x, height - barHeight, barW, barHeight)

            // 峰值标记：音乐变弱时峰值缓慢下坠，方块暂时浮在柱顶上方
            var peak = root.peaks[i] || 0
            if (peak > 0.01) {
                var peakY = height - peak * usable - 2
                ctx.fillStyle = rgba(root.peakColor, 0.9)
                ctx.fillRect(x, Math.max(0, peakY), barW, 2)
            }
        }
    }

    function rgba(c, a) {
        return "rgba(" + Math.round(c.r * 255) + "," + Math.round(c.g * 255) + ","
                + Math.round(c.b * 255) + "," + Math.max(0, Math.min(1, a)).toFixed(3) + ")"
    }

    // 峰值瞬间跟随上升，随后按 fallSpeed 缓慢下坠，但不低于当前柱高
    function updatePeaks(values) {
        if (root.peaks.length !== values.length) {
            var fresh = []
            for (var k = 0; k < values.length; ++k)
                fresh.push(0)
            root.peaks = fresh
        }
        var p = root.peaks
        for (var i = 0; i < values.length; ++i) {
            var v = Math.max(0, Math.min(1, values[i]))
            if (v >= p[i])
                p[i] = v
            else
                p[i] = Math.max(v, p[i] - root.fallSpeed)
        }
    }

    Connections {
        target: spectrum
        function onLevelsChanged() {
            root.requestPaint()
        }
    }

    // 驱动频谱自然衰减 + 峰值下坠动画
    Timer {
        interval: 30
        running: true
        repeat: true
        onTriggered: {
            spectrum.decay()
            root.requestPaint()
        }
    }

    Component.onCompleted: root.requestPaint()
}
