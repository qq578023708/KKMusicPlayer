import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// 歌单详情页：展示歌单元信息 + 完整曲目列表，并把曲目同步到播放列表。
Rectangle {
    id: root
    color: win.bgContent

    ListModel { id: trackModel }

    property bool loading: true
    property string errorMessage: ""
    // 仅当本歌单曲目被提交为播放队列时才高亮当前行，避免其它歌单在播时错位
    property string committedPlaylistId: ""
    property bool isCurrentPlaylist: committedPlaylistId === win.playlistId &&
                                     player.playlist.count === trackModel.count

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 22
        spacing: 14

        // ---- 顶部：返回 + 歌单信息 ----
        RowLayout {
            Layout.fillWidth: true
            spacing: 16

            IconButton {
                icon: "chevron-left"
                tooltipText: "返回"
                iconSize: 18
                onClicked: win.goBack()
            }

            Rectangle {
                Layout.preferredWidth: 132
                Layout.preferredHeight: 132
                Layout.maximumWidth: 132
                Layout.maximumHeight: 132
                radius: 10
                clip: true
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#7aa4ff" }
                    GradientStop { position: 1.0; color: "#4f6bd8" }
                }

                Image {
                    id: coverImage
                    anchors.fill: parent
                    source: win.playlistCover
                    sourceSize.width: 400
                    sourceSize.height: 400
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    visible: status === Image.Ready
                }
                Image {
                    anchors.centerIn: parent
                    width: 46
                    height: 46
                    source: "qrc:/icons/white/disc-3.svg"
                    sourceSize.width: 92
                    sourceSize.height: 92
                    opacity: coverImage.status === Image.Ready ? 0 : 0.7
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 6

                Label {
                    Layout.fillWidth: true
                    text: win.playlistName || "歌单详情"
                    color: win.textPrimary
                    font.pixelSize: 24
                    font.bold: true
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Label {
                        text: win.playlistAuthor ? "by " + win.playlistAuthor : "音源 Plugin"
                        color: win.textSecondary
                        font.pixelSize: 12
                    }
                    Label {
                        text: win.playlistTrackCount > 0
                              ? win.playlistTrackCount + " 首"
                              : (trackModel.count > 0 ? trackModel.count + " 首" : "")
                        color: win.textMuted
                        font.pixelSize: 12
                    }
                    Label {
                        text: win.playlistPlayCount > 0
                              ? (win.playlistPlayCount / 10000).toFixed(1) + " 万次播放"
                              : ""
                        color: win.textMuted
                        font.pixelSize: 12
                        visible: text !== ""
                    }
                }
                Label {
                    Layout.fillWidth: true
                    Layout.maximumHeight: 54
                    text: win.playlistDescription || "来自音源插件的在线歌单"
                    color: win.textMuted
                    font.pixelSize: 12
                    wrapMode: Text.WrapAnywhere
                    maximumLineCount: 3
                    elide: Text.ElideRight
                    visible: text !== ""
                }

                RowLayout {
                    Layout.topMargin: 4
                    spacing: 10

                    Rectangle {
                        Layout.preferredWidth: 132
                        Layout.preferredHeight: 34
                        Layout.maximumWidth: 132
                        Layout.maximumHeight: 34
                        radius: 17
                        color: win.accent
                        Label {
                            anchors.centerIn: parent
                            text: "▶  播放全部"
                            color: "white"
                            font.pixelSize: 12
                            font.bold: true
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            enabled: trackModel.count > 0
                            onClicked: {
                                root.commitToPlaylist(0)
                                win.showToast("正在播放歌单：" + win.playlistName)
                            }
                        }
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: win.line
        }

        // ---- 曲目表头 ----
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            spacing: 8
            Label {
                Layout.preferredWidth: 42
                text: "#"
                color: win.textMuted
                font.pixelSize: 11
            }
            Label {
                Layout.fillWidth: true
                text: "歌曲"
                color: win.textMuted
                font.pixelSize: 11
            }
            Label {
                Layout.preferredWidth: 180
                text: "歌手"
                color: win.textMuted
                font.pixelSize: 11
            }
            Label {
                Layout.preferredWidth: 200
                text: "专辑"
                color: win.textMuted
                font.pixelSize: 11
            }
        }

        // ---- 曲目列表 ----
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 2
            model: trackModel
            delegate: Item {
                width: ListView.view.width
                height: 46

                Rectangle {
                    anchors.fill: parent
                    radius: 7
                    color: area.containsMouse ? win.bgHover
                         : (root.isCurrentPlaylist && player.currentIndex === index ? win.accentSoft : "transparent")
                }
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 104
                    spacing: 8
                    Label {
                        Layout.preferredWidth: 42
                        text: ("0" + (index + 1)).slice(-2)
                        color: root.isCurrentPlaylist && player.currentIndex === index ? win.accent : win.textMuted
                        font.pixelSize: 11
                    }
                    Label {
                        Layout.fillWidth: true
                        text: model.title
                        color: root.isCurrentPlaylist && player.currentIndex === index ? win.accent : win.textPrimary
                        font.pixelSize: 13
                        font.bold: root.isCurrentPlaylist && player.currentIndex === index
                        elide: Text.ElideRight
                    }
                    Label {
                        Layout.preferredWidth: 150
                        text: model.artist
                        color: win.textSecondary
                        font.pixelSize: 11
                        elide: Text.ElideRight
                    }
                    Label {
                        Layout.preferredWidth: 140
                        text: model.album
                        color: win.textMuted
                        font.pixelSize: 11
                        elide: Text.ElideRight
                    }
                }
                MouseArea {
                    id: area
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        // 单曲点击只播放这一首，不把整张歌单提交为队列；
                        // 只有“播放全部”按钮才调用 commitToPlaylist(0)。
                        root.committedPlaylistId = ""
                        win.playOnlineTrack(model.title, model.artist, model.album,
                                             model.id, model.coverUrl,
                                             win.playlistPluginId)
                    }
                }
                IconButton {
                    anchors.right: parent.right
                    anchors.rightMargin: 80
                    anchors.verticalCenter: parent.verticalCenter
                    icon: "heart"
                    active: favorites.revision >= 0 && favorites.contains(model.id, win.playlistPluginId, "")
                    tooltipText: active ? "取消收藏" : "收藏"
                    iconSize: 14
                    width: 28
                    height: 28
                    z: 2
                    onClicked: win.toggleFavorite(model.title, model.artist, model.album,
                                                  model.id, model.coverUrl, win.playlistPluginId, "")
                }
                IconButton {
                    anchors.right: parent.right
                    anchors.rightMargin: 44
                    anchors.verticalCenter: parent.verticalCenter
                    icon: "download"
                    tooltipText: "下载"
                    iconSize: 14
                    width: 28
                    height: 28
                    z: 2
                    onClicked: win.downloadTrack(model.title, model.artist, model.album,
                                                 model.id, model.coverUrl, win.playlistPluginId, "")
                }
                IconButton {
                    anchors.right: parent.right
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    icon: "plus"
                    tooltipText: "添加到播放列表"
                    iconSize: 14
                    width: 28
                    height: 28
                    z: 2
                    onClicked: win.addToPlaylist(model.title, model.artist, model.album,
                                                 model.id, model.coverUrl, win.playlistPluginId, "")
                }
            }
        }

        BusyIndicator {
            Layout.alignment: Qt.AlignHCenter
            running: root.loading
            visible: root.loading
        }
        Label {
            Layout.fillWidth: true
            Layout.topMargin: 4
            text: root.errorMessage
            color: win.textMuted
            font.pixelSize: 12
            horizontalAlignment: Text.AlignHCenter
            visible: !root.loading && root.errorMessage !== ""
        }
    }

    Component.onCompleted: Qt.callLater(root.loadTracks)

    function loadTracks() {
        root.loading = true
        root.errorMessage = ""
        // 让 BusyIndicator 先绘制一帧，然后同步调用插件 HTTP 接口。
        var list = pluginHost.playlistTracks(win.playlistPluginId, win.playlistId)

        trackModel.clear()
        for (var i = 0; i < list.length; ++i) {
            var item = list[i]
            trackModel.append({
                id: item.id,
                title: item.title,
                artist: item.artist,
                album: item.album,
                coverUrl: item.coverUrl
            })
        }

        if (list.length === 0)
            root.errorMessage = "未能获取歌单曲目，请确认音源插件已启用且网络可用"
        root.loading = false
        // 仅加载展示列表，不触碰当前播放队列 —— 进入歌单页不应打断正在播放的歌曲
    }

    // 用户明确点击“播放全部”或某首曲目时，才把本歌单提交为播放队列
    function commitToPlaylist(startIndex) {
        if (trackModel.count === 0) {
            win.showToast("歌单暂无可播放曲目")
            return
        }
        player.resetPlaylist()
        for (var i = 0; i < trackModel.count; ++i) {
            var item = trackModel.get(i)
            player.playlist.addTrack(item.title, item.artist, "",
                                     item.album, item.id, item.coverUrl,
                                     win.playlistPluginId)
        }
        root.committedPlaylistId = win.playlistId
        player.playIndex(startIndex)
    }
}
