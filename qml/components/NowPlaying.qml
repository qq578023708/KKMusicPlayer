import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window


Rectangle {
    id: root
    // 频谱可视化方案：0=柱状（带峰值下坠），1=海浪粒子
    property int spectrumMode: 0

    // ===== 主题色（跟随全局浅色/暗色）=====
    readonly property color pageTop: win.dark ? "#181224" : "#eef2fb"
    readonly property color pageMid: win.dark ? "#0d1018" : "#f7f9fd"
    readonly property color pageBottom: win.dark ? "#080a0f" : "#ffffff"
    readonly property color panelColor: win.dark ? "#10141d" : "#ffffff"
    readonly property color panelBorder: win.dark ? "#1e2430" : win.lineStrong
    readonly property color dividerColor: win.dark ? "#394154" : win.lineStrong
    readonly property color trackColor: win.dark ? "#2b3342" : win.lineStrong
    readonly property color fillColor: win.dark ? "#9bd0ff" : win.accent
    readonly property color handleColor: win.dark ? "#ffffff" : win.accent
    readonly property color chipBg: win.dark ? "#1a2333" : win.accentSoft
    readonly property color chipBorder: win.dark ? "#2b3a52" : win.lineStrong
    readonly property color spectrumLow: win.dark ? "#4f8cff" : "#2f6bff"
    readonly property color spectrumHigh: win.dark ? "#9bd0ff" : "#6b9dff"
    readonly property color spectrumPeak: win.dark ? "#e8f4ff" : "#1e40af"

    color: pageBottom
    gradient: Gradient {
        GradientStop { position: 0.0; color: root.pageTop }
        GradientStop { position: 0.45; color: root.pageMid }
        GradientStop { position: 1.0; color: root.pageBottom }
    }

    // 拦截整页鼠标事件，避免点击穿透到下层主页面；
    // 内部按钮/拖动区声明在其后，会优先接收事件。
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        hoverEnabled: true
        onWheel: function(wheel) { wheel.accepted = true }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            height: 44
            PlayerIconButton {
                icon: "chevron-left"
                tooltipText: "返回"
                iconSize: 18
                onClicked: win.nowPlaying = false
            }
            Label {
                text: "正在播放"
                color: win.textPrimary
                font.pixelSize: 16
                font.bold: true
            }
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 34
                MouseArea {
                    anchors.fill: parent
                    onPressed: win.startSystemMove()
                    onDoubleClicked: {
                        if (win.visibility === Window.Maximized)
                            win.showNormal()
                        else
                            win.showMaximized()
                    }
                }
            }
            Label {
                text: pluginModel.count + " 个插件已加载"
                color: win.textSecondary
                font.pixelSize: 12
            }
            Rectangle {
                Layout.preferredWidth: 1
                Layout.preferredHeight: 18
                color: root.dividerColor
                Layout.leftMargin: 4
                Layout.rightMargin: 4
            }
            PlayerIconButton {
                icon: "minus"
                tooltipText: "最小化"
                iconSize: 15
                onClicked: win.showMinimized()
            }
            PlayerIconButton {
                icon: win.visibility === Window.Maximized ? "minimize-2" : "square"
                tooltipText: win.visibility === Window.Maximized ? "还原" : "最大化"
                iconSize: 13
                onClicked: {
                    if (win.visibility === Window.Maximized)
                        win.showNormal()
                    else
                        win.showMaximized()
                }
            }
            PlayerIconButton {
                icon: "x"
                tooltipText: "关闭"
                iconSize: 15
                onClicked: Qt.callLater(win.close)
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 28

            Item {
                Layout.preferredWidth: 400
                Layout.fillHeight: true

                Item {
                    id: discArea
                    anchors.centerIn: parent
                    width: Math.min(300, parent.height - 40)
                    height: width

                    // C++ 侧负责缓存/异步生成，完成后通过 coverChanged 刷新绑定
                    readonly property url coverSource: player.circularCover

                    Rectangle {
                        id: disc
                        anchors.fill: parent
                        radius: width / 2
                        color: "#171a21"
                        border.color: "#3a4252"
                        border.width: 2

                        RotationAnimation on rotation {
                            loops: Animation.Infinite
                            from: 0
                            to: 360
                            duration: 16000
                            running: player.playing
                        }

                        // 胶盘纹路
                        Repeater {
                            model: [0.92, 0.84, 0.76]
                            delegate: Rectangle {
                                anchors.centerIn: parent
                                width: disc.width * modelData
                                height: width
                                radius: width / 2
                                color: "transparent"
                                border.color: "#2c313b"
                                border.width: 1
                            }
                        }

                        // 中心圆形封面
                        CircleImage {
                            anchors.centerIn: parent
                            width: parent.width * 0.62
                            height: width
                            imageSource: discArea.coverSource
                            placeholder: "#121620"
                        }
                    }

                    Rectangle {
                        anchors.centerIn: parent
                        width: 46
                        height: 46
                        radius: 23
                        color: root.panelColor
                        Label {
                            anchors.centerIn: parent
                            text: "♪"
                            color: win.accent
                            font.pixelSize: 22
                        }
                    }
                }

                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    text: player.currentIndex >= 0 ? player.playlist.titleAt(player.currentIndex) : "未在播放"
                    color: win.textPrimary
                    font.pixelSize: 16
                    font.bold: true
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 18
                color: root.panelColor
                border.color: root.panelBorder
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 18
                    spacing: 6
                    Label {
                        text: "歌词"
                        color: win.textPrimary
                        font.pixelSize: 16
                        font.bold: true
                    }
                    LyricsView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 176
            radius: 16
            color: root.panelColor
            border.color: root.panelBorder
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 6

                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 66

                    Loader {
                        anchors.fill: parent
                        sourceComponent: root.spectrumMode === 0 ? barSpectrum : waveSpectrum
                    }

                    Component {
                        id: barSpectrum
                        SpectrumCanvas {
                            anchors.fill: parent
                            lowColor: root.spectrumLow
                            highColor: root.spectrumHigh
                            peakColor: root.spectrumPeak
                        }
                    }

                    Component {
                        id: waveSpectrum
                        WaveParticleCanvas {
                            anchors.fill: parent
                            lowColor: root.spectrumLow
                            highColor: root.spectrumHigh
                        }
                    }

                    // 右上角切换可视化方案
                    Rectangle {
                        anchors.top: parent.top
                        anchors.right: parent.right
                        anchors.margins: 2
                        width: 56
                        height: 20
                        radius: 10
                        color: root.chipBg
                        border.color: root.chipBorder
                        border.width: 1
                        Label {
                            anchors.centerIn: parent
                            text: root.spectrumMode === 0 ? "柱状" : "海浪"
                            color: root.fillColor
                            font.pixelSize: 10
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.spectrumMode = (root.spectrumMode + 1) % 2
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Label {
                        text: formatTime(player.position)
                        color: win.textMuted
                        font.pixelSize: 11
                    }
                    SeekBar {
                        Layout.fillWidth: true
                        value: player.position
                        maximum: player.duration > 0 ? player.duration : 1
                        fillColor: root.fillColor
                        trackColor: root.trackColor
                        handleColor: root.handleColor
                        barHeight: 5
                        onSeek: function(pos) { player.position = pos }
                    }
                    Label {
                        text: formatTime(player.duration)
                        color: win.textMuted
                        font.pixelSize: 11
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 18
                    PlayerIconButton {
                        icon: "skip-back"
                        tooltipText: "上一首"
                        iconSize: 20
                        onClicked: player.previous()
                    }
                    PlayerIconButton {
                        icon: player.playing ? "pause" : "play"
                        tooltipText: player.playing ? "暂停" : "播放"
                        accent: true
                        iconSize: 22
                        width: 44
                        height: 44
                        onClicked: player.playing ? player.pause() : player.play()
                    }
                    PlayerIconButton {
                        icon: "skip-forward"
                        tooltipText: "下一首"
                        iconSize: 20
                        onClicked: player.next()
                    }
                    Item {
                        width: 34
                        height: 34
                        PlayerIconButton {
                            anchors.centerIn: parent
                            icon: player.playMode === 3 ? "shuffle" : "repeat"
                            tooltipText: "播放模式：" + player.playModeName + "（点击切换）"
                            iconSize: 16
                            active: player.playMode !== 0
                            onClicked: player.cyclePlayMode()
                        }
                        Label {
                            visible: player.playMode === 2
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 1
                            text: "1"
                            color: win.accent
                            font.pixelSize: 9
                            font.bold: true
                        }
                    }
                    PlayerIconButton {
                        icon: player.volume > 0.01 ? "volume-2" : "volume-x"
                        tooltipText: "静音"
                        iconSize: 16
                        onClicked: player.volume = player.volume > 0.01 ? 0 : 0.7
                    }
                    Item {
                        width: 100
                        height: 16
                        Rectangle {
                            id: volTrack
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            height: 4
                            radius: 2
                            color: root.trackColor
                            Rectangle {
                                width: Math.max(0, Math.min(1, player.volume)) * parent.width
                                height: parent.height
                                radius: parent.radius
                                color: root.fillColor
                            }
                        }
                        Rectangle {
                            width: 10
                            height: 10
                            radius: 5
                            color: root.handleColor
                            anchors.verticalCenter: parent.verticalCenter
                            x: Math.max(0, Math.min(1, player.volume)) * (volTrack.width - width)
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            function apply(mouseX) {
                                var w = volTrack.width
                                if (w <= 0) return
                                player.volume = Math.max(0, Math.min(1, mouseX / w))
                            }
                            onPressed: { mouse.accepted = true; apply(mouse.x) }
                            onPositionChanged: if (pressed) apply(mouse.x)
                        }
                    }
                }
            }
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
