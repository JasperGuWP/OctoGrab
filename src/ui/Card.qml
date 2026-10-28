import QtQuick

// ui.md「基础层」的 Card：标准卡片底。
//
// 分层不出阴影，两个主题都是（ui.md 阴影一节记了 MultiEffect 在本机画不出阴影的实测结论），
// 所以层级全靠 canvas.subtle 与窗口底 canvas.default 的那一档亮度差，再加 1px border.default。
// 圆角用 radius.md（6）——radius.lg 是对话框那一档。
Rectangle {
    id: card

    // 内容到卡片边的距离。取间距六档里的值，不要在用它的地方写别的数字。
    property real padding: Theme.space4

    radius: Theme.radiusMd
    color: Theme.canvasSubtle
    border.width: Theme.borderWidth
    border.color: Theme.borderDefault

    // 卡片不替使用者决定布局：这里只给一个已经带好内边距的容器，
    // 里面放 ColumnLayout 还是 GridLayout 由使用方决定。高度也交给使用方——
    // 卡片里可能有异步才出现的段落（环境检测的逐项结论），替它算 implicitHeight 会算错。
    default property alias content: holder.data

    Item {
        id: holder

        anchors.fill: parent
        anchors.margins: card.padding
    }
}
