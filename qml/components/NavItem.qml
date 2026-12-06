import QtQuick
import QtQuick.Controls

Item {
    id: item
    width: 200
    height: 38

    property string iconName: "music-2"
    property string caption: "音乐"
    property bool selected: false

    signal activated()

    Rectangle {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        radius: 8
        color: item.selected ? win.accentSoft : (ma.containsMouse ? win.bgHover : "transparent")
    }

    Rectangle {
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        width: 3
        height: 18
        radius: 2
        color: win.accent
        visible: item.selected
    }

    Image {
        anchors.left: parent.left
        anchors.leftMargin: 22
        anchors.verticalCenter: parent.verticalCenter
        width: 17
        height: 17
        sourceSize.width: 34
        sourceSize.height: 34
        source: "qrc:/icons/" + (item.selected ? "accent/" : win.iconBase + "/") + item.iconName + ".svg"
        antialiasing: true
    }

    Label {
        anchors.left: parent.left
        anchors.leftMargin: 50
        anchors.verticalCenter: parent.verticalCenter
        text: item.caption
        color: item.selected ? win.accent : win.textSecondary
        font.pixelSize: 13
        font.bold: item.selected
    }

    MouseArea {
        id: ma
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: item.activated()
    }
}
