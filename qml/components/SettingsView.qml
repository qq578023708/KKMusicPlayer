import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    readonly property int themeLight: 0
    readonly property int themeDark: 1
    readonly property int closeExit: 0
    readonly property int closeTray: 1
    property int sectionIndex: 0

    RowLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 22

        // 左侧设置分类
        Rectangle {
            Layout.preferredWidth: 168
            Layout.fillHeight: true
            radius: 14
            color: win.bgPanel
            border.color: win.line
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 2

                Label {
                    Layout.leftMargin: 10
                    Layout.topMargin: 8
                    Layout.bottomMargin: 10
                    text: "设置"
                    color: win.textPrimary
                    font.pixelSize: 17
                    font.bold: true
                }

                Repeater {
                    model: ["常规", "播放", "插件管理"]
                    Rectangle {
                        Layout.fillWidth: true
                        height: 40
                        radius: 9
                        color: index === root.sectionIndex ? win.accentSoft : (navArea.containsMouse ? win.bgHover : "transparent")
                        Label {
                            anchors.left: parent.left
                            anchors.leftMargin: 12
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData
                            color: index === root.sectionIndex ? win.accent : win.textSecondary
                            font.pixelSize: 13
                            font.bold: index === root.sectionIndex
                        }
                        Rectangle {
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            width: 3
                            height: 18
                            radius: 2
                            color: win.accent
                            visible: index === root.sectionIndex
                        }
                        MouseArea {
                            id: navArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.sectionIndex = index
                        }
                    }
                }
                Item { Layout.fillHeight: true }
            }
        }

        // 右侧设置内容
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 14
            color: win.bgPanel
            border.color: win.line
            border.width: 1

            Flickable {
                id: settingsFlick
                anchors.fill: parent
                anchors.margins: 6
                clip: true
                contentWidth: width
                contentHeight: Math.max(contentColumn.implicitHeight + 20, settingsFlick.height)
                flickableDirection: Flickable.VerticalFlick

                ColumnLayout {
                    id: contentColumn
                    width: parent.width
                    height: settingsFlick.contentHeight - 20
                    spacing: 22

                    // ============ 常规 ============
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.margins: 20
                        spacing: 14
                        visible: root.sectionIndex === 0

                        SectionTitle {
                            title: "外观主题"
                            description: "选择应用配色，立即生效"
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12
                            ThemeCard {
                                cardTitle: "浅色主题"
                                selected: root.themeLight === appSettings.theme
                                light: true
                                onClicked: appSettings.theme = root.themeLight
                            }
                            ThemeCard {
                                cardTitle: "暗色主题"
                                selected: root.themeDark === appSettings.theme
                                light: false
                                onClicked: appSettings.theme = root.themeDark
                            }
                            Item { Layout.fillWidth: true }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: win.line }

                        SectionTitle {
                            title: "关闭行为"
                            description: "点击窗口关闭按钮时的动作"
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            RadioButton {
                                id: exitRadio
                                text: "直接退出程序"
                                checked: appSettings.closeAction === root.closeExit
                                onCheckedChanged: if (checked) appSettings.closeAction = root.closeExit
                                contentItem: Label {
                                    text: exitRadio.text
                                    color: win.textPrimary
                                    font.pixelSize: 13
                                    leftPadding: 26
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }
                            RadioButton {
                                id: trayRadio
                                text: "最小化到系统托盘" + (tray.isAvailable() ? "" : "（当前系统不可用）")
                                enabled: tray.isAvailable()
                                checked: appSettings.closeAction === root.closeTray
                                onCheckedChanged: if (checked && enabled) appSettings.closeAction = root.closeTray
                                contentItem: Label {
                                    text: trayRadio.text
                                    color: trayRadio.enabled ? win.textPrimary : win.textMuted
                                    font.pixelSize: 13
                                    leftPadding: 26
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: win.line }

                        SectionTitle {
                            title: "桌面播放条"
                            description: "控制条可通过标题栏设置按钮左侧的图标打开或关闭"
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label {
                                    text: "窗口置顶"
                                    color: win.textPrimary
                                    font.pixelSize: 13
                                }
                                Label {
                                    text: "开启后桌面播放条始终显示在其他窗口上方"
                                    color: win.textMuted
                                    font.pixelSize: 11
                                }
                            }
                            Switch {
                                id: onTopSwitch
                                checked: appSettings.floatingBarOnTop
                                onToggled: appSettings.floatingBarOnTop = onTopSwitch.checked
                                indicator: Rectangle {
                                    x: 2
                                    y: onTopSwitch.height / 2 - 10
                                    width: 36
                                    height: 20
                                    radius: 10
                                    color: onTopSwitch.checked ? win.accent : win.lineStrong
                                    Rectangle {
                                        x: onTopSwitch.checked ? 18 : 2
                                        y: 2
                                        width: 16
                                        height: 16
                                        radius: 8
                                        color: "white"
                                        Behavior on x { NumberAnimation { duration: 120 } }
                                    }
                                }
                            }
                        }

                    }

                    // ============ 播放 ============
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.margins: 20
                        spacing: 14
                        visible: root.sectionIndex === 1

                        SectionTitle {
                            title: "播放输出设备"
                            description: "选择音频输出设备，切换后新播放的音频将使用该设备"
                        }

                        ComboBox {
                            id: deviceCombo
                            Layout.fillWidth: true
                            Layout.maximumWidth: 420
                            height: 38
                            model: player.audioOutputDevices
                            currentIndex: player.audioOutputDeviceIndex >= 0 ? player.audioOutputDeviceIndex : 0
                            onActivated: function(index) { player.audioOutputDeviceIndex = index }
                            background: Rectangle {
                                radius: 8
                                color: win.bgInput
                                border.color: win.lineStrong
                                border.width: 1
                            }
                            contentItem: Label {
                                leftPadding: 12
                                rightPadding: 30
                                verticalAlignment: Text.AlignVCenter
                                text: deviceCombo.displayText
                                color: win.textPrimary
                                font.pixelSize: 13
                                elide: Text.ElideRight
                            }
                            delegate: ItemDelegate {
                                width: deviceCombo.width
                                height: 34
                                text: modelData
                                font.pixelSize: 13
                                highlighted: deviceCombo.highlightedIndex === index
                                contentItem: Label {
                                    text: parent.text
                                    color: win.textPrimary
                                    font.pixelSize: 13
                                    elide: Text.ElideRight
                                    verticalAlignment: Text.AlignVCenter
                                }
                                background: Rectangle { color: parent.highlighted ? win.accentSoft : "transparent" }
                            }
                        }
                    }

                    // ============ 插件管理 ============
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.margins: 20
                        spacing: 12
                        visible: root.sectionIndex === 2

                        RowLayout {
                            Layout.fillWidth: true
                            SectionTitle {
                                title: "插件管理"
                                description: "启用/禁用插件、调整同一能力下的调用优先级"
                            }
                            Item { Layout.fillWidth: true }
                            IconButton {
                                icon: "refresh-cw"
                                tooltipText: "刷新插件列表"
                                iconSize: 15
                                onClicked: win.showToast("请重启程序以重新扫描插件")
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.minimumHeight: 260
                            radius: 10
                            color: win.bgInput
                            border.color: win.line
                            border.width: 1

                            ListView {
                                anchors.fill: parent
                                anchors.margins: 6
                                clip: true
                                model: pluginModel
                                spacing: 6

                                delegate: Rectangle {
                                    width: ListView.view.width
                                    height: errorMessage !== "" ? 106 : 76
                                    radius: 8
                                    color: win.bgPanel
                                    border.color: win.line
                                    border.width: 1

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: 10
                                        spacing: 10

                                        Rectangle {
                                            Layout.preferredWidth: 34
                                            Layout.preferredHeight: 34
                                            Layout.maximumWidth: 34
                                            Layout.maximumHeight: 34
                                            radius: 9
                                            color: loaded ? win.accentSoft : win.bgHover
                                            Image {
                                                anchors.centerIn: parent
                                                width: 17
                                                height: 17
                                                source: "qrc:/icons/" + (loaded ? "accent/" : win.iconBase + "/") + "disc-3.svg"
                                                sourceSize.width: 34
                                                sourceSize.height: 34
                                                opacity: loaded ? 1 : 0.5
                                            }
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            Layout.minimumWidth: 0
                                            spacing: 3
                                            RowLayout {
                                                spacing: 8
                                                Label {
                                                    text: pluginName
                                                    color: win.textPrimary
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                }
                                                Rectangle {
                                                    radius: 4
                                                    color: loaded ? "#2fa36b" : (errorMessage !== "" ? "#d9534f" : "#9aa1ae")
                                                    width: statusLabel.width + 12
                                                    height: 17
                                                    Label {
                                                        id: statusLabel
                                                        anchors.centerIn: parent
                                                        text: loaded ? "已加载" : (errorMessage !== "" ? "加载失败" : "已禁用")
                                                        color: "white"
                                                        font.pixelSize: 9
                                                    }
                                                }
                                            }
                                            Label {
                                                Layout.fillWidth: true
                                                Layout.minimumWidth: 0
                                                text: "ID: " + pluginId + "    文件: " + file
                                                color: win.textMuted
                                                font.pixelSize: 10
                                                elide: Text.ElideRight
                                            }
                                            Label {
                                                Layout.fillWidth: true
                                                Layout.minimumWidth: 0
                                                text: "能力: " + (capabilities || "无")
                                                color: win.textSecondary
                                                font.pixelSize: 10
                                                elide: Text.ElideRight
                                            }
                                            Label {
                                                text: "错误: " + errorMessage
                                                color: "#d9534f"
                                                font.pixelSize: 10
                                                wrapMode: Text.Wrap
                                                visible: errorMessage !== ""
                                            }
                                        }

                                        ColumnLayout {
                                            Layout.preferredWidth: 78
                                            Layout.maximumWidth: 78
                                            Layout.alignment: Qt.AlignVCenter
                                            spacing: 2
                                            Label {
                                                text: "优先级 " + priority
                                                color: win.textSecondary
                                                font.pixelSize: 10
                                                ToolTip.visible: priorityMa.containsMouse
                                                ToolTip.text: "数字越大越优先：搜索、歌单、排行、播放地址、歌词未指定音源时，会调用优先级最高的已启用插件"
                                                MouseArea {
                                                    id: priorityMa
                                                    anchors.fill: parent
                                                    hoverEnabled: true
                                                }
                                            }
                                            RowLayout {
                                                spacing: 2
                                                SmallButton {
                                                    text: "▲"
                                                    onClicked: pluginHost.setPluginPriority(pluginId, priority + 10)
                                                }
                                                SmallButton {
                                                    text: "▼"
                                                    onClicked: pluginHost.setPluginPriority(pluginId, Math.max(0, priority - 10))
                                                }
                                            }
                                        }

                                        Switch {
                                            id: enableSwitch
                                            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                                            // 显式用 model.enabled：直接写 enabled 会命中 delegate 自身的
                                            // Item.enabled 属性（恒为 true），导致禁用后开关被重置回开启。
                                            checked: model.enabled
                                            onToggled: pluginHost.setPluginEnabled(pluginId, enableSwitch.checked)
                                            indicator: Rectangle {
                                                x: 2
                                                y: enableSwitch.height / 2 - 10
                                                width: 36
                                                height: 20
                                                radius: 10
                                                color: enableSwitch.checked ? win.accent : win.lineStrong
                                                Rectangle {
                                                    x: enableSwitch.checked ? 18 : 2
                                                    y: 2
                                                    width: 16
                                                    height: 16
                                                    radius: 8
                                                    color: "white"
                                                    Behavior on x { NumberAnimation { duration: 120 } }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
