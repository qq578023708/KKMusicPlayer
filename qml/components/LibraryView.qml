import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    DropArea {
        anchors.fill: parent
        onDropped: {
            if (drop.hasUrls) {
                for (var i = 0; i < drop.urls.length; ++i)
                    player.addFileUrl(drop.urls[i])
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            Label {
                text: "播放列表"
                font.pixelSize: 16
                font.bold: true
            }
            Item { Layout.fillWidth: true }
            Button {
                text: "清空"
                flat: true
                onClicked: player.playlist.clear()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: "#fafafa"
            radius: 10
            border.color: "#e5e7eb"
            border.width: 1

            ListView {
                id: listView
                anchors.fill: parent
                anchors.margins: 6
                clip: true
                model: player.playlist
                delegate: Item {
                    width: listView.width
                    height: 56

                    Rectangle {
                        anchors.fill: parent
                        radius: 6
                        color: area.containsMouse ? "#e8edf5"
                             : (player.currentIndex === index ? "#dce6f7" : "transparent")
                    }

                    ColumnLayout {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 2
                        Label {
                            text: model.title
                            font.bold: true
                            elide: Text.ElideRight
                        }
                        Label {
                            text: model.artist
                            color: "#888888"
                            font.pixelSize: 12
                        }
                    }

                    MouseArea {
                        id: area
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: player.playIndex(index)
                    }
                }
            }
        }

        Label {
            text: "将音频文件拖到这里，或点击列表播放。插件从 plugins/ 目录自动加载。"
            color: "#888888"
            font.pixelSize: 12
            wrapMode: Text.Wrap
        }
    }
}
