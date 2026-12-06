import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// 最近播放：模型由 C++ 记录并持久化，点击可重新播放单曲或整表。
Rectangle {
    id: root
    color: win.bgContent

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 22
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            ColumnLayout {
                spacing: 2
                Label {
                    text: "最近播放"
                    color: win.textPrimary
                    font.pixelSize: 21
                    font.bold: true
                }
                Label {
                    text: recent.count + " 首 · 按最近播放时间排序"
                    color: win.textMuted
                    font.pixelSize: 11
                }
            }
            Item { Layout.fillWidth: true }
            SmallButton {
                text: "清空记录"
                visible: recent.count > 0
                onClicked: recent.clear()
            }
            Rectangle {
                width: 92
                height: 36
                radius: 8
                color: win.accent
                visible: recent.count > 0
                Label {
                    anchors.centerIn: parent
                    text: "播放全部"
                    color: "#ffffff"
                    font.pixelSize: 12
                    font.bold: true
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.playAll()
                }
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
            spacing: 3
            model: recent
            delegate: Item {
                width: ListView.view.width
                height: 56

                Rectangle {
                    anchors.fill: parent
                    radius: 8
                    color: area.containsMouse ? win.bgHover : "transparent"
                }

                Rectangle {
                    id: coverBox
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    width: 36
                    height: 36
                    radius: 7
                    color: win.accentSoft
                    clip: true
                    Image {
                        id: coverImage
                        anchors.fill: parent
                        source: model.coverUrl
                        sourceSize.width: 72
                        sourceSize.height: 72
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        visible: status === Image.Ready
                    }
                    Image {
                        anchors.centerIn: parent
                        width: 18
                        height: 18
                        source: "qrc:/icons/" + win.iconBase + "/music-2.svg"
                        sourceSize.width: 36
                        sourceSize.height: 36
                        opacity: coverImage.status === Image.Ready ? 0 : 0.8
                    }
                }

                ColumnLayout {
                    anchors.left: coverBox.right
                    anchors.leftMargin: 12
                    anchors.right: parent.right
                    anchors.rightMargin: 122
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2
                    Label {
                        Layout.fillWidth: true
                        text: model.title
                        color: win.textPrimary
                        font.pixelSize: 12
                        font.bold: true
                        elide: Text.ElideRight
                    }
                    Label {
                        Layout.fillWidth: true
                        text: (model.artist || "未知歌手") + (model.album ? " · " + model.album : "")
                        color: win.textMuted
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                }

                MouseArea {
                    id: area
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.playAt(index)
                }

                IconButton {
                    anchors.right: parent.right
                    anchors.rightMargin: 84
                    anchors.verticalCenter: parent.verticalCenter
                    icon: "heart"
                    active: favorites.revision >= 0 && favorites.contains(model.trackId, model.pluginId, model.url)
                    tooltipText: active ? "取消收藏" : "收藏"
                    iconSize: 15
                    width: 30
                    height: 30
                    z: 2
                    onClicked: win.toggleFavorite(model.title, model.artist, model.album,
                                                  model.trackId, model.coverUrl,
                                                  model.pluginId, model.url)
                }
                IconButton {
                    anchors.right: parent.right
                    anchors.rightMargin: 46
                    anchors.verticalCenter: parent.verticalCenter
                    icon: "download"
                    tooltipText: "下载"
                    iconSize: 15
                    width: 30
                    height: 30
                    z: 2
                    onClicked: win.downloadTrack(model.title, model.artist, model.album,
                                                 model.trackId, model.coverUrl,
                                                 model.pluginId, model.url)
                }
                IconButton {
                    anchors.right: parent.right
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    icon: "plus"
                    tooltipText: "添加到播放列表"
                    iconSize: 15
                    width: 30
                    height: 30
                    z: 2
                    onClicked: win.addToPlaylist(model.title, model.artist, model.album,
                                                 model.trackId, model.coverUrl,
                                                 model.pluginId, model.url)
                }
            }
        }

        Label {
            Layout.fillWidth: true
            visible: recent.count === 0
            text: "暂无最近播放，播放任意歌曲后会自动记录"
            color: win.textMuted
            font.pixelSize: 12
            horizontalAlignment: Text.AlignHCenter
        }
    }

    function playAt(index) {
        if (index < 0 || index >= recent.count)
            return
        var item = recent.get(index)
        if (item.trackId) {
            win.playOnlineTrack(item.title, item.artist, item.album,
                                item.trackId, item.coverUrl, item.pluginId)
        } else if (item.url) {
            player.resetPlaylist()
            player.addFileUrl(item.url)
            player.play()
        }
    }

    function playAll() {
        player.resetPlaylist()
        for (var i = 0; i < recent.count; ++i) {
            var item = recent.get(i)
            if (item.trackId) {
                player.playlist.addTrack(item.title, item.artist, "", item.album,
                                         item.trackId, item.coverUrl, item.pluginId)
            } else if (item.url) {
                player.addFileUrl(item.url)
            }
        }
        if (player.playlist.count > 0) {
            player.playIndex(0)
            player.play()
        }
    }
}
