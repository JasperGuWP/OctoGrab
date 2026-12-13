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
                            implicitContentWidth + leftPadding + rightPadding,
                            uniformWidth)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    // 内联文字式（v0.3 票 02，对齐 4KVD+ 工具条）：无盒底无边框、值黑字，
    // 悬停/按压走 invisible 底纹、焦点环照旧（IconButton 同款透明 ControlSurface）。
    // 设置窗的下拉保留盒子（默认 false）——一份控件两种上下文。
    property bool inline: false

    // 工具条统一宽（2026-12-13 定案）：外面按 Theme.toolbarSelectWidth 算好喂进来，
    // 取三颗最宽候选而不是当前值自然宽；0 = 自然宽（样张与设置窗不写）。
    // 多出的宽是值与箭头之间的空档（箭头钉盒内右缘，三轮定案）。
    property real uniformWidth: 0

    leftPadding: control.inline ? Theme.space1
                                : Theme.space2 + (mirrored ? Theme.indicatorSize + Theme.space1 : 0)
    rightPadding: control.inline ? Theme.space1 + Theme.indicatorSize + Theme.space1
                                 : Theme.space2 + (mirrored ? 0 : Theme.indicatorSize + Theme.space1)
    verticalPadding: Theme.space1

    font.pixelSize: Theme.fontSizeBody
    font.weight: Theme.fontWeightRegular
    font.contextFontMerging: true
    // 下拉项是列对齐的数据（票 06 的档位带分辨率与体积数字），数字取等宽字形才不左右晃。
    font.features: Theme.fontFeaturesTabular

    // 下拉项的两个可选扩展（票 06 的档位下拉两样都要；别的调用方不写就是原样）：
    // 都是与 model 同序的列表，短了或空了就当没有这一层。
    //
    // detailTexts：项后面跟的一段次要文字（12px，右对齐，空串不出现）。
    // disabledItems：true 的项灰掉且选不中。鼠标点不动它，但键盘那一路仍可能把它的下标
    //   递进 activated，所以调用方还得自己拒绝一次（TierSelect 就是这么做的）。
    property var detailTexts: []
    property var disabledItems: []

    // 弹层随最宽项撑开（v0.3 票 04）：档位附注「2160p · AV01 · 60fps · 约971MB」比盒子宽得多，
    // 不撑开附注就被裁。窗宽封顶；不写 = 既有契约 max(盒宽, 可读下限) 一字不动。
    property bool fitPopupToContent: false

    readonly property real widestItemWidth: {
        if (!fitPopupToContent)
            return 0;
        // delegate 的内衬是样式默认值（Basic 12×2），建出来之前估不到：由第一个 delegate
        // 完成时回写 delegateInsets，这一次回写就是重算通知。留 space2×2 余量兜字形差。
        const insets = delegateInsets >= 0 ? delegateInsets : Theme.space2 * 2;
        let widest = 0;
        for (let i = 0; i < count; ++i) {
            const detail = i < detailTexts.length && detailTexts[i] !== undefined
                           ? detailTexts[i] : "";
            const detailWidth = detail.length > 0
                                ? detailMetrics.advanceWidth(detail) + Theme.space2 : 0;
            widest = Math.max(widest, labelMetrics.advanceWidth(textAt(i)) + detailWidth + insets);
        }
        // 内衬之外还有 Popup 自己的 padding（contentItem 住在它里面）。
        return widest + Theme.space2 * 2 + popup.leftPadding + popup.rightPadding;
    }

    // 第一个 delegate 完成时回写的左右内衬和；-1 = 还没建出来（估算法用余量顶）。
    property real delegateInsets: -1

    FontMetrics {
        id: labelMetrics
        font: control.font
    }

    FontMetrics {
        id: detailMetrics
        font.pixelSize: Theme.fontSizeMeta
        font.weight: Theme.fontWeightRegular
        font.contextFontMerging: true
    }

    contentItem: Text {
        text: control.displayText
        font: control.font
        color: control.enabled ? (control.inline ? Theme.fgDefault : Theme.buttonDefaultFg)
                               : Theme.fgDisabled
        horizontalAlignment: control.mirrored ? Text.AlignRight : Text.AlignLeft
        verticalAlignment: Text.AlignVCenter
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.lineHeightBody
        elide: Text.ElideRight
    }

    indicator: Text {
        // 箭头钉盒内右缘（2026-12-13 三轮定案，反转二轮「紧跟值文字」）：
        // 统一宽多出的部分是值与箭头之间的空档，字段形状；收缩省略让位箭头槽。
        // 盒子变体同形状（右缘内衬 space2）。
        x: control.mirrored ? Theme.space2
                            : control.width - width - (control.inline ? Theme.space1 : Theme.space2)
        y: control.topPadding + (control.availableHeight - height) / 2
        text: Theme.iconChevronDown
        font.family: Theme.fontFamilyIcon
        font.pixelSize: Theme.fontSizeMeta
        color: control.enabled ? Theme.fgMuted : Theme.fgDisabled
    }

    background: ControlSurface {
        implicitWidth: control.inline ? 0 : Theme.controlImplicitWidth
        implicitHeight: Theme.controlHeight
        cornerRadius: Theme.radiusMd
        fill: control.inline ? Theme.transparent : Theme.buttonDefaultBg
        fillHover: control.inline ? Theme.buttonInvisibleBgHover : Theme.buttonDefaultBgHover
        fillActive: control.inline ? Theme.buttonInvisibleBgActive : Theme.buttonDefaultBgActive
        edge: control.inline ? Theme.borderTransparent : Theme.buttonDefaultBorder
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
        // 列表比 model 短就是"没有这一层"，一律可选。
        enabled: control.disabledItems.length <= index || !control.disabledItems[index]

        readonly property bool selected: control.currentIndex === index
        readonly property string detail: index < control.detailTexts.length
                                         && control.detailTexts[index] !== undefined
                                         ? control.detailTexts[index] : ""

        // 撑开模式要把样式默认内衬算进弹层宽（票 04）：第一个建出来的 delegate 回写一次。
        Component.onCompleted: if (control.fitPopupToContent && control.delegateInsets < 0)
                               control.delegateInsets = leftPadding + rightPadding

        contentItem: Item {
            implicitHeight: Theme.lineHeightBody

            Text {
                anchors.left: parent.left
                anchors.right: parent.right
                // 附注不省略（它是"这一项为什么点不动"的答案，省掉等于没说），
                // 让位的是标签这一边——它本来就 elide。
                anchors.rightMargin: entryDetail.width + (entry.detail.length > 0 ? Theme.space2 : 0)
                anchors.verticalCenter: parent.verticalCenter
                text: control.textAt(entry.index)
                font: control.font
                color: entry.enabled ? Theme.fgDefault : Theme.fgDisabled
                verticalAlignment: Text.AlignVCenter
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.lineHeightBody
                elide: Text.ElideRight
            }

            Text {
                id: entryDetail

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: entry.detail
                visible: text.length > 0
                font.pixelSize: Theme.fontSizeMeta
                font.weight: Theme.fontWeightRegular
                font.contextFontMerging: true
                // 灰掉的项用 fg.disabled（ui.md 颜色表里那一行写的就是它），
                // 可选项的附注是元数据，用 fg.muted，不再往浅走。
                color: entry.enabled ? Theme.fgMuted : Theme.fgDisabled
                verticalAlignment: Text.AlignVCenter
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.lineHeightMeta
            }
        }

        background: Rectangle {
            radius: Theme.radiusSm
            // 选中是持久底色，留在底上；高亮走叠加层淡入。高亮的位置不补间
            // （ListView 的 highlightMoveDuration 保持 0），只补它在这一行上的显形。
            color: entry.selected ? Theme.accentMuted : Theme.transparent

            Rectangle {
                anchors.fill: parent
                radius: Theme.radiusSm
                color: Theme.rowHover
                opacity: entry.highlighted ? 1 : 0

                Behavior on opacity {
                    NumberAnimation { duration: Theme.durationFast; easing.bezierCurve: Theme.easingBezier }
                }
            }
        }
    }

    popup: T.Popup {
        // 贴不下就翻到控件上面去：设置窗最后一节的下拉贴着窗口底边，
        // 不翻的话弹层被裁成一条，一项都点不到（路由默认表最后一行同一个坑）。
        // 窗口还没建好时 mapToItem 没有目标，那时照原样贴下面。
        readonly property real controlBottomInWindow: control.Window
            ? control.mapToItem(control.Window.contentItem, 0, control.height).y : 0
        readonly property bool fitsBelow: !control.Window
            || controlBottomInWindow + Theme.space1 + height
               <= control.Window.height - bottomMargin

        y: fitsBelow ? control.height + Theme.space1 : -height - Theme.space1
        // 盒宽窄于可读下限时弹层不跟着缩（工具条 88 盒装得下摘要、装不下菜单项的勾槽）。
        // 撑开模式（票 04）再取最宽项，窗宽封顶——附注不该把弹层推出窗外。
        width: control.fitPopupToContent
               ? Math.min(Math.max(control.width, Theme.selectPopupMinWidth, control.widestItemWidth),
                          control.Window ? control.Window.width - Theme.space4 * 2
                                         : Number.POSITIVE_INFINITY)
               : Math.max(control.width, Theme.selectPopupMinWidth)
        implicitHeight: Math.min(contentItem.implicitHeight + topPadding + bottomPadding,
                                 control.Window.height - topMargin - bottomMargin)
        topMargin: Theme.space2
        bottomMargin: Theme.space2
        padding: Theme.space1

        // 与 Menu 同一条规则：进出走 base 的 opacity，不做 scale——下拉一展开就是瞄准目标。
        enter: Transition {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: Theme.durationBase
                easing.bezierCurve: Theme.easingBezier
            }
        }

        exit: Transition {
            NumberAnimation {
                property: "opacity"
                from: 1
                to: 0
                duration: Theme.durationBase
                easing.bezierCurve: Theme.easingBezier
            }
        }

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
