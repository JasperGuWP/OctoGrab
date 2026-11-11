import QtQuick
import QtQuick.Controls.Basic as Basic

// 悬停提示（ui.md 基础层，票 19 首建）。弹出层的容器底：1px border.default + canvas.default，
// 不套 ControlSurface——与 Menu 同一条理由：弹出层没有悬停/按压/焦点语义。
Basic.ToolTip {
    id: control

    padding: Theme.space2

    contentItem: Text {
        text: control.text
        color: Theme.fgDefault
        font.pixelSize: Theme.fontSizeMeta
        font.weight: Theme.fontWeightRegular
        font.contextFontMerging: true
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.lineHeightMeta
    }

    background: Rectangle {
        radius: Theme.radiusLg
        color: Theme.canvasDefault
        border.width: Theme.borderWidth
        border.color: Theme.borderDefault
    }

    // 弹出层进出走 base 档（与 Menu / ComboBox 下拉同一条家族规则），不做 scale。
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
}