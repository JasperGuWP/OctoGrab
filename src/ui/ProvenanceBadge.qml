import QtQuick
import QtQuick.Templates as T

// 出处徽章：后端名 + 是否无水印。
// 位置由使用方定（ui.md：固定在元数据行最右端，不跟在标题文字后，否则随标题长短漂移）。
// 还没入库就没有出处可报，整块连占位都不留。
//
// 票 04 起这一格有两种身份，靠 choices 区分：
// - **既成事实**（已入库）：choices 为空，就是票 02 那个静态芯片，不可点。
// - **将会由谁完成**（还没下载）：choices 是路由表给的候选，第一个是默认。这时后端那一格
//   是个真按钮，带下拉箭头、悬停底与焦点环，点了就地展开菜单换后端（覆盖，ui.md 屏幕骨架 2）。
//   它说的是承诺而不是事实，所以下载一完成，服务层报上来的既成事实就把它盖掉。
Item {
    id: badge

    property string backendName
    property bool watermarkFree: false
    // 能覆盖成的后端名，第一个是当前选中的默认。少于两个就没有可选的，界面不出下拉。
    property var choices: []
    property int choiceIndex: 0

    signal choiceSelected(int index)

    readonly property bool hasProvenance: backendName.length > 0
    readonly property bool editable: hasProvenance && choices.length > 1

    implicitWidth: hasProvenance ? backendChip.width + Theme.space1 + watermarkChip.width : 0
    implicitHeight: Theme.lineHeightMeta + Theme.space1 * 2

    // 后端那一格。可覆盖时它是真按钮（键盘可达，契约「所有动作能从键盘触发」），
    // 不可覆盖时 enabled 为 false：底与字一模一样，只是悬停层不亮、点击不响应。
    //
    // contentItem 必须声明在 background 之前：Control 不按 z 排它的两部分，
    // 顺序反了底会压在字上面（本仓库的 Button.qml 是同一个顺序）。
    T.AbstractButton {
        id: backendChip

        implicitWidth: implicitContentWidth + leftPadding + rightPadding
        implicitHeight: badge.implicitHeight
        horizontalPadding: Theme.space2
        verticalPadding: 0
        visible: badge.hasProvenance
        enabled: badge.editable

        onClicked: backendMenu.open()

        contentItem: Row {
            spacing: Theme.space1

            Text {
                id: backendLabel

                height: badge.implicitHeight
                // 后端名就是上游项目名（yt-dlp / douyin-downloader / wx_channels_download）：
                // 界面上不翻译成「通用后端」，用户要能拿它去和上游对上。
                text: badge.backendName
                color: Theme.fgMuted
                font.family: Theme.fontFamilyUi
                font.pixelSize: Theme.fontSizeMeta
                font.weight: Theme.fontWeightRegular
                font.contextFontMerging: true
                verticalAlignment: Text.AlignVCenter
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.lineHeightMeta
            }

            // 箭头是「这一格能点」的唯一提示，只在真有得选时出现。
            Text {
                id: chevron

                height: badge.implicitHeight
                visible: badge.editable
                text: Theme.iconChevronDown
                color: Theme.fgMuted
                font.family: Theme.fontFamilyIcon
                font.pixelSize: Theme.fontSizeMeta
                verticalAlignment: Text.AlignVCenter
            }
        }

        background: ControlSurface {
            cornerRadius: Theme.radiusSm
            fill: Theme.neutralMuted
            fillHover: Theme.buttonInvisibleBgHover
            fillActive: Theme.buttonInvisibleBgActive
            edge: Theme.borderTransparent
            hovered: backendChip.hovered
            pressed: backendChip.down
            interactive: backendChip.enabled
            focused: backendChip.visualFocus
        }
    }

    Rectangle {
        id: watermarkChip

        x: backendChip.width + Theme.space1
        width: watermarkLabel.implicitWidth + Theme.space2 * 2
        height: badge.implicitHeight
        radius: Theme.radiusSm
        // 无水印是 done 那一组（底 + 字），带水印只有 attention.fg 一个字色——契约没给
        // attention.muted，底就退回次要徽章底：带水印是提醒，不该比无水印更跳。
        color: badge.watermarkFree ? Theme.doneMuted : Theme.neutralMuted
        visible: badge.hasProvenance

        Text {
            id: watermarkLabel

            anchors.centerIn: parent
            text: badge.watermarkFree ? qsTr("无水印") : qsTr("带水印")
            color: badge.watermarkFree ? Theme.doneFg : Theme.attentionFg
            font.family: Theme.fontFamilyUi
            font.pixelSize: Theme.fontSizeMeta
            font.weight: Theme.fontWeightRegular
            font.contextFontMerging: true
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.lineHeightMeta
        }
    }

    // 就地展开在徽章下面，右边界与徽章对齐：徽章本来就钉在元数据行最右端，
    // 左对齐会把菜单甩到行外面去。
    Menu {
        id: backendMenu

        x: backendChip.x + backendChip.width - width
        y: backendChip.y + backendChip.height + Theme.space1

        Repeater {
            model: badge.choices

            MenuItem {
                required property int index
                required property string modelData

                text: modelData
                checkable: true
                checked: index === badge.choiceIndex
                onTriggered: {
                    badge.choiceSelected(index)
                    backendMenu.close()
                }
            }
        }
    }
}
