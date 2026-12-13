import QtQuick
import QtQuick.Templates as T
import QtQuick.Window

// 工具条「格式」下拉（票 22，ADR-0014；v0.3 票 02 改内联文字式）：无盒底无边框、
// 统一宽取最宽候选（uniformWidth 外喂，2026-12-13 定案）、值黑字 + 钉盒内右缘的常驻灰箭头，
// 悬停/按压走 invisible 底纹（与类型/档位同款），
// 盒面显示当前选择摘要（只报封装：「保持原样」/「MP4」，编码详情在子菜单里），
// 点击 / Enter / 空格就地展开菜单，
// 菜单里两个子菜单：封装格式 ▸ / 编码格式 ▸（参考 4K Video Downloader 的形状，用户定案）。
// 容器=保持原样时编码子菜单灰掉（没有目标容器，编码无从附着）；ffmpeg 缺失或类型=音频
// 时整颗灰掉，tooltip 说原因（disabledReason 由会话叠好递进来）。
//
// 与 TierSelect 同一个分工：labels / 选中下标 / 摘要从外面喂，选择以信号递出去，
// 这一层不认识会话也不认识后端——样张页喂假数据就能画。
T.AbstractButton {
    id: control

    property var containerLabels: []
    property var codecLabels: []
    property int containerIndex: 0
    property int codecIndex: 0
    property string summary: ""
    // 工具条统一宽（2026-12-13 定案）：外面按 Theme.toolbarSelectWidth 算好喂进来，
    // 与类型/档位同宽（取三颗最宽候选）；0 = 摘要自然宽（样张不写）。
    // 多出的宽是值与箭头之间的空档（箭头钉盒内右缘，三轮定案）。
    property real uniformWidth: 0
    // 音频模式（v0.3 票 06）：类型=音频时同一颗盒子换单级四项菜单（保持原样/MP3/M4A/OGG），
    // 视频两级子菜单整体退场。盒面摘要由外面喂（音频时即当前音频格式名）。
    property bool audioMode: false
    property var audioLabels: []
    property int audioIndex: 0
    // 非空 = 盒子灰掉，tooltip 显示这句原因（与档位灰掉项的原因同一个模式）。
    property string disabledReason: ""

    // 灰掉语义走 interactive 而不是 enabled：disabled 项整棵子树收不到悬停事件
    // （显式 enabled 的子层也逃不掉，实测），原因 tooltip 就永远出不来。盒子保持
    // enabled，外观/点击/焦点全跟 interactive 走，悬停与 tooltip 才活得下来。
    readonly property bool interactive: disabledReason.length === 0

    signal containerChosen(int index)
    signal codecChosen(int index)
    signal audioChosen(int index)

    readonly property alias summaryLabel: summaryText
    readonly property alias chevron: chevronGlyph
    // 当前生效的菜单：音频模式指 audioMenu，否则指视频两级子菜单 formatMenu。
    readonly property Menu menu: audioMode ? audioMenu : formatMenu
    readonly property alias hintTooltip: hint

    text: summary
    focusPolicy: interactive ? Qt.StrongFocus : Qt.NoFocus
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding,
                            uniformWidth)
    implicitHeight: Theme.controlHeight
    leftPadding: Theme.space1
    rightPadding: Theme.space1
    verticalPadding: 0

    onClicked: if (interactive) menu.open()

    // AbstractButton 只认空格不认回车（票 19 真窗口实测），契约承诺 Enter/空格都打开。
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

    // contentItem 声明在 background 之前：Control 不按 z 排它的两部分（与 SaveLocationPath 同一条坑）。
    // 容器用 Item 不用 Row：Row 的隐式宽取自子项**实际宽**，而摘要宽又绑父宽——
    // 内联式撤掉背景 200 隐式宽后那条环会把摘要饿成 0（v0.3 票 02 样张抓到）。
    // Item 的隐式宽取自文本自然宽，环断开；省略仍有的放矢。
    contentItem: Item {
        implicitWidth: summaryText.implicitWidth + Theme.space1 + chevronGlyph.implicitWidth
        implicitHeight: Theme.controlHeight

        Text {
            id: summaryText

            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            // 箭头钉盒内右缘（2026-12-13 三轮定案）：摘要取可用宽减去箭头槽，
            // 统一宽多出的部分是值与箭头之间的空档；收缩时省略让位箭头。
            width: parent.width - chevronGlyph.width - Theme.space1
            height: control.height
            text: control.text
            color: control.interactive ? Theme.fgDefault : Theme.fgDisabled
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
            color: control.interactive ? Theme.fgMuted : Theme.fgDisabled
            font.family: Theme.fontFamilyIcon
            font.pixelSize: Theme.fontSizeMeta
            verticalAlignment: Text.AlignVCenter
        }
    }

    // 内联式透明底（v0.3 票 02）：与类型/档位同款 invisible 悬停底纹 + 焦点环。
    background: ControlSurface {
        implicitHeight: Theme.controlHeight
        cornerRadius: Theme.radiusMd
        fill: Theme.transparent
        fillHover: Theme.buttonInvisibleBgHover
        fillActive: Theme.buttonInvisibleBgActive
        edge: Theme.borderTransparent
        hovered: control.hovered && control.interactive
        pressed: control.down
        interactive: control.interactive
        focused: control.visualFocus
    }

    HoverHandler {
        cursorShape: control.interactive ? Qt.PointingHandCursor : Qt.ArrowCursor
    }

    // 弹层照 ComboBox 弹层契约（票 19 定案，SaveLocationPath 同款）：宽度铺满盒宽、
    // 左对齐、贴不下翻到上方、上下边距 space2、打开时第一项带默认高亮。
    // 盒宽窄于可读下限时弹层取下限（内联自然宽可能窄于 100），菜单项不省略。
    // 视频两级子菜单与音频单级菜单共用这套几何（两份 Menu，按 audioMode 切换生效的那份）。
    readonly property real controlBottomInWindow: control.Window
        ? control.mapToItem(control.Window.contentItem, 0, control.height).y : 0
    function menuFitsBelow(menuHeight) {
        return !control.Window
            || controlBottomInWindow + Theme.space1 + menuHeight
               <= control.Window.height - Theme.space2
    }

    Menu {
        id: formatMenu

        width: Math.max(control.width, Theme.selectPopupMinWidth)
        x: 0
        y: control.menuFitsBelow(height) ? control.height + Theme.space1 : -height - Theme.space1
        overlap: 0
        topMargin: Theme.space2
        bottomMargin: Theme.space2

        onAboutToShow: {
            currentIndex = 0
            // 提示与菜单同 y 开：菜单开着时提示盖住第一项（v0.3 票 02 真窗口抓到）。
            hintDelay.stop()
            hint.visible = false
        }

        // 子菜单是父 Menu 的直接子项（Popup 不是 QQuickItem，Menu 的 contentData 收到
        // 另一个 Menu 时会用 delegate 包一个 MenuItem 并把 subMenu 挂上去）；父项的文字
        // 取自子菜单的 title，亮灰跟随子菜单的 enabled。不能把 Menu 写在 MenuItem 里面。
        Menu {
            title: qsTr("封装格式")

            Repeater {
                model: control.containerLabels

                MenuItem {
                    required property int index
                    required property var modelData

                    text: modelData
                    checkable: true
                    checked: control.containerIndex === index
                    // 左边距走 MenuItem 默认（给勾留一格），不覆写——覆写成 space3
                    // 会把勾的槽位挤掉，勾画到文字底下（票 22 样张人审抓到）。
                    onTriggered: control.containerChosen(index)
                }
            }
        }

        Menu {
            title: qsTr("编码格式")
            // 容器=保持原样（下标 0）时编码无从附着，整条灰掉（票 22 定案）。
            enabled: control.containerIndex !== 0

            Repeater {
                model: control.codecLabels

                MenuItem {
                    required property int index
                    required property var modelData

                    text: modelData
                    checkable: true
                    checked: control.codecIndex === index
                    onTriggered: control.codecChosen(index)
                }
            }
        }
    }

    // 音频单级菜单（v0.3 票 06 定案 1）：四项「保持原样 / MP3 / M4A / OGG」，无子菜单。
    Menu {
        id: audioMenu

        width: Math.max(control.width, Theme.selectPopupMinWidth)
        x: 0
        y: control.menuFitsBelow(height) ? control.height + Theme.space1 : -height - Theme.space1
        overlap: 0
        topMargin: Theme.space2
        bottomMargin: Theme.space2

        onAboutToShow: {
            currentIndex = 0
            hintDelay.stop()
            hint.visible = false
        }

        Repeater {
            model: control.audioLabels

            MenuItem {
                required property int index
                required property var modelData

                text: modelData
                checkable: true
                checked: control.audioIndex === index
                onTriggered: control.audioChosen(index)
            }
        }
    }

    ToolTip {
        id: hint

        text: control.interactive ? qsTr("点击打开格式菜单") : control.disabledReason
        x: 0
        y: control.height + Theme.space1
    }

    // 悬停半秒才出提示（平台惯例 500ms，与 SaveLocationPath 同款）。
    Timer {
        id: hintDelay

        interval: 500
        onTriggered: hint.visible = true
    }

    onHoveredChanged: {
        if (hovered && !menu.visible) {
            hintDelay.restart()
        } else {
            hintDelay.stop()
            hint.visible = false
        }
    }
}