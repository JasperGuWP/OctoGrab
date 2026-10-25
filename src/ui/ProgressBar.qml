import QtQuick
import QtQuick.Controls.Basic as Basic

Basic.ProgressBar {
    id: control

    contentItem: Item {
        id: track

        implicitWidth: Theme.controlImplicitWidth
        implicitHeight: Theme.trackHeight

        // 确定态直接绑 position，不做补间：ui.md 规定进度数值不补间，
        // 补间会让速度读数永远滞后于真实进度（票 02 的验收项是进度反馈可信）。
        Rectangle {
            width: track.width * control.position
            height: track.height
            radius: Theme.radiusFull
            color: Theme.accentEmphasis
            visible: !control.indeterminate
        }

        // 不定态：整条填充做透明度脉冲。只动 opacity，缓动与时长都取契约档——
        // 扫动块要自己发明一个周期时长，契约的三档动效里没有它的位置。
        Rectangle {
            width: track.width
            height: track.height
            radius: Theme.radiusFull
            color: Theme.accentEmphasis
            visible: control.indeterminate
            opacity: 0.4

            SequentialAnimation on opacity {
                running: control.indeterminate && control.visible
                loops: Animation.Infinite
                NumberAnimation { to: 1; duration: Theme.durationBase; easing.bezierCurve: Theme.easingBezier }
                NumberAnimation { to: 0.4; duration: Theme.durationBase; easing.bezierCurve: Theme.easingBezier }
            }
        }
    }

    background: Rectangle {
        implicitWidth: Theme.controlImplicitWidth
        implicitHeight: Theme.trackHeight
        height: Theme.trackHeight
        y: (control.height - height) / 2
        radius: Theme.radiusFull
        // ui.md 把 border.default 同时指给"进度条底槽"。
        color: Theme.borderDefault
    }
}
