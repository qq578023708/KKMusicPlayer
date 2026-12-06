import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root
    property string title: ""
    property string description: ""
    spacing: 2

    Label {
        text: root.title
        color: win.textPrimary
        font.pixelSize: 15
        font.bold: true
    }
    Label {
        text: root.description
        color: win.textMuted
        font.pixelSize: 11
    }
}
