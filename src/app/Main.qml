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

    AppSession {
        id: app
    }

    // ui.md 无障碍：Ctrl+V 聚焦粘贴框。粘贴框自己有焦点时不抢——那一下是真粘贴。
    Shortcut {
        sequence: "Ctrl+V"
        enabled: !urlField.activeFocus
        onActivated: urlField.forceActiveFocus()
    }

    // 页面级标签。字号五档、行高五档、字体族与混排开关每条都要写一遍，
    // 所以在这个文件里收成一个内联部件。它是 Main.qml 私有的，不进 OctoGrab.UI：
    // 基础层的内部件由票 10 建，别的票不往上添。
    component MetaLabel: Text {
        color: Theme.fgMuted
        font.family: Theme.fontFamilyUi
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
                    placeholderText: qsTr("粘贴 YouTube 链接")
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
            // 可读的失败原因与一键重试属票 04，这里只显示服务层给的那一句。
            Text {
                id: noticeLabel

                Layout.fillWidth: true
                text: app.notice
                visible: app.notice.length > 0
                color: Theme.dangerFg
                font.family: Theme.fontFamilyUi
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

                ComboBox {
                    id: typeCombo

                    model: app.mediaTypeLabels
                    currentIndex: app.defaultMediaTypeIndex
                }

                MetaLabel {
                    text: qsTr("档位")
                    Layout.leftMargin: Theme.space3
                }

                ComboBox {
                    id: qualityCombo

                    model: app.qualityTierLabels
                    currentIndex: app.defaultQualityTierIndex
                }

                // 右端两个只读值。yt-dlp 的编辑入口在票 07 的设置页，本票只显示找到了什么；
                // 找不到就把这一格换成内联提示，不给第二个入口。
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
                        text: "yt-dlp"
                        Layout.leftMargin: Theme.space3
                        Layout.alignment: Qt.AlignRight
                    }

                    MetaLabel {
                        Layout.fillWidth: true
                        text: app.ytdlpReady ? app.ytdlpPath
                                             : qsTr("未找到。把 OCTOGRAB_YTDLP 指向 yt-dlp.exe 后重启。")
                        color: app.ytdlpReady ? Theme.fgMuted : Theme.severeFg
                        font.family: app.ytdlpReady ? Theme.fontFamilyMono : Theme.fontFamilyUi
                        elide: Text.ElideMiddle
                    }
                }
            }
        }

        // ---- 通栏列表 ----
        //
        // ui.md 屏幕骨架 4：下载中的条目就在库列表里，不存在第二个常驻列表。
        // 空态、分类 tabs 与搜索都属票 03，这里不提前建 EmptyState。
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: entryList

                anchors.fill: parent
                clip: true
                model: app.entries
                visible: !app.resolving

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

                    onDownloadClicked: app.download(index,
                                                    typeCombo.currentIndex,
                                                    qualityCombo.currentIndex)
                }

                T.ScrollBar.vertical: ScrollBar {}
            }

            // 解析中：3–5 行骨架 + 一行「正在解析…」（ui.md 加载态两种之一）。
            // 灰块用 neutral.muted，宽度取比例而不是像素：窗口多宽都是同一个形态。
            Column {
                id: skeleton

                anchors.fill: parent
                visible: app.resolving
                spacing: 0

                // 与 EntryRow 同一个文字列起点：缩略图左边界 + 图宽 + 图右间距。
                // 在这里算一次，下面两块灰块共用，免得 EntryRow 改几何时漏改一处。
                readonly property int textLeft: Theme.space4 + Theme.thumbnailWidth + Theme.space3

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
                            anchors.leftMargin: Theme.space4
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
}
