import QtQuick
import QtQuick.Controls.Basic as Basic

// Menu 的条目部分，同属基础层内部件（与 TabButton 之于 TabBar 一个关系）：
// 要菜单就写 Menu 里放 MenuItem，不单独拿 MenuItem 当普通按钮用。
//
// 勾不用 Basic 的 check.png：那张图跟 palette 配色，与 Theme 是两套来源，
// 深色主题下会是深色勾压在深色底上。走图标字体的勾，颜色自己给。
Basic.MenuItem {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    // 下拉项与 ComboBox 的下拉项同高（控件高度档 32）：同一个「就地展开的列表」，
    // 两种行高会让两处的扫读手感对不上。
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding,
                             implicitIndicatorHeight + topPadding + bottomPadding,
                             Theme.controlHeight)

    // 可勾选的项给勾留出一格左边距：勾画在这段里，文字从它之后起，
    // 于是一组里勾与不勾的项文字左边界对齐。
    leftPadding: Theme.space2 + (control.checkable ? Theme.indicatorSize : 0)
    // 带子菜单的项（票 22）给右箭头留一格：文字在箭头左边省略，不压到箭头上。
    // 认 subMenu 不认 menu：menu 是「装着这一项的那个菜单」，每一项都有；
    // subMenu 才是「这一项展开的子菜单」（Menu 的 contentData 收到子 Menu 时挂上）。
    rightPadding: Theme.space2 + (control.subMenu ? Theme.indicatorSize + Theme.space1 : 0)
    verticalPadding: Theme.space1
    spacing: Theme.space2

    font.pixelSize: Theme.fontSizeBody
    font.weight: Theme.fontWeightRegular
    font.contextFontMerging: true

    // Basic 默认的箭头 indicator 是 palette 配色的 png（与 Theme 两套来源），且与下面
    // 自补的 E76C 箭头叠成双箭头（票 22 真窗口抓到）：置空，箭头只走 background 里那枚。
    arrow: Item {}

    contentItem: Text {
        text: control.text
        font: control.font
        color: control.enabled ? Theme.fgDefault : Theme.fgDisabled
        horizontalAlignment: Text.AlignLeft
        verticalAlignment: Text.AlignVCenter
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.lineHeightBody
        elide: Text.ElideRight
    }

    indicator: Text {
        x: Theme.space2
        y: control.topPadding + (control.availableHeight - height) / 2
        width: Theme.indicatorSize
        height: Theme.lineHeightBody
        visible: control.checked
        // 没勾的时候文字留空：字形本身有宽度，留着会把不可勾选的项也顶出一格左边距。
        text: control.checked ? Theme.iconCheck : ""
        font.family: Theme.fontFamilyIcon
        font.pixelSize: Theme.fontSizeMeta
        color: Theme.fgDefault
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }

    background: Rectangle {
        id: menuSurface

        radius: Theme.radiusSm
        // 选中是持久底色，留在底上；瞬时的按下/高亮走叠加层淡入，不直接换 color
        // （ui.md「动效」：叠加层是本仓既有的唯一做法，菜单项曾绕开它）。
        color: control.checked ? Theme.accentMuted : Theme.transparent

        Rectangle {
            id: menuOverlay

            anchors.fill: parent
            radius: Theme.radiusSm
            // 按下 > 高亮，与 ComboBox 的下拉项同一套取值。
            color: control.down ? Theme.buttonInvisibleBgActive : Theme.buttonInvisibleBgHover
            opacity: control.down || control.highlighted ? 1 : 0

            Behavior on opacity {
                NumberAnimation { duration: Theme.durationFast; easing.bezierCurve: Theme.easingBezier }
            }
        }

        readonly property alias overlay: menuOverlay

        // 子菜单箭头（票 22）：Basic 的默认箭头 indicator 被上面的勾覆写占了，这里自己
        // 补一个右向箭头，只在带子菜单的项上画（subMenu 非空）。
        // 画在 background 里：contentItem 的文字按 rightPadding 让位，不会压到它。
        Text {
            visible: control.subMenu !== null
            anchors.right: parent.right
            anchors.rightMargin: Theme.space2
            anchors.verticalCenter: parent.verticalCenter
            text: Theme.iconChevronRight
            font.family: Theme.fontFamilyIcon
            font.pixelSize: Theme.fontSizeMeta
            color: control.enabled ? Theme.fgMuted : Theme.fgDisabled
        }
    }
}
