import QtQuick

// 圆形封面：C++ 侧（PlayerController::circularCoverUrl）已把网络图下载并用
// QPainter 抗锯齿裁剪成圆形 PNG 缓存到本地，这里直接显示即可，边缘无锯齿。
Item {
    id: root
    property url imageSource: ""
    property color placeholder: "#242936"

    Rectangle {
        id: base
        anchors.fill: parent
        radius: width / 2
        color: root.placeholder
    }

    Image {
        anchors.fill: parent
        source: root.imageSource
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        smooth: true
    }
}
