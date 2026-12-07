import QtQuick

// 海浪粒子可视化：三层正弦波 + 漂浮光点，振幅/闪烁由频谱能量驱动。
Canvas {
    id: root

    property color lowColor: "#4f8cff"
    property color highColor: "#9bd0ff"

    property real wavePhase: 0
    property var particles: []
    property real energy: 0       // 整体能量 0..1
    property real bassEnergy: 0   // 低频能量 0..1，驱动波浪振幅

    onPaint: {
        var ctx = getContext("2d")
        ctx.reset()
        ctx.clearRect(0, 0, width, height)

        var values = spectrum.levels
        if (!values || values.length === 0)
            return
        var count = values.length

        // 能量包络：整体能量 + 低频能量
        var sum = 0
        var bass = 0
        var bassCount = Math.max(1, Math.floor(count * 0.25))
        for (var i = 0; i < count; ++i) {
            sum += values[i]
            if (i < bassCount)
                bass += values[i]
        }
        root.energy = sum / count
        root.bassEnergy = bass / bassCount

        // 1) 海浪：三层正弦波叠加，越靠前越亮、振幅越大
        for (var layer = 2; layer >= 0; --layer) {
            var baseY = height * (0.50 + layer * 0.14)
            var amp = height * (0.05 + root.bassEnergy * 0.13) * (1 - layer * 0.18)
            var alpha = 0.08 + layer * 0.05
            ctx.beginPath()
            ctx.moveTo(0, height)
            for (var x = 0; x <= width; x += 3) {
                var t = x / width
                var y = baseY
                        + Math.sin(t * (5 + layer * 2.5) + root.wavePhase + layer * 1.6) * amp
                        + Math.sin(t * 13 - root.wavePhase * 1.4 + layer) * amp * 0.35
                ctx.lineTo(x, y)
            }
            ctx.lineTo(width, height)
            ctx.closePath()
            var wg = ctx.createLinearGradient(0, height * 0.4, 0, height)
            wg.addColorStop(0, rgba(root.highColor, alpha + 0.10))
            wg.addColorStop(1, rgba(root.lowColor, alpha))
            ctx.fillStyle = wg
            ctx.fill()
        }

        // 2) 漂浮粒子：随波浪起伏、随音乐能量闪烁
        var arr = root.particles
        for (var p = 0; p < arr.length; ++p) {
            var pt = arr[p]
            var px = pt.x * width
            var py = pt.y * height
                     + Math.sin(pt.x * 8 + root.wavePhase + pt.bob) * (1 + root.bassEnergy * 3)
            var twinkle = 0.6 + 0.4 * Math.sin(pt.bob)
            var a = pt.alpha * twinkle * (0.5 + root.energy * 0.8)
            if (a <= 0.01 || px < 0 || px > width || py < 0 || py > height)
                continue
            ctx.beginPath()
            ctx.arc(px, py, pt.size, 0, Math.PI * 2)
            ctx.fillStyle = rgba(pt.warm ? root.highColor : root.lowColor, a)
            ctx.fill()
        }
    }

    function rgba(c, a) {
        return "rgba(" + Math.round(c.r * 255) + "," + Math.round(c.g * 255) + ","
                + Math.round(c.b * 255) + "," + Math.max(0, Math.min(1, a)).toFixed(3) + ")"
    }

    function ensureParticles() {
        if (root.particles.length > 0)
            return
        var arr = []
        for (var i = 0; i < 52; ++i) {
            arr.push({
                         x: Math.random(),
                         y: 0.30 + Math.random() * 0.70,
                         speed: 0.0004 + Math.random() * 0.0011,
                         bob: Math.random() * 6.283,
                         bobSpeed: 0.02 + Math.random() * 0.045,
                         size: 0.5 + Math.random() * 1.6,
                         alpha: 0.20 + Math.random() * 0.55,
                         warm: Math.random() > 0.5
                     })
        }
        root.particles = arr
    }

    Connections {
        target: spectrum
        function onLevelsChanged() {
            root.requestPaint()
        }
    }

    // 频谱自然衰减，让停止播放后海浪慢慢平静
    Timer {
        interval: 70
        running: true
        repeat: true
        onTriggered: spectrum.decay()
    }

    // 海浪 / 粒子动画，约 60fps；不可见时自动停止以省资源
    Timer {
        interval: 16
        running: root.visible
        repeat: true
        onTriggered: {
            root.ensureParticles()
            root.wavePhase = (root.wavePhase + 0.035) % 10000
            var arr = root.particles
            for (var i = 0; i < arr.length; ++i) {
                var pt = arr[i]
                pt.x += pt.speed * (1 + root.energy)
                if (pt.x > 1.03)
                    pt.x = -0.03
                pt.bob += pt.bobSpeed
                if (pt.bob > 6.283)
                    pt.bob -= 6.283
            }
            root.requestPaint()
        }
    }

    Component.onCompleted: {
        root.ensureParticles()
        root.requestPaint()
    }
}
