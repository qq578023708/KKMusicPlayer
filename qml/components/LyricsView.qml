import QtQuick
import QtQuick.Controls

Item {
    ListView {
        id: view
        anchors.fill: parent
        model: lyrics.lines
        clip: true
        preferredHighlightBegin: height * 0.38
        preferredHighlightEnd: height * 0.62
        highlightRangeMode: ListView.StrictlyEnforceRange

        delegate: Item {
            width: view.width
            height: 52

            Text {
                anchors.centerIn: parent
                width: parent.width - 24
                text: modelData.text
                color: index === lyrics.currentIndex ? win.accent : win.textMuted
                font.pixelSize: index === lyrics.currentIndex ? 22 : 17
                font.bold: index === lyrics.currentIndex
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                Behavior on color {
                    ColorAnimation { duration: 180 }
                }
                Behavior on font.pixelSize {
                    NumberAnimation { duration: 180 }
                }
            }
        }

        Label {
            anchors.centerIn: parent
            visible: lyrics.lines.length === 0
            text: "暂无歌词，可在插件中实现 get_lyrics"
            color: win.textMuted
            font.pixelSize: 13
        }
    }

    Connections {
        target: lyrics
        function onCurrentIndexChanged() {
            if (lyrics.currentIndex >= 0)
                view.positionViewAtIndex(lyrics.currentIndex, ListView.Center)
        }
        function onLinesChanged() {
            view.positionViewAtBeginning()
        }
    }
}
