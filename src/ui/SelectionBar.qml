import QtQuick
import QtQuick.Layouts

// 批量勾选后的全选与操作条（ui.md 组件归属表：票 05）。
//
// 它出现的位置在分类 tabs 与列表之间：这一条说的是「下面这批里你勾了哪些」，
// 所以跟着列表走，不挂在工具条上——工具条那三个（类型 / 档位 / 保存位置）是全局参数，
// 一次批量与一次单条下载共用。
//
// 没有可勾的行时整条不出现（一行可勾的都没有 = 整个列表都是库条目）：
// 一条永远点不动的操作条只是在占地方。
Item {
    id: bar

    // 全选那颗框的三态由外面给：可见行里全勾了 / 勾了一部分 / 一个都没勾。
    property bool allSelected: false
    property bool someSelected: false
    property int selectedCount: 0

    signal selectAllToggled(bool selected)
    signal downloadClicked()

    implicitHeight: Theme.controlHeight + Theme.space2 * 2

    // 底与列表同色，只在下沿画一条边框：这一条是列表的头，不是第二条工具条。
    Rectangle {
        anchors.fill: parent
        color: Theme.canvasDefault
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Theme.borderWidth
        color: Theme.borderDefault
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.space2
        anchors.rightMargin: Theme.space4
        spacing: Theme.space2

        CheckBox {
            id: selectAllBox

            text: qsTr("全选")
            // 三态由外面算回来，控件自己不许翻：点它的含义是「可见的都勾上 / 都取消」，
            // 半选时点一下该是全选，不是回到未选。checkable 为假就是为此——
            // 可勾的控件被点一下会自己改 checkState，那次赋值会把这条绑定打断。
            checkable: false
            checkState: bar.allSelected ? Qt.Checked
                                         : bar.someSelected ? Qt.PartiallyChecked : Qt.Unchecked
            onClicked: bar.selectAllToggled(!bar.allSelected)
        }

        Text {
            Layout.fillWidth: true
            // 0 也照实说：那时「下载所选」是灰的，一句「已选 0 条」就是它灰着的原因。
            text: qsTr("已选 %1 条").arg(bar.selectedCount)
            color: Theme.fgMuted
            font.family: Theme.fontFamilyUi
            font.pixelSize: Theme.fontSizeMeta
            font.weight: Theme.fontWeightRegular
            font.contextFontMerging: true
            // 条数是数字列，等宽字形才不会每勾一条整行就晃一下。
            font.features: Theme.fontFeaturesTabular
            verticalAlignment: Text.AlignVCenter
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.lineHeightMeta
        }

        Button {
            role: Button.Primary
            text: qsTr("下载所选")
            enabled: bar.selectedCount > 0
            onClicked: bar.downloadClicked()
        }
    }
}
