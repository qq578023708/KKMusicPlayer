import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

Item {
    id: root

    property int tabIndex: 0   // 0 = 本地音乐, 1 = 下载管理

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
                    text: "本地与下载"
                    color: win.textPrimary
                    font.pixelSize: 21
                    font.bold: true
                }
                Label {
                    text: root.tabIndex === 0
                          ? (library.count + " 首歌曲" + (library.scanning ? " · 正在读取元数据…" : ""))
                          : (downloads.count + " 项下载 · " + downloads.activeCount + " 进行中 · " + downloads.finishedCount + " 已完成")
                    color: win.textMuted
                    font.pixelSize: 11
                }
            }

            Item { Layout.fillWidth: true }

            // ---- 本地音乐操作 ----
            IconButton {
                visible: root.tabIndex === 0
                icon: "folder-plus"
                tooltipText: "导入文件夹"
                iconSize: 19
                width: 38
                height: 38
                onClicked: folderDialog.open()
            }
            IconButton {
                visible: root.tabIndex === 0
                icon: "file-plus-2"
                tooltipText: "导入音频文件"
                iconSize: 19
                width: 38
                height: 38
                onClicked: fileDialog.open()
            }
            Rectangle {
                visible: root.tabIndex === 0
                width: 92
                height: 36
                radius: 8
                color: win.accent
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

            // ---- 下载管理操作 ----
            IconButton {
                visible: root.tabIndex === 1
                icon: "folder-open"
                tooltipText: "打开下载目录"
                iconSize: 19
                width: 38
                height: 38
                onClicked: downloads.openDownloadDir()
            }
            IconButton {
                visible: root.tabIndex === 1
                icon: "refresh-cw"
                tooltipText: "重试全部失败任务"
                iconSize: 18
                width: 38
                height: 38
                enabled: downloads.failedCount > 0
                onClicked: downloads.retryFailed()
            }
            Rectangle {
                visible: root.tabIndex === 1
                width: 92
                height: 36
                radius: 8
                color: win.bgHover
                Label {
                    anchors.centerIn: parent
                    text: "清空已完成"
                    color: win.textSecondary
                    font.pixelSize: 12
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: downloads.clearFinished()
                }
            }
        }

        // ---- 视图切换 ----
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Rectangle {
                Layout.preferredWidth: 132
                height: 32
                radius: 8
                color: root.tabIndex === 0 ? win.accent : win.bgInput
                Label {
                    anchors.centerIn: parent
                    text: "本地音乐  " + library.count
                    color: root.tabIndex === 0 ? "#ffffff" : win.textSecondary
                    font.pixelSize: 12
                    font.bold: root.tabIndex === 0
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.tabIndex = 0
                }
            }
            Rectangle {
                Layout.preferredWidth: 132
                height: 32
                radius: 8
                color: root.tabIndex === 1 ? win.accent : win.bgInput
                Label {
                    anchors.centerIn: parent
                    text: "下载管理  " + downloads.count
                    color: root.tabIndex === 1 ? "#ffffff" : win.textSecondary
                    font.pixelSize: 12
                    font.bold: root.tabIndex === 1
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.tabIndex = 1
                }
            }
            Item { Layout.fillWidth: true }
        }

        Rectangle {
            visible: root.tabIndex === 0
            Layout.fillWidth: true
            height: 34
            radius: 8
            color: win.bgInput
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 10
                Image {
                    width: 14
                    height: 14
                    source: "qrc:/icons/dark/search.svg"
                    sourceSize.width: 28
                    sourceSize.height: 28
                    opacity: 0.7
                }
                Label {
                    text: "在顶部搜索框输入关键词，可实时过滤曲库"
                    color: win.textMuted
                    font.pixelSize: 11
                }
                Item { Layout.fillWidth: true }
                Label {
                    text: library.searchText ? "当前搜索：" + library.searchText : ""
                    color: win.accent
                    font.pixelSize: 11
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: win.line
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.tabIndex

            // ---- 本地音乐列表 ----
            Item {
                ListView {
                    anchors.fill: parent
                    clip: true
                    model: library
                    spacing: 2

                    delegate: Item {
                        width: ListView.view.width
                        height: 56

                        MouseArea {
                            id: rowMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            onDoubleClicked: root.playRow(index)
                        }

                        Rectangle {
                            anchors.fill: parent
                            radius: 8
                            color: rowMouse.containsMouse ? win.bgHover : "transparent"
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.leftMargin: 4
                            anchors.verticalCenter: parent.verticalCenter
                            width: 38
                            height: 38
                            radius: 9
                            gradient: Gradient {
                                GradientStop { position: 0.0; color: "#7aa4ff" }
                                GradientStop { position: 1.0; color: "#5b6fd8" }
                            }
                            Image {
                                anchors.centerIn: parent
                                width: 18
                                height: 18
                                source: "qrc:/icons/white/music-2.svg"
                                sourceSize.width: 36
                                sourceSize.height: 36
                            }
                        }

                        ColumnLayout {
                            anchors.left: parent.left
                            anchors.leftMargin: 54
                            anchors.right: parent.right
                            anchors.rightMargin: 240
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 3
                            Label {
                                text: model.title
                                color: win.textPrimary
                                font.bold: true
                                elide: Text.ElideRight
                            }
                            Label {
                                text: (model.artist ? model.artist : "未知歌手") + (model.album ? " · " + model.album : "")
                                color: win.textMuted
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                        }

                        Label {
                            anchors.right: parent.right
                            anchors.rightMargin: 182
                            anchors.verticalCenter: parent.verticalCenter
                            text: root.formatTime(model.duration)
                            color: win.textSecondary
                            font.pixelSize: 11
                        }
                        Label {
                            anchors.right: parent.right
                            anchors.rightMargin: 132
                            anchors.verticalCenter: parent.verticalCenter
                            text: model.format
                            color: win.textMuted
                            font.pixelSize: 10
                        }
                        IconButton {
                            anchors.right: parent.right
                            anchors.rightMargin: 68
                            anchors.verticalCenter: parent.verticalCenter
                            icon: "plus"
                            tooltipText: "添加到播放列表"
                            iconSize: 14
                            width: 28
                            height: 28
                            z: 2
                            onClicked: win.addToPlaylist(model.title, model.artist, model.album,
                                                         "", "", "", model.url.toString())
                        }
                        IconButton {
                            anchors.right: parent.right
                            anchors.rightMargin: 36
                            anchors.verticalCenter: parent.verticalCenter
                            icon: "play"
                            iconSize: 15
                            width: 28
                            height: 28
                            z: 2
                            onClicked: root.playRow(index)
                        }
                        IconButton {
                            anchors.right: parent.right
                            anchors.rightMargin: 4
                            anchors.verticalCenter: parent.verticalCenter
                            icon: "trash-2"
                            iconSize: 14
                            idleOpacity: 0.5
                            width: 28
                            height: 28
                            z: 2
                            onClicked: library.removeAt(index)
                        }
                    }

                    Label {
                        anchors.centerIn: parent
                        visible: library.count === 0
                        text: library.searchText
                              ? "没有匹配的歌曲"
                              : "曲库还是空的，点击右上角图标导入本地音乐"
                        color: win.textMuted
                        font.pixelSize: 13
                    }
                }
            }

            // ---- 下载管理列表 ----
            Item {
                ListView {
                    anchors.fill: parent
                    clip: true
                    model: downloads
                    spacing: 2

                    delegate: Item {
                        width: ListView.view.width
                        height: 68

                        MouseArea {
                            id: dlMouse
                            anchors.fill: parent
                            hoverEnabled: true
                        }

                        Rectangle {
                            anchors.fill: parent
                            radius: 8
                            color: dlMouse.containsMouse ? win.bgHover : "transparent"
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.leftMargin: 4
                            anchors.verticalCenter: parent.verticalCenter
                            width: 38
                            height: 38
                            radius: 9
                            color: model.status === "finished" ? win.accentSoft : win.bgInput
                            Image {
                                anchors.centerIn: parent
                                width: 18
                                height: 18
                                source: "qrc:/icons/" + (model.status === "finished" ? "accent" : win.iconBase) + "/download.svg"
                                sourceSize.width: 36
                                sourceSize.height: 36
                                opacity: 0.85
                            }
                        }

                        ColumnLayout {
                            anchors.left: parent.left
                            anchors.leftMargin: 54
                            anchors.right: parent.right
                            anchors.rightMargin: 190
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 4

                            Label {
                                Layout.fillWidth: true
                                text: model.title
                                color: win.textPrimary
                                font.bold: true
                                font.pixelSize: 13
                                elide: Text.ElideRight
                            }
                            Label {
                                Layout.fillWidth: true
                                text: (model.artist ? model.artist + " · " : "") + model.created
                                color: win.textMuted
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Label {
                                    text: model.status === "downloading"
                                          ? "下载中 " + model.progress + "%"
                                          : (model.status === "queued" ? "正在解析地址…"
                                          : (model.status === "finished" ? "已完成"
                                          : "失败：" + (model.error || "未知错误")))
                                    color: model.status === "failed" ? "#e25656"
                                           : (model.status === "finished" ? win.accent : win.textSecondary)
                                    font.pixelSize: 10
                                    elide: Text.ElideRight
                                }
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.maximumWidth: 160
                                    Layout.preferredHeight: 4
                                    radius: 2
                                    color: win.bgInput
                                    visible: model.status === "downloading" || model.status === "queued"
                                    Rectangle {
                                        width: parent.width * model.progress / 100
                                        height: parent.height
                                        radius: 2
                                        color: win.accent
                                    }
                                }
                            }
                        }

                        Label {
                            anchors.right: parent.right
                            anchors.rightMargin: 176
                            anchors.verticalCenter: parent.verticalCenter
                            text: model.bytesTotal > 0
                                  ? root.formatBytes(model.bytesReceived) + " / " + root.formatBytes(model.bytesTotal)
                                  : ""
                            color: win.textMuted
                            font.pixelSize: 10
                        }

                        IconButton {
                            anchors.right: parent.right
                            anchors.rightMargin: 144
                            anchors.verticalCenter: parent.verticalCenter
                            visible: model.status === "downloading" || model.status === "queued"
                            icon: "x"
                            tooltipText: "取消下载"
                            iconSize: 14
                            width: 28
                            height: 28
                            z: 2
                            onClicked: downloads.cancel(index)
                        }
                        IconButton {
                            anchors.right: parent.right
                            anchors.rightMargin: 144
                            anchors.verticalCenter: parent.verticalCenter
                            visible: model.status === "failed"
                            icon: "refresh-cw"
                            tooltipText: "重试"
                            iconSize: 14
                            width: 28
                            height: 28
                            z: 2
                            onClicked: downloads.retry(index)
                        }
                        IconButton {
                            anchors.right: parent.right
                            anchors.rightMargin: 106
                            anchors.verticalCenter: parent.verticalCenter
                            visible: model.status === "finished"
                            icon: "folder-open"
                            tooltipText: "打开所在文件夹"
                            iconSize: 14
                            width: 28
                            height: 28
                            z: 2
                            onClicked: downloads.openFolder(index)
                        }
                        IconButton {
                            anchors.right: parent.right
                            anchors.rightMargin: 68
                            anchors.verticalCenter: parent.verticalCenter
                            visible: model.status === "finished"
                            icon: "play"
                            tooltipText: "播放"
                            iconSize: 15
                            width: 28
                            height: 28
                            z: 2
                            onClicked: root.playDownload(index)
                        }
                        IconButton {
                            anchors.right: parent.right
                            anchors.rightMargin: 30
                            anchors.verticalCenter: parent.verticalCenter
                            icon: "trash-2"
                            tooltipText: "移除记录并删除文件"
                            iconSize: 14
                            idleOpacity: 0.5
                            width: 28
                            height: 28
                            z: 2
                            onClicked: downloads.remove(index)
                        }
                    }

                    Label {
                        anchors.centerIn: parent
                        visible: downloads.count === 0
                        text: "暂无下载任务，可在歌曲列表或播放栏点击下载按钮"
                        color: win.textMuted
                        font.pixelSize: 13
                    }
                }
            }
        }
    }

    FileDialog {
        id: fileDialog
        title: "选择音频文件"
        fileMode: FileDialog.OpenFiles
        nameFilters: [
            "音频文件 (*.mp3 *.m4a *.aac *.flac *.wav *.ogg *.wma *.opus *.aiff *.mp4)",
            "所有文件 (*.*)"
        ]
        onAccepted: library.importFiles(selectedFiles)
    }

    FolderDialog {
        id: folderDialog
        title: "选择音乐文件夹"
        onAccepted: library.importFolder(selectedFolder)
    }

    function formatTime(ms) {
        if (!ms || ms <= 0)
            return "--:--"
        var total = Math.floor(ms / 1000)
        var minutes = Math.floor(total / 60)
        var seconds = total % 60
        return minutes + ":" + (seconds < 10 ? "0" : "") + seconds
    }

    function formatBytes(bytes) {
        if (!bytes || bytes <= 0)
            return "0 B"
        if (bytes < 1024)
            return bytes + " B"
        if (bytes < 1024 * 1024)
            return (bytes / 1024).toFixed(1) + " KB"
        return (bytes / 1024 / 1024).toFixed(1) + " MB"
    }

    function playRow(row) {
        var t = library.trackAt(row)
        if (!t || !t.url)
            return
        player.playlist.clear()
        player.playlist.addTrack(t.title, t.artist, t.url, t.album)
        player.playIndex(0)
    }

    function playDownload(row) {
        var item = downloads.itemAt(row)
        if (!item || !item.path)
            return
        var path = item.path.replace(/\\/g, "/")
        var url = path.indexOf("file:") === 0 ? path : "file:///" + path
        player.playlist.clear()
        player.playlist.addTrack(item.title, item.artist, url, item.album)
        player.playIndex(0)
    }

    function playAll() {
        if (library.count === 0)
            return
        player.playlist.clear()
        for (var i = 0; i < library.count; ++i) {
            var t = library.trackAt(i)
            if (t && t.url)
                player.playlist.addTrack(t.title, t.artist, t.url, t.album)
        }
        player.playIndex(0)
    }
}
