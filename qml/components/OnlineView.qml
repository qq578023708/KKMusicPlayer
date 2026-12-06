import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Online music page backed by a real-data plugin (酷我音源).
// Shows recommendation playlists grid; switches to search results when the
// top search box has text.
Rectangle {
    id: root
    color: win.bgContent

    ListModel { id: playlistModel }
    ListModel { id: searchModel }

    property bool searching: win.onlineSearchText.length > 0
    property bool loading: false
    property int reloadRetryCount: 0

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 0

        ColumnLayout {
            Layout.fillWidth: true
            Layout.bottomMargin: 18
            spacing: 2
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Label {
                    text: root.searching ? "搜索结果" : "推荐歌单"
                    color: win.textPrimary
                    font.pixelSize: 22
                    font.bold: true
                }
                IconButton {
                    icon: "refresh-cw"
                    tooltipText: "刷新"
                    iconSize: 16
                    onClicked: root.reload()
                }
                Item { Layout.fillWidth: true }
            }
            Label {
                Layout.fillWidth: true
                text: root.searching
                      ? ("“" + win.onlineSearchText + "” · 来自 " + (pluginHost.pluginName(pluginHost.bestPluginFor("search")) || "音源插件"))
                      : "由音源插件实时获取 · 点击歌单查看曲目"
                color: win.textSecondary
                font.pixelSize: 12
            }
        }

        // ---- Search results ----
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.searching
            clip: true
            spacing: 4
            model: searchModel
            delegate: Item {
                width: ListView.view.width
                height: 58
                Rectangle {
                    anchors.fill: parent
                    radius: 8
                    color: ma.containsMouse ? win.bgHover : "transparent"
                }
                Rectangle {
                    width: 40; height: 40; radius: 6
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    color: win.accentSoft
                    Label {
                        anchors.centerIn: parent
                        text: (index + 1)
                        color: win.accent
                        font.pixelSize: 13
                        font.bold: true
                    }
                }
                ColumnLayout {
                    anchors.left: parent.left
                    anchors.leftMargin: 52
                    anchors.right: parent.right
                    anchors.rightMargin: 118
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2
                    Label {
                        text: model.title
                        color: win.textPrimary
                        font.pixelSize: 13
                        elide: Text.ElideRight
                    }
                    Label {
                        text: model.artist + (model.album ? " · " + model.album : "")
                        color: win.textMuted
                        font.pixelSize: 11
                        elide: Text.ElideRight
                    }
                }
                MouseArea {
                    id: ma
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: win.playOnlineTrack(model.title, model.artist,
                                                   model.album, model.id,
                                                   model.coverUrl, model.pluginId)
                }

                IconButton {
                    anchors.right: parent.right
                    anchors.rightMargin: 84
                    anchors.verticalCenter: parent.verticalCenter
                    icon: "heart"
                    active: favorites.revision >= 0 && favorites.contains(model.id, model.pluginId, "")
                    tooltipText: active ? "取消收藏" : "收藏"
                    iconSize: 15
                    width: 30
                    height: 30
                    z: 2
                    onClicked: win.toggleFavorite(model.title, model.artist, model.album,
                                                  model.id, model.coverUrl, model.pluginId, "")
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
                                                 model.id, model.coverUrl, model.pluginId, "")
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
                                                 model.id, model.coverUrl, model.pluginId, "")
                }
            }
        }

        // ---- Playlist grid ----
        GridView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !root.searching
            clip: true
            property real cardWidth: Math.max(160, Math.floor(width / Math.max(2, Math.floor(width / 180)))) - 14
            cellWidth: cardWidth + 14
            cellHeight: cardWidth * 0.72 + 48 + 14
            model: playlistModel
            delegate: Item {
                width: GridView.view.cellWidth - 14
                height: GridView.view.cellHeight - 14

                Rectangle {
                    anchors.fill: parent
                    radius: 10
                    color: win.bgPanel
                    border.color: win.line
                    border.width: 1
                    opacity: playlistMa.containsMouse ? 0.85 : 1
                    Behavior on opacity { NumberAnimation { duration: 120 } }
                }

                Rectangle {
                    id: cover
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: parent.width * 0.72
                    radius: 9
                    color: win.accentSoft
                    clip: true
                    Image {
                        anchors.fill: parent
                        source: model.coverUrl
                        sourceSize.width: 400
                        sourceSize.height: 300
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                    }
                    Rectangle {
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        anchors.margins: 6
                        radius: 9
                        color: "#b0000000"
                        visible: model.playCount > 0
                        Label {
                            anchors.centerIn: parent
                            text: (model.playCount / 10000).toFixed(1) + "万"
                            color: "white"
                            font.pixelSize: 9
                        }
                    }
                }

                Label {
                    anchors.top: cover.bottom
                    anchors.topMargin: 7
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: 4
                    anchors.rightMargin: 4
                    text: model.name
                    color: win.textPrimary
                    font.pixelSize: 12
                    font.bold: true
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }
                Label {
                    anchors.top: cover.bottom
                    anchors.topMargin: 25
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: 4
                    anchors.rightMargin: 4
                    text: (model.author ? model.author + " · " : "") + model.trackCount + "首"
                    color: win.textMuted
                    font.pixelSize: 10
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }

                MouseArea {
                    id: playlistMa
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: win.openPlaylist(model.id, model.name,
                                                model.coverUrl, model.author,
                                                model.description, model.trackCount,
                                                model.playCount,
                                                pluginHost.bestPluginFor("playlistTracks"))
                }
            }
        }

        Label {
            Layout.fillWidth: true
            Layout.topMargin: 8
            visible: !root.searching && playlistModel.count === 0 && !root.loading
            text: "暂无歌单数据，请确认已启用酷我音源插件"
            color: win.textMuted
            font.pixelSize: 12
            horizontalAlignment: Text.AlignHCenter
        }
        BusyIndicator {
            Layout.alignment: Qt.AlignHCenter
            running: root.loading
            visible: root.loading
        }
    }

    Connections {
        target: win
        function onOnlineSearchTextChanged() {
            if (win.onlineSearchText.length > 0)
                root.doSearch(win.onlineSearchText)
            else
                root.reload()
        }
    }

    Component.onCompleted: root.reload()

    Timer {
        id: reloadRetryTimer
        interval: 700
        repeat: false
        onTriggered: root.reload()
    }

    function reload() {
        if (win.onlineSearchText.length > 0) {
            root.doSearch(win.onlineSearchText)
            return
        }
        root.loading = true
        var list = pluginHost.playlists("", "hot", 1)
        playlistModel.clear()
        for (var i = 0; i < list.length; ++i) {
            playlistModel.append({
                id: list[i].id,
                name: list[i].name,
                coverUrl: list[i].coverUrl,
                author: list[i].author,
                description: list[i].description,
                trackCount: list[i].trackCount,
                playCount: list[i].playCount
            })
        }
        root.loading = false

        if (playlistModel.count === 0 && root.reloadRetryCount < 5) {
            root.reloadRetryCount++
            reloadRetryTimer.restart()
        } else {
            root.reloadRetryCount = 0
        }
    }

    function doSearch(keyword) {
        root.loading = true
        var list = pluginHost.search("", keyword, 1)
        searchModel.clear()
        for (var i = 0; i < list.length; ++i) {
            searchModel.append({
                id: list[i].id,
                title: list[i].title,
                artist: list[i].artist,
                album: list[i].album,
                coverUrl: list[i].coverUrl,
                pluginId: pluginHost.bestPluginFor("search")
            })
        }
        root.loading = false
    }
}
