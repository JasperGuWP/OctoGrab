import QtQuick
import QtQuick.Templates as T
import QtQuick.Controls.Basic as Basic
import QtQuick.Window

// 工具条「字幕」下拉（v0.3 票 05，只住解析窗）：内联文字式与 FormatSelect 同款
// （灰标签在外面、值黑字 + 常驻灰箭头、invisible 悬停底纹 + 焦点环）。
// 弹层是自管 T.Popup + ItemDelegate，不用 Menu/ComboBox 的弹层：那两处的项点击
// 自带关闭语义（MenuItem.trigger 与 ComboBox 激活都关弹层），多选要连着勾，
// 真窗口实测重开与关闭补间竞态不可靠——这里点击只递勾选信号，关弹层只由
// 外点 / Esc 触发（T.Popup 默认 closePolicy）。
// 候选 = 待挑条目人工字幕的并集；整批无字幕时外面把整颗藏掉（不装样子）。
//
// 与 TierSelect/FormatSelect 同一个分工：labels / 勾选态 / 摘要从外面喂，
// 勾选以信号递出去，这一层不认识会话也不认识后端——样张页喂假数据就能画。
T.AbstractButton {
    id: control

    property var labels: []
    // 与 labels 同序同长的布尔数组：true = 这一语言勾着。
    property var checkedLanguages: []
    property string summary: ""

    signal languageToggled(int index, bool checked)

    readonly property alias summaryLabel: summaryText
    readonly property alias chevron: chevronGlyph
    readonly property alias popup: subtitlePopup
    readonly property alias hintTooltip: hint

    text: summary
    focusPolicy: Qt.StrongFocus
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Theme.controlHeight
    leftPadding: Theme.space1
    rightPadding: Theme.space1
    verticalPadding: 0

    onClicked: subtitlePopup.open()

    // AbstractButton 只认空格不认回车（票 19 真窗口实测），契约承诺 Enter/空格都打开。
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

    // contentItem 声明在 background 之前、容器用 Item 不用 Row：与 FormatSelect
    // 同两条理由（Control 不按 z 排两部分；Row 隐式宽环会把摘要饿成 0）。
    contentItem: Item {
        implicitWidth: summaryText.implicitWidth + Theme.space1 + chevronGlyph.implicitWidth
        implicitHeight: Theme.controlHeight

        Text {
            id: summaryText

            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - chevronGlyph.width - Theme.space1
            height: control.height
            text: control.text
            color: Theme.fgDefault
            font.pixelSize: Theme.fontSizeBody
            font.weight: Theme.fontWeightRegular
            font.contextFontMerging: true
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.lineHeightBody
        }

        Text {
            id: chevronGlyph

            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            height: control.height
            text: Theme.iconChevronDown
            color: Theme.fgMuted
            font.family: Theme.fontFamilyIcon
            font.pixelSize: Theme.fontSizeMeta
            verticalAlignment: Text.AlignVCenter
        }
    }

    background: ControlSurface {
        implicitHeight: Theme.controlHeight
        cornerRadius: Theme.radiusMd
        fill: Theme.transparent
        fillHover: Theme.buttonInvisibleBgHover
        fillActive: Theme.buttonInvisibleBgActive
        edge: Theme.borderTransparent
        hovered: control.hovered
        pressed: control.down
        interactive: true
        focused: control.visualFocus
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    // 弹层几何照 ComboBox 弹层契约（票 19/04）：左对齐、贴不下翻到上方、上下边距 space2、
    // 宽度兜住最宽语言项与可读下限（「葡萄牙语（巴西） (pt-BR)」比盒面摘要宽得多）。
    T.Popup {
        id: subtitlePopup

        readonly property real controlBottomInWindow: control.Window
            ? control.mapToItem(control.Window.contentItem, 0, control.height).y : 0
        readonly property bool fitsBelow: !control.Window
            || controlBottomInWindow + Theme.space1 + height
               <= control.Window.height - bottomMargin

        x: 0
        y: fitsBelow ? control.height + Theme.space1 : -height - Theme.space1
        width: Math.min(Math.max(control.width, Theme.selectPopupMinWidth,
                                 widestItem.implicitWidth + Theme.space2 + Theme.indicatorSize
                                     + Theme.space2 + leftPadding + rightPadding),
                        control.Window ? control.Window.width - Theme.space4 * 2
                                       : Number.POSITIVE_INFINITY)
        implicitHeight: Math.min(popupList.implicitHeight + topPadding + bottomPadding,
                                 control.Window ? control.Window.height - topMargin - bottomMargin
                                                : Number.POSITIVE_INFINITY)
        topMargin: Theme.space2
        bottomMargin: Theme.space2
        padding: Theme.space1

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

        onAboutToShow: {
            popupList.currentIndex = 0
            // 提示与弹层同 y 开：弹层开着时提示盖住第一项（v0.3 票 02 真窗口抓到）。
            hintDelay.stop()
            hint.visible = false
        }

        // 最宽项的度量：勾槽 + 文字 + 内衬，FontMetrics 与 delegate 同一套字体。
        Text {
            id: widestItem
            visible: false
            font.pixelSize: Theme.fontSizeBody
            font.weight: Theme.fontWeightRegular
            font.contextFontMerging: true
            text: {
                let widest = "";
                let width = 0;
                for (let i = 0; i < control.labels.length; ++i) {
                    const w = widestMetrics.advanceWidth(control.labels[i]);
                    if (w > width) {
                        width = w;
                        widest = control.labels[i];
                    }
                }
                return widest;
            }
        }
        FontMetrics {
            id: widestMetrics
            font.pixelSize: Theme.fontSizeBody
            font.weight: Theme.fontWeightRegular
            font.contextFontMerging: true
        }

        contentItem: ListView {
            id: popupList

            clip: true
            implicitHeight: contentHeight
            model: subtitlePopup.visible ? control.labels : null
            currentIndex: 0
            highlightMoveDuration: 0

            T.ScrollBar.vertical: ScrollBar {}

            delegate: Basic.ItemDelegate {
                id: langItem

                required property int index
                required property var modelData

                readonly property bool isChecked: control.checkedLanguages[index] === true

                width: ListView.view.width
                height: Theme.controlHeight
                hoverEnabled: true
                highlighted: popupList.currentIndex === index
                font.pixelSize: Theme.fontSizeBody
                font.weight: Theme.fontWeightRegular
                font.contextFontMerging: true
                // 勾槽照 MenuItem：左边距留一格，勾画在里面，文字左边界对齐。
                leftPadding: Theme.space2 + Theme.indicatorSize
                rightPadding: Theme.space2
                verticalPadding: Theme.space1

                // 多选：点击只递信号，不关弹层（关只由外点 / Esc 触发）。
                onClicked: control.languageToggled(index, !isChecked)
                // 焦点落在 delegate 上时 Esc 要能关弹层（真窗口实测：默认 closePolicy
                // 的 Escape 路在焦点位于项上时不生效）。
                Keys.onEscapePressed: subtitlePopup.close()

                contentItem: Text {
                    text: langItem.modelData
                    font: langItem.font
                    color: Theme.fgDefault
                    verticalAlignment: Text.AlignVCenter
                    lineHeightMode: Text.FixedHeight
                    lineHeight: Theme.lineHeightBody
                    elide: Text.ElideRight
                }

                indicator: Text {
                    x: Theme.space2
                    y: langItem.topPadding + (langItem.availableHeight - height) / 2
                    width: Theme.indicatorSize
                    height: Theme.lineHeightBody
                    visible: langItem.isChecked
                    text: langItem.isChecked ? Theme.iconCheck : ""
                    font.family: Theme.fontFamilyIcon
                    font.pixelSize: Theme.fontSizeMeta
                    color: Theme.fgDefault
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                background: Rectangle {
                    radius: Theme.radiusSm
                    // 勾着是持久底色（照 MenuItem checked treatment）；高亮走叠加层淡入。
                    color: langItem.isChecked ? Theme.accentMuted : Theme.transparent

                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.radiusSm
                        color: langItem.down ? Theme.buttonInvisibleBgActive : Theme.rowHover
                        opacity: langItem.down || langItem.highlighted ? 1 : 0

                        Behavior on opacity {
                            NumberAnimation { duration: Theme.durationFast; easing.bezierCurve: Theme.easingBezier }
                        }
                    }
                }
            }
        }

        background: Rectangle {
            radius: Theme.radiusLg
            color: Theme.canvasDefault
            border.width: Theme.borderWidth
            border.color: Theme.borderDefault
        }
    }

    ToolTip {
        id: hint

        text: qsTr("点击打开字幕菜单")
        x: 0
        y: control.height + Theme.space1
    }

    // 悬停半秒才出提示（平台惯例 500ms，与 FormatSelect 同款）。
    Timer {
        id: hintDelay

        interval: 500
        onTriggered: hint.visible = true
    }

    onHoveredChanged: {
        if (hovered && !subtitlePopup.visible) {
            hintDelay.restart()
        } else {
            hintDelay.stop()
            hint.visible = false
        }
    }
}