import QtQuick
import QtQuick.Dialogs
import QtQuick.Templates as T

// 工具条「保存位置」那行路径（ui.md 屏幕骨架，票 19 建）：可点的编辑入口。
// 点击 / Enter / 空格弹目录选择框，改同一份全局状态（QSettings library/directory）；
// 主窗与解析窗各摆一份，镜像关系与类型/档位两颗下拉相同（ADR-0011 的「只读」条款随票 19 修订）。
//
// 悬停与键盘聚焦时文字变 accent.fg（链接语义），焦点环走 ControlSurface；
// 不加「换目录…」按钮——工具条右端宽度已紧，路径 fillWidth，点它不占新地方。
//
// session 用 var：OctoGrab.UI 不 import 应用模块（方向反了会成环），与 ResolveWindow 同一个分工。
T.AbstractButton {
    id: control

    property var session

    text: session ? session.libraryDirectory : ""
    implicitHeight: Theme.hitAreaToolbar
    padding: 0

    onClicked: {
        // 已经指着某个目录就从那里开始选（与设置页 douyin 卡同一个做法）。
        if (session && session.libraryDirectory.length > 0)
            folderDialog.currentFolder = "file:///" + session.libraryDirectory.replace(/\\/g, "/")
        folderDialog.open()
    }

    // AbstractButton 只认空格不认回车（真窗口实测），契约承诺的是 Enter/空格都打开。
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

    // contentItem 声明在 background 之前：Control 不按 z 排它的两部分（与 ProvenanceBadge 同一条坑）。
    contentItem: Text {
        text: control.text
        color: control.hovered || control.visualFocus ? Theme.accentFg : Theme.fgMuted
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

    background: ControlSurface {
        cornerRadius: Theme.radiusSm
        fill: Theme.transparent
        // 悬停已经由文字变色表达，底不再叠一层，免得双重强调。
        fillHover: Theme.transparent
        fillActive: Theme.buttonInvisibleBgActive
        edge: Theme.borderTransparent
        hovered: control.hovered
        pressed: control.down
        interactive: control.enabled
        focused: control.visualFocus
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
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

        text: qsTr("点击更换保存目录")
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