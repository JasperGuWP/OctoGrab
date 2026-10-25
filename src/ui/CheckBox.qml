import QtQuick
import QtQuick.Controls.Basic as Basic

Basic.CheckBox {
    id: control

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

        // 勾走图标字体的字形，不走 icon.source（ui.md：icon.name 在 Windows 上静默空白）。
        Text {
            anchors.centerIn: parent
            text: Theme.iconCheck
            font.family: Theme.fontFamilyIcon
            font.pixelSize: Theme.fontSizeMeta
            color: control.enabled ? Theme.fgOnEmphasis : Theme.fgDisabled
            visible: control.checkState === Qt.Checked
        }

        Rectangle {
            anchors.centerIn: parent
            width: Theme.space2
            height: Theme.indicatorDashThickness
            radius: Theme.radiusFull
            color: control.enabled ? Theme.fgOnEmphasis : Theme.fgDisabled
            visible: control.checkState === Qt.PartiallyChecked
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
