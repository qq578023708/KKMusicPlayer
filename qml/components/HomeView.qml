import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    readonly property string pluginId: pluginModel.count > 0 ? pluginModel.pluginIdAt(0) : ""
    property int tabIndex: 0
    property int dailyRetryCount: 0

    ListModel {
        id: tabs
        ListElement { name: "推荐" }
        ListElement { name: "乐库" }
        ListElement { name: "歌单" }
        ListElement { name: "频道" }
        ListElement { name: "分类" }
        ListElement { name: "短剧" }
        ListElement { name: "视频" }
        ListElement { name: "AI帮唱" }
    }

    ListModel {
        id: features
        ListElement { title: "猜你喜欢"; subtitle: "根据你的听歌口味推荐"; icon: "heart"; c1: "#ff7a8f"; c2: "#ffa76e"; action: "playAll"; tag: "免费听" }
        ListElement { title: "每日推荐"; subtitle: "强推！一周收听破万"; icon: "music-2"; c1: "#ff9f5a"; c2: "#ffc978"; action: "new"; tag: "免费听" }
        ListElement { title: "排行榜"; subtitle: "热门之选，潮流必备"; icon: "bar-chart-3"; c1: "#a06bff"; c2: "#d18cff"; action: "hot"; tag: "" }
        ListElement { title: "歌单广场"; subtitle: "歌单潮流，一键触达"; icon: "list-music"; c1: "#4f8cff"; c2: "#8ab4ff"; action: "library"; tag: "" }
        ListElement { title: "歌手"; subtitle: "歌手精选，一键播放"; icon: "user-round"; c1: "#b07a5a"; c2: "#d8a783"; action: "pop"; tag: "" }
    }

    // 今日专属推荐：由音源插件返回的真实歌单，点击进入歌单详情页。
    ListModel { id: daily }

    readonly property var dailyGradients: [
        ["#f0a06b", "#8c5a3c"], ["#8aa6c9", "#2e3b52"],
        ["#4c5b63", "#1e272b"], ["#597b8a", "#293c46"],
        ["#d18aa8", "#6b3b56"], ["#c9a06b", "#6b4f2e"],
        ["#7b6bc9", "#342c6b"], ["#6ba98f", "#2c5b4a"]
    ]

    Component.onCompleted: Qt.callLater(root.reloadDaily)

    // 首次启动时插件/网络可能尚未准备好，空数据则短间隔重试几次，
    // 避免首页停留在空白或示例状态、需要手动点击才刷新。
    Timer {
        id: dailyRetryTimer
        interval: 700
        repeat: false
        onTriggered: root.reloadDaily()
    }

    Flickable {
        id: flick
        anchors.fill: parent
        anchors.margins: 22
        clip: true
        contentWidth: width
        contentHeight: contentColumn.height + 12
        flickableDirection: Flickable.VerticalFlick

        Column {
            id: contentColumn
            width: parent.width
            spacing: 18

            Row {
                width: parent.width
                height: 34
                spacing: 26
                Repeater {
                    model: tabs
                    Item {
                        width: label.implicitWidth
                        height: 34
                        Label {
                            id: label
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.top: parent.top
                            text: model.name
                            color: index === root.tabIndex ? win.accent : win.textSecondary
                            font.pixelSize: 14
                            font.bold: index === root.tabIndex
                        }
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            width: 18
                            height: 3
                            radius: 2
                            color: win.accent
                            visible: index === root.tabIndex
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                if (index === 0)
                                    root.tabIndex = 0
                                else
                                    win.showToast(model.name + " 频道演示中")
                            }
                        }
                    }
                }
            }

            Grid {
                id: featureGrid
                width: parent.width
                columns: 5
                spacing: 12
                property real cardWidth: (width - spacing * 4) / 5

                Repeater {
                    model: features
                    Rectangle {
                        width: featureGrid.cardWidth
                        height: 172
                        radius: 10
                        clip: true
                        gradient: Gradient {
                            orientation: Gradient.Vertical
                            GradientStop { position: 0.0; color: model.c1 }
                            GradientStop { position: 1.0; color: model.c2 }
                        }

                        Label {
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.leftMargin: 12
                            anchors.topMargin: 11
                            text: model.title
                            color: "#ffffff"
                            font.pixelSize: 16
                            font.bold: true
                        }
                        Label {
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.leftMargin: 12
                            anchors.topMargin: 36
                            text: model.subtitle
                            color: "#ffffff"
                            opacity: 0.82
                            font.pixelSize: 10
                        }
                        Rectangle {
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.rightMargin: 10
                            anchors.topMargin: 11
                            visible: model.tag !== ""
                            radius: 7
                            color: "#ffffff"
                            opacity: 0.22
                            width: 42
                            height: 17
                            Label {
                                anchors.centerIn: parent
                                text: model.tag
                                color: "#ffffff"
                                font.pixelSize: 9
                            }
                        }

                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 8
                            width: 86
                            height: 86
                            radius: 43
                            color: "#ffffff"
                            opacity: 0.14
                            Image {
                                anchors.centerIn: parent
                                width: 40
                                height: 40
                                source: "qrc:/icons/white/" + model.icon + ".svg"
                                sourceSize.width: 80
                                sourceSize.height: 80
                            }
                        }
                        Rectangle {
                            anchors.right: parent.right
                            anchors.top: parent.top
                            width: 90
                            height: 90
                            radius: 45
                            color: "#ffffff"
                            opacity: 0.05
                            anchors.rightMargin: -34
                            anchors.topMargin: 46
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.runAction(model.action)
                        }
                    }
                }
            }

            RowLayout {
                width: parent.width
                spacing: 10
                Label {
                    text: "今日专属推荐"
                    color: win.textPrimary
                    font.pixelSize: 18
                    font.bold: true
                }
                Item { Layout.fillWidth: true }
                IconButton {
                    icon: "refresh-cw"
                    tooltipText: "换一批"
                    iconSize: 14
                    onClicked: win.showToast("已换一批推荐")
                }
                Label {
                    text: "歌单广场 >"
                    color: win.textSecondary
                    font.pixelSize: 12
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: win.page = "library"
                    }
                }
            }

            Grid {
                id: dailyGrid
                width: parent.width
                columns: 4
                spacing: 14
                property real cellWidth: (width - spacing * 3) / 4

                Repeater {
                    model: daily
                    Item {
                        width: dailyGrid.cellWidth
                        height: 112 + 48

                        Rectangle {
                            id: dailyCover
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            height: 112
                            radius: 8
                            clip: true
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0.0; color: model.c1 }
                                GradientStop { position: 1.0; color: model.c2 }
                            }
                            Image {
                                anchors.fill: parent
                                source: model.coverUrl
                                sourceSize.width: 400
                                sourceSize.height: 300
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true
                            }
                            Image {
                                anchors.centerIn: parent
                                width: 46
                                height: 46
                                source: "qrc:/icons/white/disc-3.svg"
                                sourceSize.width: 92
                                sourceSize.height: 92
                                opacity: model.coverUrl ? 0 : 0.65
                            }
                            Rectangle {
                                anchors.left: parent.left
                                anchors.bottom: parent.bottom
                                anchors.leftMargin: 8
                                anchors.bottomMargin: 8
                                radius: 8
                                color: "#000000"
                                opacity: 0.35
                                width: countLabel.width + 14
                                height: 18
                                Label {
                                    id: countLabel
                                    anchors.centerIn: parent
                                    text: model.count
                                    color: "#ffffff"
                                    font.pixelSize: 9
                                }
                            }
                        }

                        Label {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.leftMargin: 4
                            anchors.rightMargin: 4
                            anchors.top: dailyCover.bottom
                            anchors.topMargin: 6
                            text: model.title
                            color: win.textPrimary
                            font.pixelSize: 12
                            font.bold: true
                            elide: Text.ElideRight
                            maximumLineCount: 1
                        }
                        Label {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.leftMargin: 4
                            anchors.rightMargin: 4
                            anchors.top: dailyCover.bottom
                            anchors.topMargin: 26
                            text: model.author ? "by " + model.author : "精选歌单"
                            color: win.textMuted
                            font.pixelSize: 10
                            elide: Text.ElideRight
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.openDaily(index)
                        }
                    }
                }
            }

            Label {
                width: parent.width
                visible: daily.count === 0
                text: "暂无推荐歌单，请确认音源插件已启用"
                color: win.textMuted
                font.pixelSize: 12
                horizontalAlignment: Text.AlignHCenter
            }

            RowLayout {
                width: parent.width
                spacing: 8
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
            }

            Repeater {
                model: player.playlist
                Item {
                    width: parent.width
                    height: 44

                    Rectangle {
                        anchors.fill: parent
                        radius: 8
                        color: rowMouse.containsMouse ? win.bgHover
                             : (player.currentIndex === index ? win.accentSoft : "transparent")
                    }
                    Label {
                        anchors.left: parent.left
                        anchors.leftMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        text: ("0" + (index + 1)).slice(-2)
                        color: win.textMuted
                        font.pixelSize: 11
                    }
                    Label {
                        anchors.left: parent.left
                        anchors.leftMargin: 42
                        anchors.verticalCenter: parent.verticalCenter
                        text: model.title
                        color: player.currentIndex === index ? win.accent : win.textPrimary
                        font.bold: player.currentIndex === index
                        elide: Text.ElideRight
                        width: Math.min(280, parent.width * 0.4)
                    }
                    Label {
                        anchors.left: parent.left
                        anchors.leftMargin: 42 + Math.min(280, parent.width * 0.4) + 12
                        anchors.verticalCenter: parent.verticalCenter
                        text: model.artist
                        color: win.textMuted
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        width: Math.min(180, parent.width * 0.25)
                    }
                    MouseArea {
                        id: rowMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: player.playIndex(index)
                    }
                }
            }
        }
    }

    function runAction(action) {
        if (action === "library") {
            win.clearSearch()
            win.page = "online"
            win.nowPlaying = false
            win.activeNav = "nav.home"
            return
        }
        if (action === "playAll") {
            root.playAll()
            return
        }
        if (action === "hot") {
            win.loadRank()
            return
        }
        root.loadChart(action)
    }

    function playAll() {
        if (player.playlist.count > 0) {
            player.playIndex(0)
            return
        }
        if (library.count > 0) {
            for (var i = 0; i < library.count; ++i) {
                var t = library.trackAt(i)
                if (t && t.url)
                    player.playlist.addTrack(t.title, t.artist, t.url, t.album)
            }
            player.playIndex(0)
            return
        }
        // 无本地歌曲时直接播放真实歌单曲目
        var sourcePlugin = pluginHost.bestPluginFor("playlistTracks")
        var list = pluginHost.chart(sourcePlugin, "hot", 1)
        if (list.length > 0) {
            player.resetPlaylist()
            for (var j = 0; j < list.length; ++j)
                player.playlist.addTrack(list[j].title, list[j].artist, "",
                                         list[j].album, list[j].id,
                                         list[j].coverUrl, sourcePlugin)
            player.playIndex(0)
            return
        }
        root.loadChart("hot")
    }

    function reloadDaily() {
        var pls = pluginHost.playlists("", "hot", 1)
        daily.clear()
        for (var i = 0; i < pls.length && i < dailyGradients.length; ++i) {
            var p = pls[i]
            daily.append({
                id: p.id,
                title: p.name,
                author: p.author,
                description: p.description,
                coverUrl: p.coverUrl,
                trackCount: p.trackCount,
                playCount: p.playCount,
                count: p.playCount > 0
                       ? (p.playCount / 10000).toFixed(1) + "万"
                       : ((p.trackCount || 0) + "首"),
                c1: dailyGradients[i][0],
                c2: dailyGradients[i][1]
            })
        }

        if (daily.count === 0 && root.dailyRetryCount < 5) {
            root.dailyRetryCount++
            dailyRetryTimer.restart()
        } else {
            root.dailyRetryCount = 0
        }
    }

    function openDaily(index) {
        if (index < 0 || index >= daily.count)
            return
        var p = daily.get(index)
        win.openPlaylist(p.id, p.title, p.coverUrl, p.author,
                         p.description, p.trackCount, p.playCount, "")
    }

    function loadChart(category) {
        var pls = pluginHost.playlists("", "hot", 1)
        if (pls.length === 0) {
            win.showToast("暂无可用歌单插件")
            return
        }
        var idx = 0
        if (category === "new") idx = 1
        else if (category === "pop") idx = 2
        else if (category === "rock") idx = 3
        if (idx >= pls.length) idx = 0
        var p = pls[idx]
        win.openPlaylist(p.id, p.name, p.coverUrl, p.author,
                         p.description, p.trackCount, p.playCount, "")
    }
}
