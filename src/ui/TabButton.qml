import QtQuick
import QtQuick.Controls.Basic as Basic

// tab 栏的按钮部分，与 TabBar 同属基础层（ui.md 组件清单里 TabBar 那一行的内部件，
// 与 ControlSurface / FocusRing 同类：不给票面直接用）。
Basic.TabButton {
    id: control

    // Basic 的 TabBar 用一个 ListView 摆 tab，实测窗口一撑开它就把不足一屏的 tab
    // 均分拉宽（四个 tab 各占四分之一，选中指示条变成 250px 宽的蓝条）。
    // 显式把宽度钉在自己的隐式宽上，ListView 就只剩定位的份。
    implicitWidth: Math.max(Theme.hitAreaToolbar,
                            implicitContentWidth + leftPadding + rightPadding)
    width: implicitWidth
    implicitHeight: Theme.controlHeight
    horizontalPadding: Theme.space3
    verticalPadding: Theme.space1

    font.family: Theme.fontFamilyUi
    font.pixelSize: Theme.fontSizeBody
    // 选中靠颜色差（accent.fg vs fg.muted）加 600，不靠更粗：中文不用 700。
    font.weight: control.checked ? Theme.fontWeightSemibold : Theme.fontWeightRegular
    font.contextFontMerging: true

    contentItem: Text {
        text: control.text
        font: control.font
        color: !control.enabled ? Theme.fgDisabled
               : control.checked ? Theme.accentFg
               : Theme.fgMuted
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.lineHeightBody
        elide: Text.ElideRight
    }

    background: ControlSurface {
        implicitHeight: Theme.controlHeight
        cornerRadius: 0
        fill: Theme.transparent
        fillHover: Theme.buttonInvisibleBgHover
        fillActive: Theme.buttonInvisibleBgActive
        edge: Theme.borderTransparent
        // 选中项不叠悬停底：它已经有指示条与 accent 字色，再叠一层底会让人以为还能再选一次。
        hovered: control.hovered && !control.checked
        pressed: control.down
        interactive: control.enabled
        focused: control.visualFocus

        // 选中指示条：下沿一条 accent.emphasis。只动 opacity，不做位移补间——
        // 契约不允许对布局属性补间，而且指示条滑过去会让"点了哪个 tab"和"高亮哪个 tab"对不上。
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: Theme.tabIndicatorThickness
            color: Theme.accentEmphasis
            opacity: control.checked ? 1 : 0

            Behavior on opacity {
                NumberAnimation { duration: Theme.durationBase; easing.bezierCurve: Theme.easingBezier }
            }
        }
    }
}
