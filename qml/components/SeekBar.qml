import QtQuick

Item {
    id: root
    height: 16

    property real value: 0
    property real maximum: 1
    property color fillColor: win.accent
    property color trackColor: win.line
    property color handleColor: win.accent
    property int barHeight: 4

    signal seek(real position)

    // 拖动时显示内部值，避免破坏外部对 value 的绑定
    property real dragValue: 0
    readonly property real displayValue: area.pressed ? dragValue : value
    readonly property real ratio: maximum > 0
        ? Math.max(0, Math.min(1, displayValue / maximum))
        : 0

    Rectangle {
        id: track
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        height: root.barHeight
        radius: height / 2
        color: root.trackColor

        Rectangle {
            width: root.ratio * parent.width
            height: parent.height
            radius: parent.radius
            color: root.fillColor
        }
    }

    Rectangle {
        id: handle
        width: 11
        height: 11
        radius: 5.5
        color: root.handleColor
        anchors.verticalCenter: parent.verticalCenter
        x: root.ratio * (track.width - width)
        visible: area.pressed || area.containsMouse
        Behavior on x { enabled: !area.pressed; NumberAnimation { duration: 90 } }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor

        function updatePosition(mouseX) {
            var w = track.width
            if (w <= 0)
                return
            var p = Math.max(0, Math.min(1, mouseX / w))
            root.dragValue = p * root.maximum
            root.seek(root.dragValue)
        }

        onPressed: {
            mouse.accepted = true
            root.dragValue = root.value
            updatePosition(mouse.x)
        }
        onPositionChanged: {
            if (pressed)
                updatePosition(mouse.x)
        }
    }
}
