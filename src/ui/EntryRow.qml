import QtQuick

// 条目行（ui.md「条目行的密度」：单档，行高 64、缩略图 96×54）。
// 领域数据一律以属性传进来，组件不认识模型也不认识后端：票 03 从库条目喂、票 05 从批量结果喂，
// 用的都是同一组属性。
Item {
    id: row

    property string title
    property string author
    property string durationText
    property string sizeText
    property string resolutionText
    property url thumbnailSource
    // 五个取值来自 EntryListModel 的 downloadState 角色：
    // pending / queued / downloading / library / failed。
    property string downloadState: "pending"
    // <0 表示没有可显示的进度，缩略图下沿那条 overlay 就不画。
    property real progress: -1
    property string speedText
    property string backendName
    property bool watermarkFree: false
    // 覆盖（ui.md 屏幕骨架 2）：还没入库时出处那一格能点，就地展开下拉换后端。
    // choices 少于两个就没有可选的，那一格退回票 02 的静态芯片。
    property var backendChoices: []
    property int backendChoiceIndex: 0
    // 回退穷尽之后的失败原因。适配器翻译好的两句话，行上原样显示（ui.md 反馈三级：内联）。
    property string failureReason
    // 批量勾选（票 05）。selectable 为假的行不画方块、只留白占位：库条目是既成事实，
    // 排队与下载中的行已经在这一次批量里了（理由见 EntryListModel::isSelectable）。
    property bool selectable: false
    property bool selected: false

    signal downloadClicked()
    signal playClicked()
    signal openFolderClicked()
    signal removeClicked()
    // 票 04：用户在出处那一格换选了后端。递下标而不是后端名——名字是显示用的，认后端靠 id。
    signal backendChoiceSelected(int choice)
    signal selectionToggled(bool selected)

    readonly property bool queued: downloadState === "queued"
    readonly property bool downloading: downloadState === "downloading"
    readonly property bool inLibrary: downloadState === "library"
    readonly property bool failed: downloadState === "failed"
    // 已经在路上（排队或下载中）：行尾那一格说的是进度，不再是一颗能点的下载按钮。
    readonly property bool onItsWay: queued || downloading
    readonly property bool hovered: hoverHandler.hovered

    // 元数据的数值列。固定列宽、列内右对齐，两个数值列才会在行与行之间对齐。
    component MetricColumn: Text {
        width: Theme.metadataColumnWidth
        horizontalAlignment: Text.AlignRight
        color: Theme.fgMuted
        font.family: Theme.fontFamilyUi
        font.pixelSize: Theme.fontSizeMeta
        font.weight: Theme.fontWeightRegular
        font.contextFontMerging: true
        font.features: Theme.fontFeaturesTabular
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.lineHeightMeta
        elide: Text.ElideRight
    }

    implicitHeight: Theme.entryRowHeight

    // 失败行的底走 danger.muted——ui.md 状态色表里给这个 token 定的用处就是它。
    // 声明在悬停层之前，所以悬停仍然盖得住它。
    Rectangle {
        anchors.fill: parent
        color: Theme.dangerMuted
        visible: row.failed
    }

    // 悬停底色。ui.md 专门为条目行立了 row.hover，不借按钮的 invisible-bg。
    Rectangle {
        anchors.fill: parent
        color: Theme.rowHover
        opacity: row.hovered ? 1 : 0

        Behavior on opacity {
            NumberAnimation { duration: Theme.durationFast; easing.bezierCurve: Theme.easingBezier }
        }
    }

    // 行分隔线用 border.muted：比控件边框浅一档，通栏列表里才不至于画成一张表格。
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Theme.borderWidth
        color: Theme.borderMuted
    }

    HoverHandler {
        id: hoverHandler
    }

    // 勾选框在最左，命中区 24、方块 16，占位常驻（ui.md 条目行的密度）。
    // 不可勾的行整块不出现，但占位还在：行的左边界不会随行的状态左右跳。
    CheckBox {
        id: selectionBox

        anchors.left: parent.left
        anchors.leftMargin: Theme.space2
        anchors.verticalCenter: parent.verticalCenter
        visible: row.selectable
        checked: row.selected
        // 未勾选时只留白占位，悬停或键盘聚焦才把方块放出来。
        indicatorRevealed: checked || hovered || activeFocus
        onClicked: row.selectionToggled(checked)
    }

    Thumbnail {
        id: thumbnail

        // 勾选框的占位是固定的一段（命中区 24 + 左间距 8），不可勾的行也留着：
        // 两种行的缩略图与文字列起点必须一致，否则「已处理」与「待下载」混在一起时左右晃。
        anchors.left: parent.left
        anchors.leftMargin: Theme.space4 + Theme.hitAreaIcon + Theme.space2
        anchors.verticalCenter: parent.verticalCenter
        source: row.thumbnailSource
        durationText: row.durationText
        progress: row.downloading ? row.progress : -1
    }

    // 右侧动作区。ui.md：下载中时这一格临时换成速度文字，不同时出现两套动作。
    Row {
        id: actionArea

        anchors.right: parent.right
        anchors.rightMargin: Theme.space4
        anchors.verticalCenter: parent.verticalCenter
        height: Theme.controlHeight
        spacing: Theme.space2

        // 库条目的三个动作。不做「悬停才显形」：契约要求键盘聚焦到该行时动作必须常驻显形，
        // 常驻是这条要求唯一不会失手的实现，而三枚 24px 图标也占不了多少横向空间。
        IconButton {
            glyph: Theme.iconPlay
            text: qsTr("播放")
            visible: row.inLibrary
            onClicked: row.playClicked()
        }

        IconButton {
            glyph: Theme.iconFolder
            text: qsTr("打开所在位置")
            visible: row.inLibrary
            onClicked: row.openFolderClicked()
        }

        IconButton {
            glyph: Theme.iconDelete
            text: qsTr("删除")
            danger: true
            visible: row.inLibrary
            onClicked: row.removeClicked()
        }

        Button {
            id: downloadButton

            role: Button.Primary
            // 三种文案共用一个按钮、位置与尺寸都不动（ui.md：不换图标位置）：
            // 待下载是「下载」，失败之后同一个按钮就是「重试」，排队中是禁用进行时。
            text: row.failed ? qsTr("重试")
                               : row.queued ? qsTr("排队中…") : qsTr("下载")
            height: Theme.controlHeight
            enabled: !row.queued
            visible: !row.downloading && !row.inLibrary
            onClicked: row.downloadClicked()
        }

        Text {
            id: speedLabel

            height: Theme.controlHeight
            text: row.speedText
            visible: row.downloading
            color: Theme.fgMuted
            font.family: Theme.fontFamilyUi
            font.pixelSize: Theme.fontSizeBody
            font.weight: Theme.fontWeightRegular
            // 速度是数字列，等宽字形才不会每跳一次数字就晃一下。
            font.features: Theme.fontFeaturesTabular
            verticalAlignment: Text.AlignVCenter
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.lineHeightBody
        }
    }

    Column {
        id: textColumn

        anchors.left: thumbnail.right
        anchors.leftMargin: Theme.space3
        anchors.right: actionArea.left
        anchors.rightMargin: Theme.space3
        anchors.verticalCenter: parent.verticalCenter
        spacing: 0

        Text {
            id: titleLabel

            width: textColumn.width
            text: row.title
            // 已处理 = 整行降到 fg.muted（ui.md 条目行的密度）。这一行上只有标题是
            // fg.default，作者、数值列与出处徽章本来就是 fg.muted，所以「整行降」落到
            // 实现上就是这一处换色——不给整行套 opacity：那会把已处理徽章的底与字
            // 一起冲淡，而契约要求那个徽章是看得见的标记。
            // 不划线、不加边框：12px 中文划掉会糊成一条线。
            color: row.inLibrary ? Theme.fgMuted : Theme.fgDefault
            font.family: Theme.fontFamilyUi
            font.pixelSize: Theme.fontSizeBody
            font.weight: Theme.fontWeightRegular
            font.contextFontMerging: true
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.lineHeightBody
            elide: Text.ElideRight
        }

        // 元数据行：作者左对齐吃剩余宽度，右端一簇（已处理徽章 + 数值列 + 出处徽章）钉在最右
        // （ui.md 屏幕骨架 5 与条目行的密度：超宽屏靠固定列位扫读，徽章不跟在文字后面漂）。
        // 列自带边界，所以这一行不用「·」分隔；缺的字段整格留空，不写「未知」。
        Item {
            id: metadataRow

            width: textColumn.width
            height: Theme.lineHeightMeta

            // Row 会跳过不可见的子项，所以已处理徽章隐去时不会在数值列右边留一个空洞。
            Row {
                id: rightCluster

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space2

                // 已处理徽章：12px 字、neutral.emphasis 底（ui.md 状态色表给这个 token 定的
                // 用处就是它）。它说的是「这一条已经在库里」，与出处徽章说的「由谁下的」是两件事。
                Rectangle {
                    id: processedChip

                    width: processedLabel.implicitWidth + Theme.space2 * 2
                    height: Theme.lineHeightMeta
                    radius: Theme.radiusSm
                    color: Theme.neutralEmphasis
                    visible: row.inLibrary

                    Text {
                        id: processedLabel

                        anchors.centerIn: parent
                        text: qsTr("已处理")
                        color: Theme.fgOnEmphasis
                        font.family: Theme.fontFamilyUi
                        font.pixelSize: Theme.fontSizeMeta
                        font.weight: Theme.fontWeightRegular
                        font.contextFontMerging: true
                        lineHeightMode: Text.FixedHeight
                        lineHeight: Theme.lineHeightMeta
                    }
                }

                MetricColumn {
                    text: row.sizeText
                }

                MetricColumn {
                    text: row.resolutionText
                }

                ProvenanceBadge {
                    id: provenanceBadge

                    backendName: row.backendName
                    watermarkFree: row.watermarkFree
                    choices: row.backendChoices
                    choiceIndex: row.backendChoiceIndex
                    onChoiceSelected: function (index) {
                        row.backendChoiceSelected(index)
                    }
                }
            }

            Text {
                id: authorLabel

                anchors.left: parent.left
                anchors.right: rightCluster.left
                anchors.rightMargin: Theme.space2
                anchors.verticalCenter: parent.verticalCenter
                text: row.author
                color: Theme.fgMuted
                font.family: Theme.fontFamilyUi
                font.pixelSize: Theme.fontSizeMeta
                font.weight: Theme.fontWeightRegular
                font.contextFontMerging: true
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.lineHeightMeta
                elide: Text.ElideRight
            }
        }

        // 失败原因占第三行：12px 字 / 16px 行高，三行合计 52px，仍在 64px 的行高里，
        // 所以行高不变、密度档不变。就地显示而不是走 toast——契约要求「可读原因 + 一键重试」
        // 留在原地。原因是适配器翻译好的两句话，这里原样显示，不拼后端原文。
        Text {
            id: failureLabel

            width: textColumn.width
            visible: row.failed && row.failureReason.length > 0
            text: row.failureReason
            color: Theme.dangerFg
            font.family: Theme.fontFamilyUi
            font.pixelSize: Theme.fontSizeMeta
            font.weight: Theme.fontWeightRegular
            font.contextFontMerging: true
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.lineHeightMeta
            elide: Text.ElideRight
        }
    }
}
