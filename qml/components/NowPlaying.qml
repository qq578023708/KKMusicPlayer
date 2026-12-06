import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window


Rectangle {
    id: root
    color: "#0a0c11"
    gradient: Gradient {
        GradientStop { position: 0.0; color: "#181224" }
        GradientStop { position: 0.45; color: "#0d1018" }
        GradientStop { position: 1.0; color: "#080a0f" }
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
                color: "#e9ecf2"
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
                color: "#8b94a8"
                font.pixelSize: 12
            }
            Rectangle {
                Layout.preferredWidth: 1
                Layout.preferredHeight: 18
                color: "#394154"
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

                    readonly property url coverSource: player.currentIndex >= 0
                        ? player.circularCoverUrl(player.playlist.coverUrlAt(player.currentIndex))
                        : ""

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
                        color: "#0d1018"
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
                    color: "#d8dce5"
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
                color: "#10141d"
                border.color: "#1e2430"
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 18
                    spacing: 6
                    Label {
                        text: "歌词"
                        color: "#f0f2f6"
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
            color: "#10141d"
            border.color: "#1e2430"
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 6

                SpectrumCanvas {
                    Layout.fillWidth: true
                    height: 66
                    lowColor: "#4f8cff"
                    highColor: "#9bd0ff"
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Label {
                        text: formatTime(player.position)
                        color: "#798193"
                        font.pixelSize: 11
                    }
                    SeekBar {
                        Layout.fillWidth: true
                        value: player.position
                        maximum: player.duration > 0 ? player.duration : 1
                        fillColor: "#9bd0ff"
                        trackColor: "#2b3342"
                        handleColor: "#ffffff"
                        barHeight: 5
                        onSeek: function(pos) { player.position = pos }
                    }
                    Label {
                        text: formatTime(player.duration)
                        color: "#798193"
                        font.pixelSize: 11
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 18
                    PlayerIconButton { icon: "shuffle"; tooltipText: "随机播放"; iconSize: 16 }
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
                    PlayerIconButton { icon: "repeat"; tooltipText: "循环播放"; iconSize: 16 }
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
                            color: "#2b3342"
                            Rectangle {
                                width: Math.max(0, Math.min(1, player.volume)) * parent.width
                                height: parent.height
                                radius: parent.radius
                                color: "#9bd0ff"
                            }
                        }
                        Rectangle {
                            width: 10
                            height: 10
                            radius: 5
                            color: "#ffffff"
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
