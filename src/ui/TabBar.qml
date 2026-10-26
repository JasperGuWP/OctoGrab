import QtQuick
import QtQuick.Controls.Basic as Basic

// 分类 tab 栏（ui.md 基础层）。按钮部分用同目录的 TabButton。
//
// 底（canvas.subtle + 下沿 1px 边框）不由这里画，由使用方的容器画：tab 行通常和搜索框
// 共用一条底，控件自己再画一遍就是同一片 canvas.subtle 画两次、搜索框那一段还缺底。
// 所以直接用 TabBar 时记得给它一个带底的容器，裸用会是透明的。
//
// leftPadding 取 space1：TabButton 自己有 space3 的水平内边距，加起来正好 space4，
// 第一个 tab 的文字与条目行的缩略图左边界对齐（都是 space4）。
Basic.TabBar {
    id: control

    implicitHeight: Theme.controlHeight
    spacing: Theme.space1
    leftPadding: Theme.space1
    rightPadding: Theme.space1
}
