import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Real leaderboard page. Boards and songs are returned by the plugin itself;
// the highest-priority loaded plugin with "chart" capability is used by default.
Rectangle {
    id: root
    color: win.bgContent

    ListModel { id: boardModel }
    ListModel { id: songModel }

    property string currentPluginId: ""
    property string sourceName: "音源插件"
    property string currentBoardId: ""
    property string currentBoardName: ""
    property bool loading: false

    Component.onCompleted: Qt.callLater(root.selectSource)

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 14

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Label {
                    text: "排行榜"
                    color: win.textPrimary
                    font.pixelSize: 22
                    font.bold: true
                }
                IconButton {
                    icon: "refresh-cw"
                    tooltipText: "刷新当前榜单"
                    iconSize: 16
                    onClicked: root.reloadBoards()
                }
                Item { Layout.fillWidth: true }
            }
            Label {
                Layout.fillWidth: true
                text: "各平台实时榜单 · 来自 " + root.sourceName
                color: win.textSecondary
                font.pixelSize: 12
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14

            // ---------- 榜单卡片 ----------
            Rectangle {
                Layout.preferredWidth: 300
                Layout.minimumWidth: 240
                Layout.fillHeight: true
                radius: 12
                color: win.bgPanel
                border.color: win.line
                border.width: 1
                clip: true

                GridView {
                    id: boardGrid
                    anchors.fill: parent
                    anchors.margins: 10
                    clip: true
                    cellWidth: (width - 10) / 2
                    cellHeight: (cellWidth - 14) * 0.72 + 48
                    model: boardModel
                    delegate: Item {
                        width: boardGrid.cellWidth - 14
                        height: boardGrid.cellHeight - 10

                        Rectangle {
                            id: boardCover
                            anchors.top: parent.top
                            anchors.left: parent.left
                            anchors.right: parent.right
                            height: (boardGrid.cellWidth - 14) * 0.72
                            radius: 8
                            color: win.accentSoft
                            clip: true
                            Image {
                                anchors.fill: parent
                                source: model.coverUrl
                                sourceSize.width: 320
                                sourceSize.height: 240
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true
                            }
                            Label {
                                anchors.centerIn: parent
                                text: model.name.charAt(0)
                                color: win.accent
                                opacity: model.coverUrl ? 0 : 0.55
                                font.pixelSize: 28
                                font.bold: true
                            }
                            Rectangle {
                                anchors.left: parent.left
                                anchors.bottom: parent.bottom
                                anchors.margins: 4
                                radius: 6
                                color: "#b0000000"
                                Label {
                                    anchors.centerIn: parent
                                    text: model.rank
                                    color: "white"
                                    font.pixelSize: 9
                                }
                            }
                        }
                        Label {
                            anchors.top: boardCover.bottom
                            anchors.topMargin: 5
                            anchors.left: parent.left
                            anchors.right: parent.right
                            text: model.name
                            color: win.textPrimary
                            font.pixelSize: 11
                            font.bold: model.id === root.currentBoardId
                            elide: Text.ElideRight
                            maximumLineCount: 1
                        }
                        Label {
                            anchors.top: boardCover.bottom
                            anchors.topMargin: 23
                            anchors.left: parent.left
                            anchors.right: parent.right
                            text: model.artist
                            color: win.textMuted
                            font.pixelSize: 9
                            elide: Text.ElideRight
                        }
                        Rectangle {
                            anchors.fill: parent
                            radius: 8
                            color: win.accentSoft
                            opacity: model.id === root.currentBoardId ? 0.35 : (boardMa.containsMouse ? 0.18 : 0)
                            Behavior on opacity { NumberAnimation { duration: 100 } }
                        }
                        MouseArea {
                            id: boardMa
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.openBoard(model.id, model.name)
                        }
                    }
                }
            }

            // ---------- 榜内歌曲 ----------
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 12
                color: win.bgPanel
                border.color: win.line
                border.width: 1
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: root.currentBoardName || "选择左侧榜单"
                            color: win.textPrimary
                            font.pixelSize: 16
                            font.bold: true
                        }
                        Item { Layout.fillWidth: true }
                        Label {
                            text: songModel.count + " 首"
                            color: win.textMuted
                            font.pixelSize: 11
                        }
                        SmallButton {
                            text: "播放全部"
                            visible: songModel.count > 0
                            onClicked: root.playAll()
                        }
                    }

                    ListView {
                        id: songList
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 2
                        model: songModel
                        delegate: Item {
                            width: ListView.view.width
                            height: 52
                            Rectangle {
                                anchors.fill: parent
                                radius: 7
                                color: songMa.containsMouse ? win.bgHover : "transparent"
                            }
                            Label {
                                anchors.left: parent.left
                                anchors.leftMargin: 10
                                anchors.verticalCenter: parent.verticalCenter
                                text: ("0" + (index + 1)).slice(-2)
                                color: index < 3 ? win.accent : win.textMuted
                                font.pixelSize: 12
                                font.bold: index < 3
                            }
                            Label {
                                anchors.left: parent.left
                                anchors.leftMargin: 42
                                anchors.right: parent.right
                                anchors.rightMargin: 220
                                anchors.verticalCenter: parent.verticalCenter
                                text: model.title
                                color: win.textPrimary
                                font.pixelSize: 12
                                elide: Text.ElideRight
                            }
                            Label {
                                anchors.right: parent.right
                                anchors.rightMargin: 112
                                width: 200
                                anchors.verticalCenter: parent.verticalCenter
                                text: model.artist + (model.album ? " · " + model.album : "")
                                color: win.textMuted
                                font.pixelSize: 11
                                elide: Text.ElideRight
                                horizontalAlignment: Text.AlignRight
                            }
                            MouseArea {
                                id: songMa
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: win.playOnlineTrack(model.title, model.artist,
                                                               model.album, model.id,
                                                               model.coverUrl, root.currentPluginId)
                            }
                            IconButton {
                                anchors.right: parent.right
                                anchors.rightMargin: 84
                                anchors.verticalCenter: parent.verticalCenter
                                icon: "heart"
                                active: favorites.revision >= 0 && favorites.contains(model.id, root.currentPluginId, "")
                                tooltipText: active ? "取消收藏" : "收藏"
                                iconSize: 14
                                width: 28
                                height: 28
                                z: 2
                                onClicked: win.toggleFavorite(model.title, model.artist, model.album,
                                                              model.id, model.coverUrl, root.currentPluginId, "")
                            }
                            IconButton {
                                anchors.right: parent.right
                                anchors.rightMargin: 46
                                anchors.verticalCenter: parent.verticalCenter
                                icon: "download"
                                tooltipText: "下载"
                                iconSize: 14
                                width: 28
                                height: 28
                                z: 2
                                onClicked: win.downloadTrack(model.title, model.artist, model.album,
                                                             model.id, model.coverUrl, root.currentPluginId, "")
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
                                                             model.id, model.coverUrl, root.currentPluginId, "")
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        visible: songModel.count === 0 && !root.loading
                        text: "暂无榜单歌曲，请确认插件已启用且网络可用"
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
            }
        }
    }

    // Pick the highest-priority plugin that actually returns boards, so the
    // page needs no source selector. The list itself comes from the plugin.
    function selectSource() {
        var details = pluginHost.pluginDetails()
        for (var i = 0; i < details.length; ++i) {
            var d = details[i]
            if (!d.loaded || !d.enabled || String(d.capabilities).indexOf("chart") < 0)
                continue
            var list = pluginHost.chart(d.id, "boards", 1)
            if (!list || list.length === 0)
                continue
            root.currentPluginId = d.id
            root.sourceName = d.name || d.id
            fillBoards(list)
            return
        }
        root.currentPluginId = ""
        root.sourceName = "音源插件"
        boardModel.clear()
        songModel.clear()
        win.showToast("没有返回榜单数据的插件")
    }

    function fillBoards(list) {
        boardModel.clear()
        for (var i = 0; i < list.length; ++i) {
            boardModel.append({
                id: list[i].id,
                name: list[i].title,
                artist: list[i].artist || "排行榜",
                coverUrl: list[i].coverUrl || "",
                rank: (i + 1)
            })
        }
        if (boardModel.count > 0) {
            boardGrid.currentIndex = 0
            root.openBoard(boardModel.get(0).id, boardModel.get(0).name)
        } else {
            songModel.clear()
        }
    }

    function reloadBoards() {
        if (!root.currentPluginId) {
            root.selectSource()
            return
        }
        root.loading = true
        var list = pluginHost.chart(root.currentPluginId, "boards", 1)
        if (!list || list.length === 0) {
            root.loading = false
            root.selectSource()
            return
        }
        fillBoards(list)
        root.loading = false
    }

    function openBoard(boardId, boardName) {
        root.currentBoardId = boardId
        root.currentBoardName = boardName
        root.loading = true
        var list = pluginHost.chart(root.currentPluginId, boardId, 1)
        songModel.clear()
        for (var i = 0; i < list.length; ++i) {
            songModel.append({
                id: list[i].id,
                title: list[i].title,
                artist: list[i].artist,
                album: list[i].album,
                coverUrl: list[i].coverUrl
            })
        }
        root.loading = false
    }

    function playAll() {
        if (songModel.count === 0) return
        player.resetPlaylist()
        for (var i = 0; i < songModel.count; ++i) {
            var s = songModel.get(i)
            player.playlist.addTrack(s.title, s.artist, "", s.album, s.id,
                                     s.coverUrl, root.currentPluginId)
        }
        player.currentIndex = 0
        player.play()
    }
}
