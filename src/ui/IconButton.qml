import QtQuick
import QtQuick.Controls.Basic as Basic

// 图标按钮（ui.md 基础层）。
//
// 字形取自图标字体，不走 AbstractButton.icon 的 icon.name——那条路是 QIcon::fromTheme，
// 依赖 freedesktop 图标主题，Windows 上默认没有，图标会静默变空白、按钮只剩内边距。
// text 不画出来，只当这个按钮的名字（提示与无障碍都读它）。
//
// 命中区固定 24×24：视觉上的字形只有 16px，命中区不许跟着缩（ui.md 无障碍）。
Basic.Button {
    id: control

    property string glyph
    // 危险动作（删除）：字形用 danger.fg，悬停底用 danger.muted。
    property bool danger: false
    // 灰掉语义走 interactive 而不是 enabled（v0.3 票 09，照票 22 格式盒先例）：
    // disabled 项整棵子树收不到悬停，原因 tooltip 会永远出不来。控件保持 enabled，
    // 外观/焦点跟 interactive 走；点击的拦截由使用方做（onClicked 里判 interactive）。
    property bool interactive: true
    // 悬停提示（v0.3 票 09）：非空时悬停半秒显示这句（动作名或灰掉原因）。
    property string hint: ""

    readonly property color glyphColor: !enabled || !interactive ? Theme.fgDisabled
            : danger ? Theme.dangerFg
            : Theme.fgMuted

    // 与 Button 同一套按压手感：只缩两个子项，24×24 的命中区更经不起整控件缩放。
    // 不能是 readonly：Behavior 在补间期间要往这个属性里写值。
    // 灰掉（interactive=false）不缩：外观全跟 interactive 走（票 22 契约措辞）。
    property real pressAmount: down && interactive ? Theme.pressScale : 1

    Behavior on pressAmount {
        NumberAnimation {
            duration: down ? Theme.durationFast : Theme.durationBase
            easing.bezierCurve: Theme.easingBezier
        }
    }

    implicitWidth: Theme.hitAreaIcon
    implicitHeight: Theme.hitAreaIcon
    padding: 0
    focusPolicy: interactive ? Qt.StrongFocus : Qt.NoFocus

    // 灰掉原因 tooltip 的测试与样张入口（照 FormatSelect.hintTooltip 先例）。
    readonly property alias hintTooltip: hintTip

    contentItem: Text {
        text: control.glyph
        font.family: Theme.fontFamilyIcon
        font.pixelSize: Theme.fontSizeSection
        color: control.glyphColor
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        scale: control.pressAmount
        transformOrigin: Item.Center
    }

    background: ControlSurface {
        implicitWidth: Theme.hitAreaIcon
        implicitHeight: Theme.hitAreaIcon
        cornerRadius: Theme.radiusMd
        fill: Theme.transparent
        fillHover: control.danger ? Theme.dangerMuted : Theme.buttonInvisibleBgHover
        fillActive: control.danger ? Theme.dangerMuted : Theme.buttonInvisibleBgActive
        edge: Theme.borderTransparent
        hovered: control.hovered && control.interactive
        pressed: control.down
        interactive: control.enabled && control.interactive
        focused: control.visualFocus
        scale: control.pressAmount
        transformOrigin: Item.Center
    }

    ToolTip {
        id: hintTip

        text: control.hint
        x: 0
        y: control.height + Theme.space1
    }

    // 悬停半秒才出提示（平台惯例 500ms，与 FormatSelect / SaveLocationPath 同款）。
    Timer {
        id: hintDelay

        interval: 500
        onTriggered: hintTip.visible = true
    }

    onHoveredChanged: {
        if (control.hint.length === 0)
            return
        if (hovered) {
            hintDelay.restart()
        } else {
            hintDelay.stop()
            hintTip.visible = false
        }
    }
}
