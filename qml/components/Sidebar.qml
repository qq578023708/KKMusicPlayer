import QtQuick
import QtQuick.Controls
import QtQuick.Layouts


Rectangle {
    id: root
    width: 200
    color: win.bgSidebar

    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: win.line
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            height: 68
            color: "transparent"
            RowLayout {
                anchors.left: parent.left
                anchors.leftMargin: 18
                anchors.verticalCenter: parent.verticalCenter
                spacing: 10
                Rectangle {
                    width: 34
                    height: 34
                    radius: 10
                    color: win.accent
                    Image {
                        anchors.centerIn: parent
                        width: 19
                        height: 19
                        source: "qrc:/icons/white/music-2.svg"
                        sourceSize.width: 38
                        sourceSize.height: 38
                    }
                }
                Label {
                    text: "KKMusicPlayer"
                    color: win.textPrimary
                    font.pixelSize: 16
                    font.bold: true
                }
            }
        }

        ListModel {
            id: mainNav
            ListElement { uid: "nav.home"; iconName: "sparkles"; caption: "推荐"; pageId: "online" }
            ListElement { uid: "nav.rank"; iconName: "bar-chart-3"; caption: "排行"; pageId: "rank" }
            ListElement { uid: "nav.radio"; iconName: "radio"; caption: "电台"; pageId: "radio" }
        }

        Repeater {
            model: mainNav
            NavItem {
                iconName: model.iconName
                caption: model.caption
                selected: !win.nowPlaying && win.activeNav === model.uid
                onActivated: {
                    win.activeNav = model.uid
                    root.navigate(model.pageId, model.caption)
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            Layout.topMargin: 8
            Layout.bottomMargin: 8
            height: 1
            color: win.line
        }

        ListModel {
            id: myNav
            ListElement { uid: "nav.fav"; iconName: "heart"; caption: "我的收藏"; pageId: "favorites" }
            ListElement { uid: "nav.recent"; iconName: "history"; caption: "最近播放"; pageId: "recent" }
            ListElement { uid: "nav.library"; iconName: "hard-drive"; caption: "本地与下载"; pageId: "library" }
            ListElement { uid: "nav.more"; iconName: "chevron-down"; caption: "更多"; pageId: "more" }
        }

        Repeater {
            model: myNav
            NavItem {
                iconName: model.iconName
                caption: model.caption
                selected: !win.nowPlaying && win.activeNav === model.uid
                onActivated: {
                    win.activeNav = model.uid
                    root.navigate(model.pageId, model.caption)
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            Layout.topMargin: 8
            Layout.bottomMargin: 8
            height: 1
            color: win.line
        }

        Rectangle {
            Layout.fillWidth: true
            height: 34
            color: "transparent"
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 18
                spacing: 4
                Label {
                    text: "自建歌单"
                    color: win.textMuted
                    font.pixelSize: 11
                }
                Label {
                    text: "|"
                    color: win.lineStrong
                    font.pixelSize: 11
                }
                Label {
                    text: "收藏歌单"
                    color: win.textMuted
                    font.pixelSize: 11
                }
                Item { Layout.fillWidth: true }
                IconButton {
                    icon: "plus"
                    iconSize: 13
                    width: 22
                    height: 22
                    onClicked: win.showToast("歌单创建功能演示中")
                }
            }
        }

        ListModel {
            id: playlistNav
            ListElement { uid: "nav.playlist.default"; iconName: "list-music"; caption: "默认列表"; pageId: "home" }
            ListElement { uid: "nav.playlist.liked"; iconName: "heart"; caption: "我喜欢的音乐"; pageId: "fav" }
        }

        Repeater {
            model: playlistNav
            NavItem {
                iconName: model.iconName
                caption: model.caption
                selected: !win.nowPlaying && win.activeNav === model.uid
                onActivated: {
                    win.activeNav = model.uid
                    root.navigate(model.pageId, model.caption)
                }
            }
        }

        Item { Layout.fillHeight: true }
    }

    function navigate(pageId, caption) {
        if (pageId === "online" || pageId === "home" || pageId === "library"
                || pageId === "recent" || pageId === "favorites") {
            if (pageId === "online")
                win.clearSearch()
            win.page = pageId
            win.nowPlaying = false
        } else if (pageId === "rank") {
            win.nowPlaying = false
            win.loadRank()
        } else if (pageId === "radio") {
            win.page = "home"
            win.nowPlaying = false
            win.showToast("电台模块演示中")
        } else if (pageId === "playing") {
            win.nowPlaying = true
        } else {
            win.showToast(caption + " 模块演示中")
        }
    }
}
