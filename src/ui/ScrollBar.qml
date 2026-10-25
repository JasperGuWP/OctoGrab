import QtQuick
import QtQuick.Templates as T
import QtQuick.Controls.Basic as Basic

Basic.ScrollBar {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    padding: Theme.space1
    visible: control.policy !== T.ScrollBar.AlwaysOff
    minimumSize: orientation === Qt.Horizontal ? height / width : width / height

    contentItem: Rectangle {
        implicitWidth: Theme.scrollBarThickness - Theme.space1 * 2
        implicitHeight: Theme.scrollBarThickness - Theme.space1 * 2
        radius: Theme.radiusFull
        // 滑块静置取 fg.disabled，悬停与拖动加深到 fg.muted——中性色里没有更合适的档位。
        color: control.pressed || control.hovered ? Theme.fgMuted : Theme.fgDisabled
        // 自动隐藏只动 opacity：ui.md 不允许对布局属性补间。
        opacity: control.policy === T.ScrollBar.AlwaysOn || control.hovered
                 || (control.active && control.size < 1.0) ? 1 : 0

        Behavior on opacity {
            NumberAnimation { duration: Theme.durationBase; easing.bezierCurve: Theme.easingBezier }
        }
    }
}
