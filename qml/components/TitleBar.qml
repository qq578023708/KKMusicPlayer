import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

Rectangle {
    id: root
    height: 52
    color: win.bgContent

    Connections {
        target: win
        function onClearSearchRequested() {
            searchField.clearSearch()
        }
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: win.line
    }

    MouseArea {
        id: dragArea
        anchors.fill: parent
        onPressed: win.startSystemMove()
        onDoubleClicked: {
            if (win.visibility === Window.Maximized)
                win.showNormal()
            else
                win.showMaximized()
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 6
        spacing: 3

        IconButton {
            icon: "chevron-left"
            tooltipText: "后退"
            iconSize: 15
            onClicked: win.goBack()
        }
        IconButton {
            icon: "chevron-right"
            tooltipText: "前进"
            iconSize: 15
            onClicked: win.showToast("暂无前进记录")
        }
        IconButton {
            icon: "refresh-cw"
            tooltipText: "刷新"
            iconSize: 15
            onClicked: win.showToast("已刷新")
        }

        Rectangle {
            Layout.preferredWidth: 250
            Layout.maximumWidth: 320
            Layout.minimumWidth: 160
            height: 34
            radius: 17
            color: win.bgInput
            border.color: win.lineStrong
            border.width: 1

            Image {
                anchors.left: parent.left
                anchors.leftMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                width: 15
                height: 15
                source: "qrc:/icons/" + win.iconBase + "/search.svg"
                sourceSize.width: 30
                sourceSize.height: 30
                opacity: 0.75
            }

            TextField {
                id: searchField
                property bool suppressChange: false
                anchors.fill: parent
                leftPadding: 36
                rightPadding: 12
                color: win.textPrimary
                placeholderText: "搜索歌曲、歌手、专辑（在线）"
                placeholderTextColor: win.textMuted
                font.pixelSize: 12
                background: Rectangle { color: "transparent" }
                onAccepted: commitSearch()
                Keys.onReturnPressed: commitSearch()

                Timer {
                    id: searchTimer
                    interval: 450
                    onTriggered: commitSearch()
                }
                onTextChanged: {
                    if (!suppressChange)
                        searchTimer.restart()
                }
                function clearSearch() {
                    suppressChange = true
                    searchTimer.stop()
                    text = ""
                    suppressChange = false
                }
                function commitSearch() {
                    searchTimer.stop()
                    var q = text.trim()
                    if (q.length === 0) {
                        win.onlineSearchText = ""
                        return
                    }
                    win.page = "online"
                    win.nowPlaying = false
                    win.activeNav = "nav.home"
                    win.onlineSearchText = q
                }
            }
        }

        Item { Layout.fillWidth: true }

        IconButton {
            icon: "maximize-2"
            tooltipText: win.floatingBarVisible ? "关闭桌面播放条" : "打开桌面播放条"
            iconSize: 16
            active: win.floatingBarVisible
            onClicked: win.floatingBarVisible = !win.floatingBarVisible
        }

        IconButton {
            id: settingsButton
            icon: "settings"
            tooltipText: "设置"
            iconSize: 17
            active: win.page === "settings"
            onClicked: {
                win.page = (win.page === "settings") ? "home" : "settings"
                win.nowPlaying = false
            }
        }

        Rectangle {
            width: 1
            height: 20
            color: win.line
            Layout.leftMargin: 4
            Layout.rightMargin: 4
        }

        IconButton {
            icon: "minus"
            tooltipText: "最小化"
            iconSize: 15
            onClicked: win.showMinimized()
        }
        IconButton {
            icon: win.visibility === Window.Maximized ? "minimize-2" : "square"
            tooltipText: win.visibility === Window.Maximized ? "还原" : "最大化"
            iconSize: 13
            onClicked: {
                if (win.visibility === Window.Maximized)
                    win.showNormal()
                else
                    win.showMaximized()
            }
        }
        IconButton {
            icon: "x"
            tooltipText: "关闭"
            iconSize: 15
            onClicked: Qt.callLater(win.close)
        }
    }
}
