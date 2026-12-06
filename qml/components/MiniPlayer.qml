import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    height: 88
    color: win.bgContent

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 1
        color: win.line
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 12

        // 旋转唱片：外圈黑色胶盘纹路 + 中心圆形封面；点击进入歌词页
        Item {
            Layout.preferredWidth: 56
            Layout.preferredHeight: 56
            width: 56
            height: 56

            Rectangle {
                id: disc
                anchors.centerIn: parent
                width: 54
                height: 54
                radius: 27
                color: "#171a21"
                border.color: "#313743"
                border.width: 1

                RotationAnimation on rotation {
                    loops: Animation.Infinite
                    from: 0
                    to: 360
                    duration: 12000
                    running: player.playing
                }

                // 胶盘纹路（同心圆）
                Repeater {
                    model: [0.86, 0.74]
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

                // 中心圆形封面：Canvas 路径裁剪，抗锯齿平滑
                Item {
                    anchors.centerIn: parent
                    width: 34
                    height: 34

                    readonly property url coverSource: player.currentIndex >= 0
                        ? player.circularCoverUrl(player.playlist.coverUrlAt(player.currentIndex))
                        : ""

                    CircleImage {
                        anchors.fill: parent
                        imageSource: parent.coverSource
                        placeholder: "#242936"
                    }

                    Image {
                        anchors.centerIn: parent
                        width: 18
                        height: 18
                        source: "qrc:/icons/white/disc-3.svg"
                        sourceSize.width: 36
                        sourceSize.height: 36
                        visible: parent.coverSource === ""
                    }
                }

                // 唱片中心轴
                Rectangle {
                    anchors.centerIn: parent
                    width: 6
                    height: 6
                    radius: 3
                    color: "#0e1117"
                    border.color: "#3a414e"
                    border.width: 1
                    z: 2
                }
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: win.nowPlaying = true
            }
        }

        ColumnLayout {
            Layout.preferredWidth: 170
            spacing: 4
            Label {
                text: player.currentIndex >= 0 ? player.playlist.titleAt(player.currentIndex) : "KKMusicPlayer"
                color: win.textPrimary
                font.bold: true
                elide: Text.ElideRight
            }
            Label {
                text: player.currentIndex >= 0 ? player.playlist.artistAt(player.currentIndex) : "拖入本地音频文件即可播放"
                color: win.textMuted
                font.pixelSize: 11
                elide: Text.ElideRight
            }
        }

        RowLayout {
            spacing: 0
            visible: player.currentIndex >= 0
            IconButton {
                icon: "heart"
                active: favorites.revision >= 0 && player.currentIndex >= 0
                        && favorites.contains(player.playlist.trackIdAt(player.currentIndex),
                                              player.playlist.pluginIdAt(player.currentIndex),
                                              player.playlist.urlAt(player.currentIndex).toString())
                tooltipText: active ? "取消收藏" : "收藏"
                iconSize: 15
                width: 30
                height: 30
                onClicked: win.toggleFavoriteCurrent()
            }
            IconButton {
                icon: "download"
                tooltipText: "下载当前歌曲"
                iconSize: 15
                width: 30
                height: 30
                onClicked: win.downloadCurrent()
            }
        }

        Item { Layout.fillWidth: true }

        // 中间：进度条 + 时间 + 播放控制
        ColumnLayout {
            Layout.preferredWidth: 360
            Layout.minimumWidth: 260
            spacing: 2

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Label {
                    text: formatTime(player.position)
                    color: win.textMuted
                    font.pixelSize: 10
                }
                SeekBar {
                    Layout.fillWidth: true
                    value: player.position
                    maximum: player.duration > 0 ? player.duration : 1
                    onSeek: function(pos) { player.position = pos }
                }
                Label {
                    text: formatTime(player.duration)
                    color: win.textMuted
                    font.pixelSize: 10
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignHCenter
                spacing: 6
                IconButton {
                    icon: "skip-back"
                    tooltipText: "上一首"
                    iconSize: 18
                    onClicked: player.previous()
                }
                Rectangle {
                    width: 36
                    height: 36
                    radius: 18
                    color: win.accent
                    Image {
                        anchors.centerIn: parent
                        width: 17
                        height: 17
                        source: "qrc:/icons/white/" + (player.playing ? "pause" : "play") + ".svg"
                        sourceSize.width: 34
                        sourceSize.height: 34
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: player.playing ? player.pause() : player.play()
                    }
                }
                IconButton {
                    icon: "skip-forward"
                    tooltipText: "下一首"
                    iconSize: 18
                    onClicked: player.next()
                }
            }
        }

        Item { Layout.fillWidth: true }

        RowLayout {
            spacing: 3
            IconButton {
                icon: "audio-lines"
                tooltipText: "音效"
                iconSize: 16
                onClicked: win.showToast("音效设置演示中")
            }
            IconButton {
                icon: player.volume > 0.01 ? "volume-2" : "volume-x"
                tooltipText: "静音"
                iconSize: 16
                onClicked: player.volume = player.volume > 0.01 ? 0 : 0.7
            }
            Slider {
                width: 66
                from: 0
                to: 1
                value: player.volume
                onMoved: player.volume = value
            }
            Rectangle {
                width: 36
                height: 20
                radius: 4
                color: win.bgInput
                Label {
                    anchors.centerIn: parent
                    text: "标准"
                    color: win.textSecondary
                    font.pixelSize: 10
                }
            }
            IconButton {
                icon: "mic-2"
                tooltipText: "打开歌词页"
                iconSize: 16
                onClicked: win.nowPlaying = true
            }
            IconButton {
                icon: "list-music"
                tooltipText: "播放列表"
                iconSize: 16
                onClicked: win.openPlaylistPanel()
            }
        }
    }

    function formatTime(ms) {
        if (!ms || ms <= 0)
            return "00:00"
        var total = Math.floor(ms / 1000)
        var minutes = Math.floor(total / 60)
        var seconds = total % 60
        return (minutes < 10 ? "0" : "") + minutes + ":" + (seconds < 10 ? "0" : "") + seconds
    }
}
