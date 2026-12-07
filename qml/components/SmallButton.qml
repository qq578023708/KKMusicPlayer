import QtQuick
import QtQuick.Controls

Rectangle {
    id: root
    property string text: ""
    signal clicked()

    implicitWidth: Math.max(24, btnLabel.implicitWidth + 14)
    implicitHeight: 20
    width: implicitWidth
    height: implicitHeight
    radius: 5
    color: ma.containsMouse ? win.accentSoft : win.bgHover

    Label {
        id: btnLabel
        anchors.centerIn: parent
        text: root.text
        color: win.textSecondary
        font.pixelSize: 10
    }

    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
