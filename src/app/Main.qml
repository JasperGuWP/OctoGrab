import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import QtQuick.Templates as T
import OctoGrab.UI

// 不 import QtQuick.Controls：它和 OctoGrab.UI 都提供 Button / TextField / ComboBox 等同名类型，
// 两个都 import 会让每一次使用都撞上二义性。窗口用 QtQuick 自己的 Window（契约不做菜单栏，
// 也就不需要 ApplicationWindow 的那几个槽），ScrollBar 的附加属性走 Templates——
// 与 src/ui/ComboBox.qml 同一个做法。
Window {
    id: window

    width: 1280
    height: 800
    visible: true
    title: qsTr("OctoGrab")
    color: Theme.canvasDefault

    // 设置页整窗替换主区（ui.md 屏幕骨架 6）：tabs 与粘贴框一起藏起来，左上出现返回。
    // 用 visible 而不是 Loader：设置页里有正在飞的下载进度与环境探针，
    // 每次进出都重建一遍会把它们打断。
    property bool settingsVisible: false

    AppSession {
        id: app
    }

    // ui.md 无障碍：Ctrl+V 聚焦粘贴框。粘贴框自己有焦点时不抢——那一下是真粘贴。
    Shortcut {
        sequence: "Ctrl+V"
        enabled: !window.settingsVisible && !urlField.activeFocus
        onActivated: urlField.forceActiveFocus()
    }

    // Ctrl+F 聚焦搜索。已经聚焦时再按一次全选，方便直接换一个新词。
    Shortcut {
        sequence: "Ctrl+F"
        enabled: !window.settingsVisible
        onActivated: {
            searchField.forceActiveFocus()
            searchField.selectAll()
        }
    }

    // ui.md 无障碍：Ctrl+, 打开设置。已经在设置页时它是返回——
    // 同一个快捷键在两页之间来回，比"进了设置页快捷键就失灵"好记。
    Shortcut {
        sequence: "Ctrl+,"
        onActivated: window.settingsVisible = !window.settingsVisible
    }

    // 设置页本身没有内容要预加载，但要在窗口根上声明，遮罩与对话框才居中在窗口内容区。
    SettingsPage {
        id: settingsPage

        anchors.fill: parent
        // 推入/推出而不是 visible 硬切（ui.md「动效」）：整页是不透明大幅面，从右边缘
        // 平移进出，主区反向让 space6 做视差；不透明对不透明，没有交叉淡入的重影。
        // z 抬到主区上面才推得动它。仍然不用 Loader：设置页里有正在飞的下载进度与
        // 环境探针，每次进出都重建一遍会把它们打断（屏幕骨架 6 的同一条理由）。
        z: 1
        enabled: window.settingsVisible
        session: app
        onBackClicked: window.settingsVisible = false

        transform: Translate {
            x: window.settingsVisible ? 0 : window.width

            Behavior on x {
                NumberAnimation { duration: Theme.durationSlow; easing.bezierCurve: Theme.easingBezier }
            }
        }
    }

    // 页面级标签。字号五档、行高五档、字体族与混排开关每条都要写一遍，
    // 所以在这个文件里收成一个内联部件。它是 Main.qml 私有的，不进 OctoGrab.UI：
    // 基础层的内部件由票 10 建，别的票不往上添。
    component MetaLabel: Text {
        color: Theme.fgMuted
        font.pixelSize: Theme.fontSizeMeta
        font.weight: Theme.fontWeightRegular
        font.contextFontMerging: true
        font.features: Theme.fontFeaturesTabular
        verticalAlignment: Text.AlignVCenter
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.lineHeightMeta
    }

    ColumnLayout {
        id: page

        anchors.fill: parent
        spacing: 0
        // 设置页推入时主区反向让 space6 做视差，换页才有方向感；主区不淡出——
        // 两页都是不透明大幅面，交叉淡入会重影。设置页开着时主区不可点也不可 Tab 进。
        enabled: !window.settingsVisible

        transform: Translate {
            x: window.settingsVisible ? -Theme.space6 : 0

            Behavior on x {
                NumberAnimation { duration: Theme.durationSlow; easing.bezierCurve: Theme.easingBezier }
            }
        }

        // ---- 粘贴入口 ----
        //
        // 常驻输入框，不是「读取剪贴板」的按钮：能就地校验、清空、改一个字符重试。
        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.space4
            spacing: Theme.space2

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.space2

                TextField {
                    id: urlField

                    Layout.fillWidth: true
                    // 票 04 起通用后端接任何 http/https 链接、抖音默认走专用后端，
                    // 所以这里不再只说 YouTube；列两个平台名反而像在限定范围。
                    placeholderText: qsTr("粘贴视频链接")
                    // 回车就是解析：所有动作都能从键盘触发。
                    onAccepted: {
                        if (resolveButton.enabled)
                            resolveButton.clicked()
                    }
                }

                Button {
                    id: resolveButton

                    role: Button.Primary
                    // 单点操作用按钮内联 loading：文字换成进行时、按钮禁用，不换图标位置。
                    text: app.resolving ? qsTr("解析中…") : qsTr("解析")
                    enabled: app.ytdlpReady && !app.resolving && urlField.text.trim().length > 0
                    onClicked: app.resolveUrl(urlField.text)
                }
            }

            // 内联提示：用户能就地修复的走内联，不用 toast（ui.md 状态与反馈）。
            // 解析失败时服务层给的是适配器翻译过的那一句；后端只是没解析出条目时是另一句；
            // 档位被可用性改掉时是 accent 那一句（票 06），所以颜色跟着 tone 走。
            // 行上的失败原因不在这里，在条目行第三行（下载失败要留在原地，不占粘贴框下面）。
            Text {
                id: noticeLabel

                Layout.fillWidth: true
                text: app.notice
                visible: app.notice.length > 0
                color: app.noticeTone === "accent" ? Theme.accentFg : Theme.dangerFg
                font.pixelSize: Theme.fontSizeMeta
                font.weight: Theme.fontWeightRegular
                font.contextFontMerging: true
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.lineHeightMeta
                wrapMode: Text.Wrap
            }
        }

        // ---- 工具条：类型 / 档位 / 保存位置 ----
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.controlHeight + Theme.space3 * 2
            color: Theme.canvasSubtle

            // 分层靠 1px border.default 与 canvas 亮度差，不出阴影（ui.md 阴影一节）。
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: Theme.borderWidth
                color: Theme.borderDefault
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.space4
                anchors.rightMargin: Theme.space4
                spacing: Theme.space2

                MetaLabel {
                    text: qsTr("类型")
                }

                // 档位下拉（TierSelect 归票 06）。选中项以会话为准而不是控件自己记着：
                // 粘进来的链接换了一个后端，灰掉的档会被改到能用的那一个上，
                // 原因就在下拉里那一项后面（ui.md 的 fg.disabled 那一档用色）。
                TierSelect {
                    labels: app.mediaTypeLabels
                    reasons: app.mediaTypeReasons
                    selected: app.mediaTypeIndex
                    onChosen: function (index) { app.setMediaType(index) }
                }

                MetaLabel {
                    text: qsTr("档位")
                    Layout.leftMargin: Theme.space3
                }

                TierSelect {
                    labels: app.qualityTierLabels
                    reasons: app.qualityReasons
                    selected: app.qualityTierIndex
                    onChosen: function (index) { app.setQualityTier(index) }
                }

                // 保存位置是只读值；yt-dlp 路径不在工具条显示——设置页状态卡有「现在生效的是」，
                // 摆在这里只是多一条没人读的路径。留下的是缺 yt-dlp 的内联提示：
                // 找不到时解析按钮直接禁用，没有这一行就没人解释为什么。
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.space2

                    MetaLabel {
                        text: qsTr("保存位置")
                        Layout.leftMargin: Theme.space3
                        Layout.alignment: Qt.AlignRight
                    }

                    MetaLabel {
                        Layout.fillWidth: true
                        text: app.libraryDirectory
                        // 路径用等宽族（ui.md 字体表），中间省略：两头都比中段有信息。
                        font.family: Theme.fontFamilyMono
                        elide: Text.ElideMiddle
                    }

                    MetaLabel {
                        Layout.fillWidth: true
                        visible: !app.ytdlpReady
                        text: qsTr("未找到。到设置页下载一份，或指定 yt-dlp.exe 的位置。")
                        color: Theme.severeFg
                        elide: Text.ElideMiddle
                    }

                    // 「解析后自动下载」常驻勾选框（票 16，ui.md 屏幕骨架 9）。摆在保存位置之后、
                    // 微信芯片之前。它是单条链接一步下载唯一的开关，也是它唯一的逃生门——关掉，
                    // 单视频行上「出处」那一格的覆盖入口才回得来。用 CheckBox 不用 Switch（理由见 ui.md）。
                    CheckBox {
                        Layout.alignment: Qt.AlignVCenter
                        Layout.leftMargin: Theme.space3
                        // 工具条按钮那一档的命中区下限（ui.md 无障碍：32×32）。CheckBox 自己的
                        // implicitHeight 走图标按钮那一档（24），在工具条上撑到 32 才够点。
                        Layout.preferredHeight: Theme.hitAreaToolbar
                        text: qsTr("解析后自动下载")
                        checked: app.autoDownload
                        onToggled: app.setAutoDownload(checked)
                    }

                    // 微信代理的常驻芯片（ui.md 屏幕骨架 7）。系统代理会被别的程序改掉，
                    // 所以它一直可见；点进去落到设置页的微信状态卡（第三张），起停在那儿做
                    //（要过提权确认，工具条上放不下那一层）。
                    ProxyChip {
                        Layout.alignment: Qt.AlignVCenter
                        Layout.leftMargin: Theme.space3
                        stateLabel: app.proxyStateLabel
                        tone: app.proxyStateTone
                        onClicked: {
                            window.settingsVisible = true
                            settingsPage.revealBackendCard(2)
                        }
                    }

                    // 设置入口（spec 主窗口形态）。ui.md 不做菜单栏，所以它挂在工具条右端。
                    // 契约里的 ToolTip 还没建，图标按钮暂时只有字形；键盘那条路是 Ctrl+,。
                    IconButton {
                        Layout.alignment: Qt.AlignVCenter
                        glyph: Theme.iconSettings
                        onClicked: window.settingsVisible = true
                    }
                }
            }
        }

        // ---- 分类 tabs 与搜索 ----
        //
        // 六个分类（spec 故事 19）。播放列表与频道曾被票 03 撤下（那时 sidecar 里没有
        // 合集信息，做出来就是两个永远空的 tab）；票 05 让合集信息进了 sidecar，两个加回来。
        //
        // tab 行的底与下沿边框由这个容器出（TabBar 自己不画底，见 src/ui/TabBar.qml）：
        // tab 与搜索框共用一条底，画在控件里就会画两遍、搜索框那一段还缺底。
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.controlHeight + Theme.space2
            color: Theme.canvasSubtle

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: Theme.borderWidth
                color: Theme.borderDefault
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.space1
                anchors.rightMargin: Theme.space4
                spacing: Theme.space2

                TabBar {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.controlHeight
                    // 贴底：选中项下沿那条指示条要压在容器的 1px 边框上。
                    Layout.alignment: Qt.AlignBottom
                    // 初值取自会话，之后由 tab 栏自己管。绑成 app.categoryIndex 的话，
                    // 用户第一次点击就会把绑定打断，留下一条看着还活其实已死的绑定。
                    Component.onCompleted: currentIndex = app.categoryIndex
                    onCurrentIndexChanged: app.setCategoryIndex(currentIndex)

                    Repeater {
                        model: app.categoryLabels

                        TabButton {
                            required property int index
                            required property string modelData

                            text: modelData
                        }
                    }
                }

                TextField {
                    id: searchField

                    Layout.preferredWidth: Theme.controlImplicitWidth + Theme.space5
                    Layout.alignment: Qt.AlignVCenter
                    placeholderText: qsTr("搜索标题或作者")
                    // 每敲一个字就过滤：票面要百条规模下即时响应，模型侧实测 500 条 0.04ms。
                    onTextChanged: app.setSearchText(text)
                }
            }
        }

        // ---- 批量操作条 ----
        //
        // 有可勾的行才出现（票 05 的 SelectionBar）。它插在 tabs 与列表之间：
        // 这一条说的是「下面这批里你勾了哪些」，跟着列表走，不进工具条。
        SelectionBar {
            Layout.fillWidth: true
            Layout.preferredHeight: implicitHeight
            visible: app.selectionBarVisible
            allSelected: app.allVisibleSelected
            someSelected: app.someVisibleSelected
            selectedCount: app.selectedCount
            batchCount: app.selectableRowCount
            onSelectAllToggled: function (selected) {
                app.setAllSelected(selected)
            }
            onInvertClicked: app.invertSelection()
            // 「下载所选」取的是会话持有的那一份档位选择——批量不是另一套参数。
            onDownloadClicked: app.downloadSelected()
        }

        // ---- 通栏列表 ----
        //
        // ui.md 屏幕骨架 4：下载中的条目就在库列表里，不存在第二个常驻列表。
        Item {
            id: listArea

            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: entryList

                anchors.fill: parent
                clip: true
                model: app.entries
                visible: !app.resolving
                onContentYChanged: {
                    if (!app.resolving)
                        listArea.contentYBeforeResolve = contentY
                }

                delegate: EntryRow {
                    width: entryList.width
                    title: model.title
                    author: model.author
                    durationText: model.durationText
                    sizeText: model.sizeText
                    resolutionText: model.resolutionText
                    thumbnailSource: model.thumbnailUrl
                    downloadState: model.downloadState
                    progress: model.downloadProgress
                    speedText: model.speedText
                    backendName: model.backendName
                    watermarkFree: model.watermarkFree
                    backendChoices: model.backendChoices
                    backendChoiceIndex: model.backendChoiceIndex
                    failureReason: model.failureReason
                    selectable: model.selectable
                    selected: model.selected

                    onDownloadClicked: app.download(index)
                    onSelectionToggled: function (checked) {
                        app.toggleSelected(index, checked)
                    }
                    onBackendChoiceSelected: function (choice) {
                        app.setBackendChoice(index, choice)
                    }
                    onPlayClicked: app.play(index)
                    onOpenFolderClicked: app.openContainingFolder(index)
                    onRemoveClicked: {
                        // 记库路径而不是行号：对话框开着的时候模型可能因为下载完成而重排，
                        // 行号会指错人，库路径不会。标题存一份同理，正文里的名字不该跟着变。
                        confirmRemove.targetPath = model.libraryPath
                        confirmRemove.targetTitle = model.title
                        confirmRemove.open()
                    }
                }

                T.ScrollBar.vertical: ScrollBar {}
            }

            // 解析结果到达后把新批次的第一行顶到视图上沿（票 15，ui.md 状态与反馈 8）。
            // 新批次追加在列表末尾、上一次解析遗留的在飞行还夹在它前面，视图不跟着走的
            // 话库稍大就一条都不在屏幕里。无条件执行：解析期间列表整个被骨架换掉了，
            // 没有"用户正在别处看"可留。
            Connections {
                target: app

                function onResolveFinished() {
                    // 同步记下滚动目标：单条链接一步下载（票 16）会在这之后把那一条转成排队态、
                    // 退出可勾，firstVisibleSelectableRow() 随之变 -1。推迟到 callLater 里再问，
                    // 那条自动下载的行就滚不到眼前了——而票 16 正是靠票 15 的滚动把它端到眼前。
                    const row = app.firstVisibleSelectableRow()
                    const restoreY = listArea.contentYBeforeResolve
                    // 推到下一轮事件循环：模型的 reset 要先在视图里落地，
                    // 否则 positionViewAtIndex 打在旧行数上。
                    Qt.callLater(function () {
                        if (row >= 0)
                            entryList.positionViewAtIndex(row, ListView.Beginning)
                        else
                            // 解析出 0 条、或整批被过滤藏起来了：没有要端到头前的东西。
                            // 模型的 reset 已经把视图拽回过顶部，回到解析前的位置才算
                            // 「视图留在原处」。
                            entryList.contentY = restoreY
                    })
                }
            }

            // 空态（EmptyState 归票 03）。三种：搜索没匹配上、这个分类下没有、库里什么都没有。
            // 解析中不显示——那时候骨架行在说话。
            // 三种文案收进两张表、状态收成一个下标：title 与 hint 各写一遍三岔判断的话，
            // 加一种空态就要改两处。
            //
            // 表与下标声明在这个 Item 上、用 id 取：QML 的裸名字查找只走「本对象 → 文件根」，
            // 不走对象父子链，写在 EmptyState 里直接读会 ReferenceError、空态整块不画
            //（票 03 落地时就是这个样子，票 05 加回两个常空的 tab 时才在真窗口暴露）。
            readonly property int emptyKind: app.searchText.trim().length > 0 ? 1
                                             : app.categoryIndex > 0 ? 2 : 0
            // 解析开始前的视图位置（票 15）。只在没在解析时记：解析一开始模型就 reset，
            // 视图自己会把 contentY 清零，那时记下来的 0 不是用户的位置。
            property real contentYBeforeResolve: 0
            readonly property var emptyTitles: [qsTr("库里还没有条目"),
                                                qsTr("没有匹配的条目"),
                                                qsTr("这个分类下还没有条目")]
            readonly property var emptyHints: [qsTr("粘贴一条链接开始下载。"),
                                               qsTr("换个词，或清空搜索框看全部。"),
                                               qsTr("换个分类看看，或粘贴一条链接下载。")]

            EmptyState {
                anchors.fill: parent
                visible: !app.resolving && entryList.count === 0
                // categoryIndex 0 是「全部」：只有它还空着才是真的空库。
                title: listArea.emptyTitles[listArea.emptyKind]
                hint: listArea.emptyHints[listArea.emptyKind]
            }

            // 解析中：3–5 行骨架 + 一行「正在解析…」（ui.md 加载态两种之一）。
            // 灰块用 neutral.muted，宽度取比例而不是像素：窗口多宽都是同一个形态。
            Column {
                id: skeleton

                anchors.fill: parent
                visible: app.resolving
                spacing: 0

                // 与 EntryRow 同一个左边界：勾选框的占位 + 缩略图，两块灰块共用这两个起点，
                // 免得 EntryRow 改几何时漏改一处。
                readonly property int thumbLeft: Theme.space4 + Theme.hitAreaIcon + Theme.space2
                readonly property int textLeft: thumbLeft + Theme.thumbnailWidth + Theme.space3

                Item {
                    width: skeleton.width
                    height: Theme.entryRowHeight

                    MetaLabel {
                        anchors.left: parent.left
                        anchors.leftMargin: Theme.space4
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("正在解析…")
                    }
                }

                Repeater {
                    model: 4

                    delegate: Item {
                        width: skeleton.width
                        height: Theme.entryRowHeight

                        Rectangle {
                            anchors.left: parent.left
                            anchors.leftMargin: skeleton.thumbLeft
                            anchors.verticalCenter: parent.verticalCenter
                            width: Theme.thumbnailWidth
                            height: Theme.thumbnailHeight
                            radius: Theme.radiusSm
                            color: Theme.neutralMuted
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.leftMargin: skeleton.textLeft
                            anchors.bottom: parent.verticalCenter
                            anchors.bottomMargin: Theme.space1
                            width: parent.width * 0.35
                            height: Theme.lineHeightBody
                            radius: Theme.radiusSm
                            color: Theme.neutralMuted
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.leftMargin: skeleton.textLeft
                            anchors.top: parent.verticalCenter
                            anchors.topMargin: Theme.space1
                            width: parent.width * 0.2
                            height: Theme.lineHeightMeta
                            radius: Theme.radiusSm
                            color: Theme.neutralMuted
                        }
                    }
                }
            }
        }
    }

    // 首次运行的下载确认（票 07）。从上游官方发行页拉可执行文件并运行它，
    // 属于 ui.md「需要确认的走对话框」那一档：静默下 60MB 会让人以为软件在偷偷干什么。
    // 拒绝一次就记住，之后缺失的后端在状态卡上各自给一颗「下载」按钮。
    Dialog {
        id: provisioningOffer

        anchors.centerIn: parent
        title: qsTr("下载后端可执行文件？")
        closePolicy: T.Popup.NoAutoClose

        contentItem: ColumnLayout {
            spacing: Theme.space3

            Text {
                Layout.fillWidth: true
                text: app.provisioningOfferText
                color: Theme.fgMuted
                font.pixelSize: Theme.fontSizeBody
                font.weight: Theme.fontWeightRegular
                font.contextFontMerging: true
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.lineHeightBody
                wrapMode: Text.Wrap
            }

            Text {
                Layout.fillWidth: true
                text: app.backendRoot
                color: Theme.fgMuted
                font.family: Theme.fontFamilyMono
                font.pixelSize: Theme.fontSizeMeta
                font.contextFontMerging: true
                wrapMode: Text.WrapAnywhere
            }

            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: Theme.space2

                Button {
                    text: qsTr("以后再说")
                    onClicked: {
                        app.declineProvisioningOffer()
                        provisioningOffer.close()
                    }
                }

                Button {
                    role: Button.Primary
                    text: qsTr("下载")
                    onClicked: {
                        app.acceptProvisioningOffer()
                        provisioningOffer.close()
                    }
                }
            }
        }

        // AppSession 在构造时就决定了要不要问，所以窗口一建好就该弹。
        Component.onCompleted: {
            if (app.provisioningOfferVisible)
                open()
        }
    }

    // 删除确认（ui.md 反馈三级：需要确认的走对话框）。声明在窗口根上，
    // 所以 anchors.centerIn: parent 就是居中在窗口内容区。
    Dialog {
        id: confirmRemove

        property string targetPath
        property string targetTitle

        anchors.centerIn: parent
        title: qsTr("删除这个条目？")

        contentItem: ColumnLayout {
            spacing: Theme.space3

            Text {
                Layout.fillWidth: true
                text: qsTr("「%1」的媒体文件与元数据会一起从库目录删掉，不进回收站。")
                          .arg(confirmRemove.targetTitle)
                color: Theme.fgMuted
                font.pixelSize: Theme.fontSizeBody
                font.weight: Theme.fontWeightRegular
                font.contextFontMerging: true
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.lineHeightBody
                wrapMode: Text.Wrap
            }

            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: Theme.space2

                Button {
                    text: qsTr("取消")
                    onClicked: confirmRemove.close()
                }

                Button {
                    role: Button.Danger
                    text: qsTr("删除")
                    onClicked: {
                        app.removeEntry(confirmRemove.targetPath)
                        confirmRemove.close()
                    }
                }
            }
        }
    }
}
