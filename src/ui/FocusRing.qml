import QtQuick

// 焦点环：2px 描边 + 2px 外偏移。外扩量在这里一次算清——描边画在自身边界内侧，
// 所以要外扩 offset + width 才留得出那 2px 缝隙，圆角也要同样加上去才与宿主同心。
//
// 绝不用"聚焦时把控件边框加粗"表达焦点：那会在 Tab 导航时让内容抖动，
// 搜索框加粗边框还会顶歪同行布局（ui.md「边框统一 1px」）。
//
// 用法：anchors.fill 到被聚焦的那块背景上，visible 绑到 control.visualFocus
// （文本框那类点一下就该显环的用 activeFocus）。
Rectangle {
    property real cornerRadius: Theme.radiusMd

    anchors.margins: -(Theme.focusRingOffset + Theme.focusRingWidth)
    radius: cornerRadius + Theme.focusRingOffset + Theme.focusRingWidth

    color: Theme.transparent
    border.width: Theme.focusRingWidth
    border.color: Theme.accentFg
}
