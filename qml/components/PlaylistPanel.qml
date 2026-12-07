import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// 当前播放队列面板：从播放条的列表按钮打开，任意页面均可查看
Item {
    id: root
    anchors.fill: parent
    visible: false
    z: 12

    // 遮罩
    Rectangle {
        anchors.fill: parent
        color: "#99000000"
        opacity: root.visible ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 180 } }
        MouseArea {
            anchors.fill: parent
            onClicked: root.close()
        }
    }

    Rectangle {
        id: panel
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: Math.min(420, parent.width * 0.42)
        color: win.bgPanel

        // 拦截面板内空白处的鼠标，避免穿透到下层主页面；
        // 内部按钮/列表行声明在其后，优先接收事件。
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            hoverEnabled: true
            onWheel: function(wheel) { wheel.accepted = true }
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 18
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: "播放列表"
                    color: win.textPrimary
                    font.pixelSize: 18
                    font.bold: true
                }
                Label {
                    text: player.playlist.count + " 首"
                    color: win.textMuted
                    font.pixelSize: 11
                }
                Item { Layout.fillWidth: true }
                SmallButton {
                    text: "清空"
                    visible: player.playlist.count > 0
                    onClicked: {
                        player.resetPlaylist()
                        win.showToast("播放列表已清空")
                    }
                }
                IconButton {
                    icon: "x"
                    tooltipText: "关闭"
                    iconSize: 16
                    onClicked: root.close()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: win.line
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 2
                model: player.playlist
                delegate: Item {
                    width: ListView.view.width
                    height: 48

                    Rectangle {
                        anchors.fill: parent
                        radius: 7
                        color: rowArea.containsMouse ? win.bgHover
                             : (player.currentIndex === index ? win.accentSoft : "transparent")
                    }
                    MouseArea {
                        id: rowArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            player.playIndex(index)
                            win.nowPlaying = false
                        }
                    }
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 14
                        anchors.rightMargin: 8
                        spacing: 10
                        Label {
                            Layout.preferredWidth: 30
                            text: ("0" + (index + 1)).slice(-2)
                            color: player.currentIndex === index ? win.accent : win.textMuted
                            font.pixelSize: 11
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Label {
                                Layout.fillWidth: true
                                text: model.title
                                color: player.currentIndex === index ? win.accent : win.textPrimary
                                font.pixelSize: 12
                                font.bold: player.currentIndex === index
                                elide: Text.ElideRight
                            }
                            Label {
                                Layout.fillWidth: true
                                text: model.artist + (model.album ? " · " + model.album : "")
                                color: win.textMuted
                                font.pixelSize: 10
                                elide: Text.ElideRight
                            }
                        }
                        // 悬停时显示队列操作；放在 MouseArea 之后绘制，点击不会触发播放。
                        RowLayout {
                            spacing: 0
                            visible: rowArea.containsMouse
                            IconButton {
                                icon: "chevron-down"
                                rotation: 180
                                tooltipText: "上移"
                                iconSize: 13
                                Layout.preferredWidth: 24
                                Layout.preferredHeight: 24
                                enabled: index > 0
                                opacity: enabled ? 1 : 0.25
                                onClicked: player.movePlaylistTrack(index, index - 1)
                            }
                            IconButton {
                                icon: "chevron-down"
                                tooltipText: "下移"
                                iconSize: 13
                                Layout.preferredWidth: 24
                                Layout.preferredHeight: 24
                                enabled: index < player.playlist.count - 1
                                opacity: enabled ? 1 : 0.25
                                onClicked: player.movePlaylistTrack(index, index + 1)
                            }
                            IconButton {
                                icon: "trash-2"
                                tooltipText: "从队列移除"
                                iconSize: 13
                                Layout.preferredWidth: 24
                                Layout.preferredHeight: 24
                                onClicked: player.removePlaylistTrack(index)
                            }
                        }
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                visible: player.playlist.count === 0
                text: "播放列表为空，去推荐或本地曲库添加歌曲吧"
                color: win.textMuted
                font.pixelSize: 12
                horizontalAlignment: Text.AlignHCenter
            }
        }
    }

    function open() {
        root.visible = true
        win.playlistPanelOpen = true
    }

    function close() {
        root.visible = false
        win.playlistPanelOpen = false
    }
}
