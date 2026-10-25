pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
import QtQuick.Templates as T
import QtQuick.Controls.Basic as Basic

// 只支持选择型下拉：editable 走不通（Basic 的可编辑 contentItem 是 T.TextField 加 palette 配色，
// 与 Theme 是两套来源）。需要可编辑输入就用 TextField。
Basic.ComboBox {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    leftPadding: Theme.space2 + (mirrored ? Theme.indicatorSize + Theme.space1 : 0)
    rightPadding: Theme.space2 + (mirrored ? 0 : Theme.indicatorSize + Theme.space1)
    verticalPadding: Theme.space1

    font.family: Theme.fontFamilyUi
    font.pixelSize: Theme.fontSizeBody
    font.weight: Theme.fontWeightRegular
    font.contextFontMerging: true
    // 下拉项是列对齐的数据（票 06 的档位带分辨率与体积数字），数字取等宽字形才不左右晃。
    font.features: Theme.fontFeaturesTabular

    contentItem: Text {
        text: control.displayText
        font: control.font
        color: control.enabled ? Theme.buttonDefaultFg : Theme.fgDisabled
        horizontalAlignment: control.mirrored ? Text.AlignRight : Text.AlignLeft
        verticalAlignment: Text.AlignVCenter
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.lineHeightBody
        elide: Text.ElideRight
    }

    indicator: Text {
        x: control.mirrored ? Theme.space2 : control.width - width - Theme.space2
        y: control.topPadding + (control.availableHeight - height) / 2
        text: Theme.iconChevronDown
        font.family: Theme.fontFamilyIcon
        font.pixelSize: Theme.fontSizeMeta
        color: control.enabled ? Theme.fgMuted : Theme.fgDisabled
    }

    background: ControlSurface {
        implicitWidth: Theme.controlImplicitWidth
        implicitHeight: Theme.controlHeight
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

    delegate: Basic.ItemDelegate {
        id: entry

        required property int index

        width: ListView.view.width
        height: Theme.controlHeight
        hoverEnabled: control.hoverEnabled
        highlighted: control.highlightedIndex === index

        readonly property bool selected: control.currentIndex === index

        contentItem: Text {
            text: control.textAt(entry.index)
            font: control.font
            color: Theme.fgDefault
            verticalAlignment: Text.AlignVCenter
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.lineHeightBody
            elide: Text.ElideRight
        }

        background: Rectangle {
            radius: Theme.radiusSm
            color: entry.highlighted ? Theme.rowHover
                    : entry.selected ? Theme.accentMuted
                    : Theme.transparent
        }
    }

    popup: T.Popup {
        y: control.height + Theme.space1
        width: control.width
        implicitHeight: Math.min(contentItem.implicitHeight + topPadding + bottomPadding,
                                 control.Window.height - topMargin - bottomMargin)
        topMargin: Theme.space2
        bottomMargin: Theme.space2
        padding: Theme.space1

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            // 高亮跟随鼠标，不做位移补间：补间会让"点哪一项"和"高亮哪一项"对不上。
            highlightMoveDuration: 0

            T.ScrollBar.vertical: ScrollBar {}
        }

        // 分层只靠 1px border.default 加 canvas 亮度差：MultiEffect 的阴影在本机（D3D11）
        // 三种文档配置下都画不出来，见 docs/design/ui.md「阴影」一节的实测记录。
        background: Rectangle {
            id: popupSurface
            anchors.fill: parent
            radius: Theme.radiusLg
            color: Theme.canvasDefault
            border.width: Theme.borderWidth
            border.color: Theme.borderDefault
        }
    }
}
