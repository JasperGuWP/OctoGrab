import QtQuick
import QtQuick.Window
import QtQuick.Templates as T
import QtQuick.Controls.Basic as Basic

// 就地展开的菜单（ui.md 基础层）。票 04 用它做「出处那一格换后端」：那是选择型，但不是常驻
// 控件——ComboBox 会把一个 32px 高、200px 宽的边框盒子塞进 64px 的条目行里，而控件高度与
// 隐式宽是跨票不变的尺寸档，所以就地弹出的这一层只能由 Menu 承担。
//
// 分层同样不出阴影：1px border.default + canvas.default 底（ui.md「阴影」一节的实测记录）。
Basic.Menu {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             contentHeight + topPadding + bottomPadding)

    margins: 0
    overlap: 1
    padding: Theme.space1

    // 进出走 base 的 opacity 淡入淡出，不做 scale：弹出层一出现就是瞄准目标，
    // 把命中几何放进补间里等于让用户瞄一个正在动的靶。对话框敢缩是因为它大
    // （400px 缩 2% 是 8px 位移，看得见），且没人会在进场那 240ms 里瞄它的按钮。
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

    font.family: Theme.fontFamilyUi
    font.pixelSize: Theme.fontSizeBody
    font.weight: Theme.fontWeightRegular
    font.contextFontMerging: true

    // 指到本模块自己的 MenuItem：Basic 的默认 delegate 配的是 palette，与 Theme 是两套来源。
    delegate: MenuItem {}

    contentItem: ListView {
        implicitHeight: contentHeight
        model: control.contentModel
        interactive: Window.window
                     ? contentHeight + control.topPadding + control.bottomPadding > control.height
                     : false
        clip: true
        currentIndex: control.currentIndex
        // 高亮跟随鼠标，不做位移补间：补间会让「点哪一项」与「高亮哪一项」对不上
        // （与 ComboBox 的下拉同一条理由）。
        highlightMoveDuration: 0

        T.ScrollBar.vertical: ScrollBar {}
    }

    // 宽度下限走控件隐式宽那一档：ListView 的 implicitWidth 是 0（它的项宽由视图自己给，
    // 不往上报），菜单的宽只能由背景兜住——Qt 自己的 Basic Menu 也是这么干的。
    // 项会拉伸到视图宽，于是勾与文字左边界对齐、选中底铺满一整行，正是菜单该有的样子。
    background: Rectangle {
        implicitWidth: Theme.controlImplicitWidth
        radius: Theme.radiusLg
        color: Theme.canvasDefault
        border.width: Theme.borderWidth
        border.color: Theme.borderDefault
    }
}
