import QtQuick
import QtQuick.Dialogs
import QtQuick.Templates as T

// 工具条「保存位置」下拉（ui.md 屏幕骨架 12，票 19 建、同日用户两次验收反馈定型）：
// 标准底盒子与类型/档位两颗下拉同款（buttonDefaultBg + 1px buttonDefaultBorder + radiusMd，
// 悬停底纹），路径等宽中间省略 + 常驻下拉箭头，点击 / Enter / 空格就地展开菜单
// （换目录… / 打开库目录）。两次反馈的账：纯路径静置与只读文本无异→加箭头改下拉；
// 透明底加箭头仍不够明显→「像旁边两个下拉菜单一样」，盒子照 ComboBox 的标准底。
// 换目录走与设置页同一个 FolderDialog 语义，改同一份全局状态（QSettings library/directory）；
// 主窗与解析窗各摆一份，镜像关系与类型/档位两颗下拉相同（ADR-0011 的「只读」条款随票 19 修订）。
//
// session 用 var：OctoGrab.UI 不 import 应用模块（方向反了会成环），与 ResolveWindow 同一个分工。
T.AbstractButton {
    id: control

    property var session

    readonly property alias pathLabel: pathText
    readonly property alias chevron: chevronGlyph
    readonly property alias menu: locationMenu

    text: session ? session.libraryDirectory : ""
    implicitHeight: Theme.controlHeight
    leftPadding: Theme.space2
    rightPadding: Theme.space2
    verticalPadding: 0

    onClicked: locationMenu.open()

    // AbstractButton 只认空格不认回车（真窗口实测），契约承诺的是 Enter/空格都打开。
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

    // contentItem 声明在 background 之前：Control 不按 z 排它的两部分（与 ProvenanceBadge 同一条坑）。
    contentItem: Row {
        spacing: Theme.space1

        Text {
            id: pathText

            // Row 不自动拉伸：路径宽 = 内容区宽 - 箭头 - 间距，中间省略才有的放矢。
            width: parent.width - chevronGlyph.width - parent.spacing
            height: control.height
            text: control.text
            color: control.enabled ? Theme.buttonDefaultFg : Theme.fgDisabled
            font.family: Theme.fontFamilyMono
            font.pixelSize: Theme.fontSizeMeta
            font.weight: Theme.fontWeightRegular
            // 中英混排开 contextFontMerging（契约）；等宽行里的中文落 SimSun 是已知且接受的
            // （ui.md 字体表）——合并开关改不了 Han 的回退落点，这里不假装能。
            font.contextFontMerging: true
            elide: Text.ElideMiddle
            verticalAlignment: Text.AlignVCenter
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.lineHeightMeta
        }

        Text {
            id: chevronGlyph

            height: control.height
            text: Theme.iconChevronDown
            color: control.enabled ? Theme.fgMuted : Theme.fgDisabled
            font.family: Theme.fontFamilyIcon
            font.pixelSize: Theme.fontSizeMeta
            verticalAlignment: Text.AlignVCenter
        }
    }

    // 与 ComboBox 同一套标准底取值：旁边两颗下拉长什么样，这颗就长什么样。
    background: ControlSurface {
        cornerRadius: Theme.radiusMd
        fill: Theme.buttonDefaultBg
        fillHover: Theme.buttonDefaultBgHover
        fillActive: Theme.buttonDefaultBgActive
        edge: Theme.buttonDefaultBorder
        hovered: control.hovered
        pressed: control.down
        interactive: control.enabled
        focused: control.visualFocus
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    // 就地展开在格子下方、右边界对齐（箭头在右端，菜单跟着它走，与 ProvenanceBadge 同一条理由）。
    Menu {
        id: locationMenu

        x: control.width - width
        y: control.height + Theme.space1

        MenuItem {
            text: qsTr("换目录…")
            onTriggered: {
                // 已经指着某个目录就从那里开始选（与设置页 douyin 卡同一个做法）。
                if (control.session && control.session.libraryDirectory.length > 0)
                    folderDialog.currentFolder = "file:///" + control.session.libraryDirectory.replace(/\\/g, "/")
                folderDialog.open()
            }
        }

        MenuItem {
            text: qsTr("打开库目录")
            onTriggered: if (control.session) control.session.openLibraryDirectory()
        }
    }

    FolderDialog {
        id: folderDialog

        onAccepted: {
            // 目录 URL 恒以 / 结尾，去掉尾斜杠再交给会话，避免与已存路径比出假差异
            // （与设置页那个 FolderDialog 同一条处理）。
            const path = selectedFolder.toString().replace(/^file:\/*/, "").replace(/\/+$/, "")
            if (control.session)
                control.session.setLibraryDirectory(path, false)
        }
    }

    ToolTip {
        id: hint

        text: qsTr("点击打开保存位置菜单")
        x: 0
        y: control.height + Theme.space1
    }

    // 悬停半秒才出提示：鼠标扫过工具条时不该闪一路提示（平台惯例 500ms）。
    Timer {
        id: hintDelay

        interval: 500
        onTriggered: hint.visible = true
    }

    onHoveredChanged: {
        if (hovered) {
            hintDelay.restart()
        } else {
            hintDelay.stop()
            hint.visible = false
        }
    }
}