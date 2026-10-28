import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs
import QtQuick.Templates as T
import OctoGrab.UI

// 设置页（票 07）。ui.md 屏幕骨架 6：整窗替换主区，不做弹层——三张状态卡加库目录、
// yt-dlp 路径、主题三态与路由默认表塞进弹层会变成滚动套滚动。
//
// 这一页只画与转发，不含判断：三张卡的数据由 BackendStatusModel 压平过，
// 路径与版本的取值顺序在 AppSession 里，两者都不在这里重复一遍。
Item {
    id: page

    property AppSession session
    signal backClicked()

    // 两个目录选择器共用一个 FolderDialog：差别只在选完之后写哪个键。
    // 用一个 purpose 字符串分流，比摆两个几乎一样的 Dialog 少一处会跑偏的地方。
    property string folderPurpose: ""

    implicitWidth: content.implicitWidth
    implicitHeight: content.implicitHeight

    component SectionTitle: Text {
        color: Theme.fgDefault
        font.family: Theme.fontFamilyUi
        // ui.md 字号五档：20 给设置页区块标题。
        font.pixelSize: Theme.fontSizePageTitle
        font.weight: Theme.fontWeightSemibold
        font.contextFontMerging: true
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.lineHeightPageTitle
    }

    component FieldLabel: Text {
        color: Theme.fgDefault
        font.family: Theme.fontFamilyUi
        font.pixelSize: Theme.fontSizeBody
        font.weight: Theme.fontWeightRegular
        font.contextFontMerging: true
        verticalAlignment: Text.AlignVCenter
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.lineHeightBody
    }

    component HintText: Text {
        Layout.fillWidth: true
        color: Theme.fgMuted
        font.family: Theme.fontFamilyUi
        font.pixelSize: Theme.fontSizeMeta
        font.weight: Theme.fontWeightRegular
        font.contextFontMerging: true
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.lineHeightMeta
        wrapMode: Text.Wrap
    }

    FolderDialog {
        id: folderDialog

        onAccepted: {
            const path = selectedFile.toString().replace(/^file:\/*/, "")
            if (page.folderPurpose === "library")
                page.session.setLibraryDirectory(path)
            else if (page.folderPurpose === "douyin")
                page.session.setDouyinDirectory(path)
        }
    }

    Flickable {
        id: scrollArea

        anchors.fill: parent
        clip: true
        contentHeight: content.implicitHeight + Theme.space5 * 2
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: content

            x: Theme.space5
            y: Theme.space5
            width: scrollArea.width - Theme.space5 * 2
            spacing: Theme.space5

            // ---- 页头：返回 + 标题 ----
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.space3

                Button {
                    text: qsTr("← 返回")
                    onClicked: page.backClicked()
                }

                SectionTitle {
                    text: qsTr("设置")
                }

                Item {
                    Layout.fillWidth: true
                }

                // 升级检查是跨两个托管后端的动作，放页头比在每张卡上各摆一颗清楚：
                // 用户想问的是"有没有新版本"，不是"yt-dlp 有没有新版本"。
                Button {
                    text: qsTr("检查后端更新")
                    onClicked: page.session.checkForBackendUpdates()
                }
            }

            // 设置页自己的内联提示。与主屏粘贴框下面那一行分开：两页整窗替换，
            // 共用一个字符串会让主屏留下的一句话跑到这里来。
            Text {
                Layout.fillWidth: true
                text: page.session.settingsNotice
                visible: text.length > 0
                color: page.session.settingsNoticeTone === "severe" ? Theme.severeFg
                                                                     : Theme.accentFg
                font.family: Theme.fontFamilyUi
                font.pixelSize: Theme.fontSizeMeta
                font.contextFontMerging: true
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.lineHeightMeta
                wrapMode: Text.Wrap
            }

            // ---- 后端状态卡 ----
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.space3

                SectionTitle {
                    text: qsTr("后端")
                }

                HintText {
                    text: qsTr("yt-dlp 与 wx_channels_download 由 OctoGrab 从上游官方发行页拉取并升级；"
                               + "douyin-downloader 由你自备目录，OctoGrab 只检测环境与给指引。")
                }

                Repeater {
                    model: page.session.backendCards

                    delegate: BackendStatusCard {
                        Layout.fillWidth: true

                        backendName: model.backendName
                        kindLabel: model.kindLabel
                        versionText: model.versionText
                        stateKey: model.stateKey
                        stateLabel: model.stateLabel
                        stateTone: model.stateTone
                        detailText: model.detailText
                        detailWarning: model.detailWarning
                        pathText: model.pathText
                        loginKey: model.loginKey
                        loginLabel: model.loginLabel
                        checks: model.checks
                        setupCommands: model.setupCommands
                        percent: model.percent
                        canInstall: model.canInstall
                        canUpdate: model.canUpdate
                        canLogin: model.canLogin
                        canBrowse: model.canBrowse
                        canRecheck: model.canRecheck
                        busy: model.busy

                        onInstallClicked: page.session.installBackend(index)
                        onUpdateClicked: page.session.installBackend(index)
                        onRecheckClicked: page.session.recheckBackend(index)
                        onLoginClicked: page.session.startDouyinCookieLogin()
                        onCopyCommandsClicked: page.session.copyText(setupCommands.join("\n"))
                        onBrowseClicked: {
                            page.folderPurpose = "douyin"
                            // 已经指着某个目录就从那里开始选；没配过就不设 currentFolder，
                            // 让对话框停在上一次的位置。QtQuick.Dialogs 不提供 StandardPaths，
                            // 而 Qt.labs.platform 里那个同名 FolderDialog 会和这里的撞。
                            if (pathText.length > 0)
                                folderDialog.currentFolder = "file:///" + pathText.replace(/\\/g, "/")
                            folderDialog.open()
                        }
                    }
                }
            }

            // ---- 媒体库 ----
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.space2

                SectionTitle {
                    text: qsTr("媒体库")
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.space2

                    FieldLabel {
                        text: qsTr("库目录")
                    }

                    TextField {
                        Layout.fillWidth: true
                        readOnly: true
                        text: page.session.libraryDirectory
                        font.family: Theme.fontFamilyMono
                        font.pixelSize: Theme.fontSizeMeta
                    }

                    Button {
                        text: qsTr("换目录…")
                        onClicked: {
                            page.folderPurpose = "library"
                            folderDialog.open()
                        }
                    }
                }

                HintText {
                    text: qsTr("库目录是媒体库唯一的事实来源：条目按统一命名存放在这里，"
                               + "旁边一个同主名的元数据文件。换目录不搬已有文件，重启后按新目录重建索引。")
                }
            }

            // ---- yt-dlp 可执行文件 ----
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.space2

                SectionTitle {
                    text: qsTr("yt-dlp 可执行文件")
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.space2

                    TextField {
                        id: ytdlpField

                        Layout.fillWidth: true
                        placeholderText: qsTr("留空就用 OctoGrab 自己下载的那一份")
                        font.family: Theme.fontFamilyMono
                        font.pixelSize: Theme.fontSizeMeta
                        // 初值取一次，之后由输入框自己管：绑成 session 的属性会让用户第一次敲字
                        // 就把绑定打断，留下一条看着还活其实已死的绑定（票 03 的 tab 同一个坑）。
                        Component.onCompleted: text = page.session.ytdlpOverride
                        onEditingFinished: page.session.setYtdlpOverride(text)
                    }

                    Button {
                        text: qsTr("清除")
                        enabled: ytdlpField.text.length > 0
                        onClicked: {
                            ytdlpField.text = ""
                            page.session.setYtdlpOverride("")
                        }
                    }
                }

                HintText {
                    // 生效路径与覆盖值分开显示：填了覆盖但那个文件不在时，用户得看得出
                    // 现在实际用的是哪一个，否则"我明明填了"和"它怎么还在用别的"对不上。
                    text: qsTr("现在生效的是：%1").arg(page.session.ytdlpReady
                                                       ? page.session.ytdlpPath
                                                       : qsTr("找不到可用的 yt-dlp"))
                    color: page.session.ytdlpReady ? Theme.fgMuted : Theme.severeFg
                }

                HintText {
                    text: qsTr("OctoGrab 托管的后端装在：%1").arg(page.session.backendRoot)
                }
            }

            // ---- 外观 ----
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.space2

                SectionTitle {
                    text: qsTr("外观")
                }

                RowLayout {
                    spacing: Theme.space2

                    FieldLabel {
                        text: qsTr("主题")
                    }

                    ComboBox {
                        id: themeCombo

                        model: page.session.themeModeLabels
                        // 三态覆盖（ui.md 主题一节）：选浅/深时调 setColorScheme()，
                        // 选回跟随时调 unsetColorScheme()，那两步都在 AppSession 里。
                        Component.onCompleted: currentIndex = page.session.themeMode
                        onActivated: page.session.setThemeMode(currentIndex)
                    }
                }
            }

            // ---- 路由默认表 ----
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.space2

                SectionTitle {
                    text: qsTr("路由默认表")
                }

                HintText {
                    text: qsTr("每个平台默认交给哪个后端。专用后端失败时会自动回退到通用后端，"
                               + "回退是既成事实，由条目上的出处如实反映；单条链接也能就地覆盖。")
                }

                Repeater {
                    model: page.session.routeTable

                    delegate: RowLayout {
                        required property int index
                        required property var modelData

                        Layout.fillWidth: true
                        spacing: Theme.space2

                        FieldLabel {
                            Layout.preferredWidth: Theme.controlImplicitWidth * 0.5
                            text: modelData.platformLabel
                        }

                        ComboBox {
                            model: modelData.choices
                            enabled: modelData.editable
                            Component.onCompleted: currentIndex = modelData.choiceIndex
                            onActivated: page.session.setRouteDefault(index, currentIndex)
                        }

                        Item {
                            Layout.fillWidth: true
                        }

                        Text {
                            visible: !modelData.editable
                            text: qsTr("只有一个后端接这个平台")
                            color: Theme.fgMuted
                            font.family: Theme.fontFamilyUi
                            font.pixelSize: Theme.fontSizeMeta
                            font.contextFontMerging: true
                            verticalAlignment: Text.AlignVCenter
                            lineHeightMode: Text.FixedHeight
                            lineHeight: Theme.lineHeightMeta
                        }
                    }
                }
            }
        }

        // 附加属性走 Templates，与 Main.qml 的条目列表同一个做法：
        // ScrollBar 这个名字在本模块里是我们自己的覆写，不是附加属性的那个。
        T.ScrollBar.vertical: ScrollBar {}
    }
}
