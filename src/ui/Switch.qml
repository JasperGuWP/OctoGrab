import QtQuick
import QtQuick.Controls.Basic as Basic

// 基础层 Switch（v0.3 票 03 首建，对齐 4KVD+ 的 Smart Mode 开关形状）。
// 语义与 CheckBox 同一档：即时生效、不会失败的是否偏好——微信代理起停仍用 Button
//（起停可能失败、状态不完全由我们掌控，ui.md 那条理由不变）。灯泡图标是领域装饰，
// 由使用方摆在控件旁边，本组件只管轨道 + 拇指 + 文字。
Basic.Switch {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(Theme.hitAreaIcon, implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding,
                             implicitIndicatorHeight + topPadding + bottomPadding)

    // 轨道的占位算进 padding：contentItem 是普通 Text（照 CheckBox 的做法）。
    leftPadding: Theme.space2 + (mirrored ? 0 : Theme.switchTrackWidth + Theme.space2)
    rightPadding: Theme.space2 + (mirrored ? Theme.switchTrackWidth + Theme.space2 : 0)
    verticalPadding: Theme.space1

    font.pixelSize: Theme.fontSizeBody
    font.weight: Theme.fontWeightRegular
    font.contextFontMerging: true

    readonly property bool on: checked

    // 轨道与拇指开出来给契约测试（与 CheckBox 开 checkGlyph 同一个做法）。
    readonly property alias track: trackSurface
    readonly property alias thumb: thumbRect
    readonly property alias thumbShift: thumbTranslate

    indicator: ControlSurface {
        id: trackSurface

        implicitWidth: Theme.switchTrackWidth
        implicitHeight: Theme.switchTrackHeight
        x: control.mirrored ? control.width - Theme.space2 - width : Theme.space2
        y: control.topPadding + (control.availableHeight - height) / 2

        cornerRadius: Theme.radiusFull
        fill: !control.enabled ? Theme.canvasSubtle
                : control.on ? Theme.switchOnBg
                : Theme.canvasDefault
        fillHover: control.on ? Theme.switchOnBgHover : fill
        fillActive: control.on ? Theme.switchOnBgActive : Theme.buttonDefaultBgActive
        // 关态悬停不改底色、只把边框提到 accent.fg（照 CheckBox 未勾选态的状态语言）；
        // 开态边框随底，绿轨道不描异色边。
        edge: !control.enabled ? Theme.borderMuted
                : control.on ? fill
                : control.hovered ? Theme.accentFg
                : Theme.borderDefault
        hovered: control.hovered
        pressed: control.down
        interactive: control.enabled
        focused: control.visualFocus

        Rectangle {
            id: thumbRect

            // 内缩由轨道与拇指的差值算出（上下左右同值），不写魔法数字。
            readonly property real inset: (Theme.switchTrackHeight - Theme.switchThumbSize) / 2

            width: Theme.switchThumbSize
            height: Theme.switchThumbSize
            radius: Theme.radiusFull
            y: inset
            color: !control.enabled ? Theme.fgDisabled
                    : control.on ? Theme.fgOnEmphasis
                    : Theme.fgMuted

            // 拇指位移走 transform（ui.md：只对 opacity 与 transform 做动画）。
            transform: Translate {
                id: thumbTranslate

                x: control.on ? Theme.switchTrackWidth - Theme.switchThumbSize - thumbRect.inset
                              : thumbRect.inset

                Behavior on x {
                    NumberAnimation { duration: Theme.durationFast; easing.bezierCurve: Theme.easingBezier }
                }
            }
        }
    }

    contentItem: Text {
        text: control.text
        font: control.font
        color: control.enabled ? Theme.fgDefault : Theme.fgDisabled
        verticalAlignment: Text.AlignVCenter
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.lineHeightBody
        elide: Text.ElideRight
    }
}