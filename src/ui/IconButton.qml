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

    readonly property color glyphColor: !enabled ? Theme.fgDisabled
            : danger ? Theme.dangerFg
            : Theme.fgMuted

    // 与 Button 同一套按压手感：只缩两个子项，24×24 的命中区更经不起整控件缩放。
    // 不能是 readonly：Behavior 在补间期间要往这个属性里写值。
    property real pressAmount: down ? Theme.pressScale : 1

    Behavior on pressAmount {
        NumberAnimation {
            duration: down ? Theme.durationFast : Theme.durationBase
            easing.bezierCurve: Theme.easingBezier
        }
    }

    implicitWidth: Theme.hitAreaIcon
    implicitHeight: Theme.hitAreaIcon
    padding: 0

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
        hovered: control.hovered
        pressed: control.down
        interactive: control.enabled
        focused: control.visualFocus
        scale: control.pressAmount
        transformOrigin: Item.Center
    }
}
