import QtQuick
import QtQuick.Controls.Basic as Basic

Basic.CheckBox {
    id: control

    // 只留白占位、不画方块（ui.md 条目行的密度：勾选框「悬停或已勾选才显形，未勾选时留白
    // 占位，否则行的左边界会跳」）。隐去的只是方块：占位、命中区与可点性都还在，
    // 所以使用方要在悬停或键盘聚焦时把它放出来，不能靠「看不见就点不到」。
    property bool indicatorRevealed: true

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(Theme.hitAreaIcon, implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding,
                             implicitIndicatorHeight + topPadding + bottomPadding)

    // 指示器的占位算进 padding：contentItem 是普通 Text，没有 Basic 那个 CheckLabel 的 padding 能力。
    leftPadding: Theme.space2 + (mirrored ? 0 : Theme.indicatorSize + Theme.space2)
    rightPadding: Theme.space2 + (mirrored ? Theme.indicatorSize + Theme.space2 : 0)
    verticalPadding: Theme.space1

    font.family: Theme.fontFamilyUi
    font.pixelSize: Theme.fontSizeBody
    font.weight: Theme.fontWeightRegular
    font.contextFontMerging: true

    readonly property bool on: checkState !== Qt.Unchecked

    // 勾形开出来给契约测试：淡入是契约，机器要能盯着它（与 ControlSurface 开 overlay / ring 同一个做法）。
    readonly property alias checkGlyph: checkGlyphText

    indicator: ControlSurface {
        implicitWidth: Theme.indicatorSize
        implicitHeight: Theme.indicatorSize
        x: control.mirrored ? control.width - Theme.space2 - width : Theme.space2
        y: control.topPadding + (control.availableHeight - height) / 2

        cornerRadius: Theme.radiusSm
        fill: !control.enabled ? Theme.canvasSubtle
                : control.on ? Theme.buttonPrimaryBg
                : Theme.canvasDefault
        // 未勾选时悬停不改底色，只把边框提到 accent.fg：勾选框不该在悬停时自己填上色。
        fillHover: control.on ? Theme.buttonPrimaryBgHover : fill
        fillActive: control.on ? Theme.buttonPrimaryBgActive : Theme.buttonDefaultBgActive
        edge: !control.enabled ? Theme.borderMuted
                : control.on || control.hovered ? Theme.accentFg
                : Theme.borderDefault
        hovered: control.hovered
        pressed: control.down
        interactive: control.enabled
        focused: control.visualFocus
        // 淡入淡出而不是 visible 开关：ui.md 只允许对 opacity 与 transform 做动画。
        opacity: control.indicatorRevealed ? 1 : 0

        Behavior on opacity {
            NumberAnimation { duration: Theme.durationFast; easing.bezierCurve: Theme.easingBezier }
        }

        // 勾走图标字体的字形，不走 icon.source（ui.md：icon.name 在 Windows 上静默空白）。
        // 淡入淡出而不是 visible 开关：方块本来就在淡，勾硬切就是同一个组件两条时间轴。
        Text {
            id: checkGlyphText

            anchors.centerIn: parent
            text: Theme.iconCheck
            font.family: Theme.fontFamilyIcon
            font.pixelSize: Theme.fontSizeMeta
            color: control.enabled ? Theme.fgOnEmphasis : Theme.fgDisabled
            opacity: control.checkState === Qt.Checked ? 1 : 0

            Behavior on opacity {
                NumberAnimation { duration: Theme.durationFast; easing.bezierCurve: Theme.easingBezier }
            }
        }

        Rectangle {
            anchors.centerIn: parent
            width: Theme.space2
            height: Theme.indicatorDashThickness
            radius: Theme.radiusFull
            color: control.enabled ? Theme.fgOnEmphasis : Theme.fgDisabled
            opacity: control.checkState === Qt.PartiallyChecked ? 1 : 0

            Behavior on opacity {
                NumberAnimation { duration: Theme.durationFast; easing.bezierCurve: Theme.easingBezier }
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
