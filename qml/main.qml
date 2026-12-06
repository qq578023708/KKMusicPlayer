import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import QtQuick.Effects
import "components"

ApplicationWindow {
    id: win
    title: "KKMusicPlayer"
    width: 1280
    height: 800
    minimumWidth: 1080
    minimumHeight: 680
    visible: true
    // FramelessWindowHint 默认会去掉 WS_MINIMIZEBOX/WS_MAXIMIZEBOX/WS_SYSMENU，
    // 导致点击任务栏图标无法最小化/还原；显式补回这些提示位即可恢复系统行为。
    flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowSystemMenuHint
           | Qt.WindowMinimizeButtonHint | Qt.WindowMaximizeButtonHint
    color: "transparent"

    // ===== 主题色板（浅色 / 暗色）=====
    readonly property bool dark: appSettings.theme === 1

    readonly property color accent: dark ? "#6b9dff" : "#2f6bff"
    readonly property color accentSoft: dark ? "#1e2c47" : "#eaf1ff"
    readonly property color bgWindow: dark ? "#0f1218" : "#ffffff"
    readonly property color bgSidebar: dark ? "#171b24" : "#f6f8fb"
    readonly property color bgContent: dark ? "#0f1218" : "#ffffff"
    readonly property color bgPanel: dark ? "#1a1f2a" : "#ffffff"
    readonly property color bgHover: dark ? "#252b38" : "#eef1f6"
    readonly property color bgSelected: dark ? "#1d2b44" : "#e9f1ff"
    readonly property color bgInput: dark ? "#202634" : "#f2f5fa"
    readonly property color textPrimary: dark ? "#e6e9f0" : "#202633"
    readonly property color textSecondary: dark ? "#9aa3b2" : "#6b7280"
    readonly property color textMuted: dark ? "#6f7889" : "#9aa1ae"
    readonly property color line: dark ? "#262c39" : "#e9edf3"
    readonly property color lineStrong: dark ? "#30374a" : "#e3e8f0"
    readonly property string iconBase: dark ? "white" : "dark"
    readonly property color accentWarm: "#ffb36b"

    // 当前导航项唯一标识（修复多 Repeater 焦点冲突）
    property string activeNav: "nav.home"

    property string page: "home"
    property bool nowPlaying: false
    property bool playlistPanelOpen: false
    property string onlineSearchText: ""

    // 歌单详情页上下文
    property string playlistId: ""
    property string playlistName: ""
    property string playlistCover: ""
    property string playlistAuthor: ""
    property string playlistDescription: ""
    property int playlistTrackCount: 0
    property real playlistPlayCount: 0
    property string playlistPluginId: ""
    property string previousPage: "online"
    property string previousNav: "nav.home"

    Component { id: homePage; HomeView {} }
    Component { id: onlinePage; OnlineView {} }
    Component { id: playlistDetailPage; PlaylistDetailView {} }
    Component { id: libraryPage; LocalLibraryView {} }
    Component { id: settingsPage; SettingsView {} }
    Component { id: rankPage; RankView {} }
    Component { id: recentPage; RecentView {} }
    Component { id: favoritesPage; FavoritesView {} }

    // 页面切换时同步侧栏焦点
    onPageChanged: {
        if (page === "library" && activeNav !== "nav.library")
            activeNav = "nav.library"
        else if (page === "recent" && activeNav !== "nav.recent")
            activeNav = "nav.recent"
        else if (page === "favorites" && activeNav !== "nav.fav")
            activeNav = "nav.fav"
        else if (page === "online" && activeNav !== "nav.home" && activeNav !== "nav.rank")
            activeNav = "nav.home"
        else if (page === "home" && activeNav.indexOf("nav.") !== 0)
            activeNav = "nav.home"
        if (page === "settings")
            nowPlaying = false
    }

    // 关闭行为：退出 或 最小化到托盘
    onClosing: function(close) {
        if (appSettings.closeAction === 1 && tray.isAvailable()) {
            close.accepted = false
            win.hide()
            win.showToast("已最小化到系统托盘")
        } else {
            close.accepted = true
        }
    }

    Connections {
        target: tray
        function onShowWindowRequested() {
            if (win.visible) {
                win.hide()
            } else {
                win.show()
                win.raise()
                win.requestActivate()
            }
        }
        function onQuitRequested() {
            Qt.callLater(Qt.quit)
        }
    }

    // 圆角遮罩源（不可见，仅用于裁切窗口内容）
    Rectangle {
        id: windowMask
        anchors.fill: parent
        radius: win.visibility === Window.Maximized ? 0 : 14
        color: "white"
        layer.enabled: true
        visible: false
    }

    Item {
        id: surface
        anchors.fill: parent
        layer.enabled: true
        layer.effect: MultiEffect {
            maskEnabled: true
            maskSource: windowMask
            maskThresholdMin: 0.5
            maskSpreadAtMin: 0.0
        }

        // 上下布局：上方内容 + 底部横向铺满的播放状态条
        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // 上方左右布局：侧栏直达窗口顶部
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                Sidebar {
                    Layout.fillHeight: true
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    color: win.bgContent

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 0

                        TitleBar {
                            Layout.fillWidth: true
                        }

                        Loader {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            sourceComponent: win.page === "library" ? libraryPage
                                           : (win.page === "settings" ? settingsPage
                                           : (win.page === "rank" ? rankPage
                                           : (win.page === "recent" ? recentPage
                                           : (win.page === "favorites" ? favoritesPage
                                           : (win.page === "online" ? onlinePage
                                           : (win.page === "playlistDetail" ? playlistDetailPage : homePage))))))
                        }
                    }
                }
            }

            MiniPlayer {
                Layout.fillWidth: true
            }
        }

        NowPlaying {
            anchors.fill: parent
            z: 10
            visible: win.nowPlaying
            opacity: win.nowPlaying ? 1 : 0
            Behavior on opacity {
                NumberAnimation { duration: 220 }
            }
        }

        PlaylistPanel {
            id: playlistPanel
            anchors.fill: parent
        }

        DropArea {
            anchors.fill: parent
            z: 5
            onDropped: function(drop) {
                if (!drop.hasUrls)
                    return
                var urls = []
                for (var i = 0; i < drop.urls.length; ++i) {
                    if (drop.urls[i].toString().indexOf("file:") === 0)
                        urls.push(drop.urls[i])
                }
                if (urls.length > 0) {
                    library.importFiles(urls)
                    drop.acceptProposedAction()
                }
            }
        }

        Rectangle {
            id: toast
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 110
            z: 30
            visible: false
            width: toastLabel.width + 32
            height: 38
            radius: 19
            color: win.dark ? "#e6e9f0" : "#202633"
            opacity: 0.95
            Label {
                id: toastLabel
                anchors.centerIn: parent
                color: win.dark ? "#202633" : "#ffffff"
                font.pixelSize: 12
            }
            Timer {
                id: toastTimer
                interval: 2200
                onTriggered: toast.visible = false
            }
        }
    }

    Connections {
        target: library
        function onNotification(message) {
            win.showToast(message)
        }
    }

    Connections {
        target: player
        function onErrorChanged(message) {
            win.showToast("播放失败：" + message)
        }
        function onDownloadFinished(path) {
            if (path)
                win.showToast("下载完成，已加入本地曲库")
        }
        function onDownloadFailed(message) {
            win.showToast("下载失败：" + message)
        }
    }

    signal clearSearchRequested()

    function clearSearch() {
        onlineSearchText = ""
        clearSearchRequested()
    }

    function toggleFavorite(title, artist, album, trackId, coverUrl, pluginId, url) {
        var was = favorites.contains(trackId, pluginId, url)
        favorites.toggle(title, artist, album, trackId, coverUrl, pluginId, url)
        showToast(was ? "已取消收藏" : "已加入我的收藏")
    }

    function addToPlaylist(title, artist, album, trackId, coverUrl, pluginId, url) {
        var localUrl = (url && url.indexOf("file://") === 0) ? url : ""
        player.playlist.addTrack(title, artist, localUrl, album, trackId,
                                 coverUrl, pluginId)
        showToast("已添加到播放列表")
    }

    function downloadTrack(title, artist, album, trackId, coverUrl, pluginId, url) {
        player.downloadTrack(title, artist, trackId, pluginId, url)
        showToast("开始下载：" + title)
    }

    function toggleFavoriteCurrent() {
        var i = player.currentIndex
        if (i < 0)
            return
        toggleFavorite(player.playlist.titleAt(i), player.playlist.artistAt(i),
                       player.playlist.albumAt(i), player.playlist.trackIdAt(i),
                       player.playlist.coverUrlAt(i), player.playlist.pluginIdAt(i),
                       player.playlist.urlAt(i).toString())
    }

    function downloadCurrent() {
        var i = player.currentIndex
        if (i < 0)
            return
        downloadTrack(player.playlist.titleAt(i), player.playlist.artistAt(i),
                      player.playlist.albumAt(i), player.playlist.trackIdAt(i),
                      player.playlist.coverUrlAt(i), player.playlist.pluginIdAt(i),
                      player.playlist.urlAt(i).toString())
    }

    function showToast(message) {
        toastLabel.text = message
        toast.visible = true
        toastTimer.restart()
    }

    function openPlaylistPanel() {
        win.nowPlaying = false
        playlistPanel.open()
    }

    function loadRank() {
        win.page = "rank"
        win.nowPlaying = false
    }

    function openPlaylist(playlistId, name, coverUrl, author, description,
                          trackCount, playCount, pluginId) {
        if (!playlistId) {
            win.showToast("歌单 ID 无效")
            return
        }
        if (win.page !== "playlistDetail") {
            win.previousPage = win.page
            win.previousNav = win.activeNav
        }
        win.playlistId = playlistId
        win.playlistName = name || "歌单详情"
        win.playlistCover = coverUrl || ""
        win.playlistAuthor = author || ""
        win.playlistDescription = description || ""
        win.playlistTrackCount = trackCount || 0
        win.playlistPlayCount = playCount || 0
        win.playlistPluginId = pluginId || pluginHost.bestPluginFor("playlistTracks")
        win.nowPlaying = false
        win.page = "playlistDetail"
    }

    function goBack() {
        if (win.page !== "playlistDetail") {
            win.showToast("已经是首页")
            return
        }
        var dest = win.previousPage || "online"
        win.page = dest
        win.activeNav = win.previousNav || "nav.home"
        win.nowPlaying = false
    }

    function playOnlineTrack(title, artist, album, trackId, coverUrl, pluginId) {
        player.resetPlaylist()
        player.playlist.addTrack(title, artist, "", album, trackId, coverUrl,
                                 pluginId || pluginHost.bestPluginFor("search"))
        player.currentIndex = 0
        player.play()
        // 不自动跳到歌词页；用户可通过播放条的话筒按钮手动打开
    }

    // 无边框窗口边缘缩放
    MouseArea {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 6
        z: 6
        cursorShape: Qt.SizeHorCursor
        onPressed: win.startSystemResize(Qt.LeftEdge)
    }
    MouseArea {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 6
        z: 6
        cursorShape: Qt.SizeHorCursor
        onPressed: win.startSystemResize(Qt.RightEdge)
    }
    MouseArea {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 5
        z: 6
        cursorShape: Qt.SizeVerCursor
        onPressed: win.startSystemResize(Qt.TopEdge)
    }
    MouseArea {
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: 6
        z: 6
        cursorShape: Qt.SizeVerCursor
        onPressed: win.startSystemResize(Qt.BottomEdge)
    }
    MouseArea {
        anchors.top: parent.top
        anchors.left: parent.left
        width: 12
        height: 12
        z: 7
        cursorShape: Qt.SizeFDiagCursor
        onPressed: win.startSystemResize(Qt.TopEdge | Qt.LeftEdge)
    }
    MouseArea {
        anchors.top: parent.top
        anchors.right: parent.right
        width: 12
        height: 12
        z: 7
        cursorShape: Qt.SizeBDiagCursor
        onPressed: win.startSystemResize(Qt.TopEdge | Qt.RightEdge)
    }
    MouseArea {
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        width: 12
        height: 12
        z: 7
        cursorShape: Qt.SizeBDiagCursor
        onPressed: win.startSystemResize(Qt.BottomEdge | Qt.LeftEdge)
    }
    MouseArea {
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        width: 12
        height: 12
        z: 7
        cursorShape: Qt.SizeFDiagCursor
        onPressed: win.startSystemResize(Qt.BottomEdge | Qt.RightEdge)
    }
}
