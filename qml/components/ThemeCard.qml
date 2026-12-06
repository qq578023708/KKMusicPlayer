import QtQuick
import QtQuick.Controls

Rectangle {
    id: root
    property string cardTitle: ""
    property bool selected: false
    property bool light: true
    signal clicked()

    width: 146
    height: 96
    radius: 10
    color: win.bgInput
    border.color: selected ? win.accent : win.lineStrong
    border.width: selected ? 2 : 1

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 64
        radius: 9
        color: root.light ? "#f6f8fb" : "#1a1f2a"
        clip: true
        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            width: 42
            height: 64
            color: root.light ? "#e9edf3" : "#252b38"
        }
        Rectangle {
            anchors.centerIn: parent
            width: 22
            height: 22
            radius: 11
            color: root.light ? "#2f6bff" : "#6b9dff"
        }
    }

    Label {
        anchors.left: parent.left
        anchors.leftMargin: 10
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 8
        text: root.cardTitle
        color: win.textPrimary
        font.pixelSize: 12
        font.bold: root.selected
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
