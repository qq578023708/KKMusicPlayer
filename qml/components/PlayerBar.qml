import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ToolBar {
    id: root
    height: 64

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 12

        Button {
            text: "上一首"
            onClicked: player.previous()
        }
        Button {
            text: player.playing ? "暂停" : "播放"
            onClicked: player.playing ? player.pause() : player.play()
        }
        Button {
            text: "下一首"
            onClicked: player.next()
        }

        Label {
            text: formatTime(player.position)
            font.pixelSize: 12
        }
        Slider {
            Layout.fillWidth: true
            from: 0
            to: Math.max(player.duration, 1)
            value: player.position
            onMoved: player.position = value
        }
        Label {
            text: formatTime(player.duration)
            font.pixelSize: 12
        }

        Label {
            text: "音量"
            font.pixelSize: 12
        }
        Slider {
            width: 90
            from: 0
            to: 1
            value: player.volume
            onMoved: player.volume = value
        }
    }

    function formatTime(ms) {
        if (ms <= 0)
            return "0:00"
        var total = Math.floor(ms / 1000)
        var minutes = Math.floor(total / 60)
        var seconds = total % 60
        return minutes + ":" + (seconds < 10 ? "0" : "") + seconds
    }
}
