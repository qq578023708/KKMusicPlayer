import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

// 独立桌面播放控制条：系统原生拖动、单行歌词、紧凑尺寸。
// 置顶由 appSettings.floatingBarOnTop 控制；显示开关位于标题栏「设置」按钮左侧。
Window {
    id: bar
    title: "KKMusicPlayer 播放条"
    flags: appSettings.floatingBarOnTop
           ? (Qt.FramelessWindowHint | Qt.Tool | Qt.WindowStaysOnTopHint)
           : (Qt.FramelessWindowHint | Qt.Tool)
    // 完全独立：主窗口最小化/隐藏时控制条仍留在桌面
    transientParent: null
    color: "transparent"
    visible: false

    property int barWidth: 344
    property int barHeight: 54

    // 当前行歌词（单行显示，过长省略）
    readonly property string currentLyric: {
        var lines = lyrics.lines
        var i = lyrics.currentIndex
        if (i >= 0 && i < lines.length)
            return lines[i].text || ""
        return ""
    }

    signal closeRequested()

    // 首次显示时再定位（窗口未 show 时屏幕几何不可用）
    property bool positioned: false

    function screenGeometry() {
        return Qt.rect(Screen.virtualX, Screen.virtualY, Screen.width, Screen.height)
    }

    onVisibleChanged: {
        if (visible && !positioned) {
            var g = screenGeometry()
            bar.width = barWidth
            bar.height = barHeight
            bar.x = g.x + Math.max(0, (g.width - barWidth) / 2)
            bar.y = g.y
            positioned = true
        }
    }

    Component.onCompleted: {
        bar.width = barWidth
        bar.height = barHeight
    }

    // ===== 背景 =====
    Rectangle {
        anchors.fill: parent
        radius: 10
        color: "#161c28"
        border.color: "#313b50"
        border.width: 1
        opacity: 0.97
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 5
        spacing: 6
        z: 2

        // 左侧整块（封面 + 曲名 + 歌词）作为拖动区，用系统原生窗口移动
        Item {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredHeight: 44

            RowLayout {
                anchors.fill: parent
                spacing: 6

                Rectangle {
                    Layout.preferredWidth: 34
                    Layout.preferredHeight: 34
                    radius: 17
                    color: "#242936"
                    CircleImage {
                        anchors.fill: parent
                        imageSource: player.circularCover
                        placeholder: "#242936"
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    spacing: 1
                    Label {
                        Layout.fillWidth: true
                        text: player.currentIndex >= 0
                              ? player.playlist.titleAt(player.currentIndex) : "KKMusicPlayer"
                        color: "#e6e9f0"
                        font.pixelSize: 11
                        font.bold: true
                        elide: Text.ElideRight
                        maximumLineCount: 1
                    }
                    Label {
                        Layout.fillWidth: true
                        text: bar.currentLyric !== ""
                              ? bar.currentLyric
                              : (player.currentIndex >= 0
                                 ? player.playlist.artistAt(player.currentIndex)
                                 : "拖动此处可移动控制条")
                        color: "#9bd0ff"
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        maximumLineCount: 1
                    }
                }
            }

            // 原生系统拖动：和主窗口标题栏一致，避免手动坐标计算在 Tool 窗口失效
            MouseArea {
                anchors.fill: parent
                z: 3
                acceptedButtons: Qt.LeftButton
                onPressed: bar.startSystemMove()
            }
        }

        // 右侧按钮区：独立区域，不与拖动区重叠，点击不会被误判为拖动
        RowLayout {
            spacing: 0
            SmallIcon {
                icon: "skip-back"
                onClicked: player.previous()
            }
            SmallIcon {
                icon: player.playing ? "pause" : "play"
                accent: true
                onClicked: player.playing ? player.pause() : player.play()
            }
            SmallIcon {
                icon: "skip-forward"
                onClicked: player.next()
            }
            SmallIcon {
                icon: "x"
                onClicked: bar.closeRequested()
            }
        }
    }

    component SmallIcon: Item {
        id: btn
        property string icon: "play"
        property bool accent: false
        signal clicked()

        Layout.preferredWidth: 30
        Layout.preferredHeight: 30
        width: 30
        height: 30

        Rectangle {
            anchors.fill: parent
            radius: 7
            color: btn.accent ? "#24365c"
                 : ma.containsMouse ? "#252b38" : "transparent"
        }
        Image {
            anchors.centerIn: parent
            width: 14
            height: 14
            source: "qrc:/icons/" + (btn.accent ? "accent" : "white") + "/" + btn.icon + ".svg"
            sourceSize.width: 28
            sourceSize.height: 28
            antialiasing: true
        }
        MouseArea {
            id: ma
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            preventStealing: true
            onClicked: btn.clicked()
        }
    }
}
