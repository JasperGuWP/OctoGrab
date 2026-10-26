import QtQuick

// 空态（领域层，票 03 建）：空库 / 空搜索结果 / 这个分类下没有条目。
//
// 标题走 24px 档——契约里 24 只给空态与关于页标题。
// 文案由使用方给，格式照契约「<出了什么>。<你可以怎么办>」，两句封顶。
Item {
    id: emptyState

    property string title
    property string hint

    implicitHeight: column.implicitHeight + Theme.space6 * 2

    Column {
        id: column

        anchors.centerIn: parent
        width: parent.width - Theme.space6 * 2
        spacing: Theme.space2

        Text {
            width: column.width
            text: emptyState.title
            color: Theme.fgDefault
            font.family: Theme.fontFamilyUi
            font.pixelSize: Theme.fontSizeDisplay
            font.weight: Theme.fontWeightSemibold
            font.contextFontMerging: true
            horizontalAlignment: Text.AlignHCenter
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.lineHeightDisplay
            wrapMode: Text.Wrap
        }

        Text {
            width: column.width
            text: emptyState.hint
            visible: text.length > 0
            color: Theme.fgMuted
            font.family: Theme.fontFamilyUi
            font.pixelSize: Theme.fontSizeBody
            font.weight: Theme.fontWeightRegular
            font.contextFontMerging: true
            horizontalAlignment: Text.AlignHCenter
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.lineHeightBody
            wrapMode: Text.Wrap
        }
    }
}
