import QtQuick
import QtQuick.Controls

Item {
    id: root
    width: 34
    height: 34

    property string icon: "play"
    property string tooltipText: ""
    property bool accent: false
    property bool active: false
    property string baseColor: "dark"
    property color hoverColor: win.accentSoft
    property color activeColor: win.accentSoft
    property int iconSize: 18
    property real idleOpacity: 0.82

    signal clicked()

    Rectangle {
        anchors.fill: parent
        radius: 8
        color: root.active ? root.activeColor
             : ma.containsMouse ? root.hoverColor
             : "transparent"
    }

    Image {
        id: image
        anchors.centerIn: parent
        width: root.iconSize
        height: root.iconSize
        sourceSize.width: root.iconSize * 2
        sourceSize.height: root.iconSize * 2
        source: "qrc:/icons/" + (root.accent || root.active ? "accent/" : root.baseColor + "/") + root.icon + ".svg"
        antialiasing: true
        opacity: ma.containsMouse || root.active ? 1.0 : root.idleOpacity
    }

    ToolTip.visible: ma.containsMouse && root.tooltipText !== "" && !win.playlistPanelOpen
    ToolTip.text: root.tooltipText
    ToolTip.delay: 500

    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
