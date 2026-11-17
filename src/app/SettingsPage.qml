import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs
import QtQuick.Templates as T
import OctoGrab.UI

// 设置页（票 07）。ui.md 屏幕骨架 6：整窗替换主区，不做弹层——三张状态卡加库目录、
// yt-dlp 路径、主题三态、路由默认表与默认档位（票 06）塞进弹层会变成滚动套滚动。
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

    // 工具条上那颗代理芯片点进来要直接落到微信那张卡（ui.md 屏幕骨架 7），
    // 而不是停在页顶让用户自己滚过两张卡去找。行号就是状态卡模型里的行序。
    function revealBackendCard(row) {
        const item = backendCardsRepeater.itemAt(row)
        if (!item)
            return
        const target = content.y + item.y - Theme.space5
        scrollArea.contentY = Math.max(0, Math.min(target,
                                                   scrollArea.contentHeight - scrollArea.height))
    }

    implicitWidth: content.implicitWidth
    implicitHeight: content.implicitHeight

    // 整幅底自己出：换页是推入/推出，主区留在底下做视差层（ui.md「动效」），
    // 这一页任何一处透明缝隙都会把主区漏上来。与 Dialog / 弹层面板同一条规矩：
    // 全幅面自己 owning 自己的底。
    Rectangle {
        anchors.fill: parent
        color: Theme.canvasDefault
    }

    component SectionTitle: Text {
        color: Theme.fgDefault
        // ui.md 字号五档：20 给设置页区块标题。
        font.pixelSize: Theme.fontSizePageTitle
        font.weight: Theme.fontWeightSemibold
        font.contextFontMerging: true
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.lineHeightPageTitle
    }

    component FieldLabel: Text {
        color: Theme.fgDefault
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
            // FolderDialog 的选中结果是 selectedFolder；selectedFile 是 FileDialog 的属性，
            // 在这里是未定义标识符，onAccepted 会抛 ReferenceError 而把选中的目录丢掉。
            // 目录 URL 恒以 / 结尾，去掉尾斜杠再交给会话，避免与已存路径比出假差异。
            const path = selectedFolder.toString().replace(/^file:\/*/, "").replace(/\/+$/, "")
            if (page.folderPurpose === "library")
                page.session.setLibraryDirectory(path, true)
            else if (page.folderPurpose === "douyin")
                page.session.setDouyinDirectory(path)
        }
    }

    // 启动代理前的确认（ui.md 反馈三级：需要确认的走对话框——提权与改系统代理都在这一档）。
    // 这里说清三件用户不点进来就看不到的事：整机流量会走本地代理、首次要装根证书所以
    // Windows 会弹一次管理员确认、以及停止时系统代理会被还原成启动前的样子。
    Dialog {
        id: startProxyDialog

        anchors.centerIn: parent
        title: qsTr("启动微信代理？")

        contentItem: ColumnLayout {
            spacing: Theme.space3

            Text {
                Layout.fillWidth: true
                text: qsTr("启动后整机的网络流量会经过本地代理（127.0.0.1），"
                           + "微信视频号详情页上才会出现注入的下载按钮。"
                           + "首次启动还要装一张根证书，Windows 会弹一次管理员确认。")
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
                text: qsTr("在微信里要先播放、再暂停，按钮才出现。停止代理时系统代理会还原成启动前的样子。")
                color: Theme.fgMuted
                font.pixelSize: Theme.fontSizeMeta
                font.weight: Theme.fontWeightRegular
                font.contextFontMerging: true
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.lineHeightMeta
                wrapMode: Text.Wrap
            }

            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: Theme.space2

                Button {
                    text: qsTr("取消")
                    onClicked: startProxyDialog.close()
                }

                Button {
                    role: Button.Primary
                    text: qsTr("启动代理")
                    onClicked: {
                        page.session.startWeChatProxy()
                        startProxyDialog.close()
                    }
                }
            }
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
                               + "douyin-downloader 由你自备目录，OctoGrab 只检测环境与给指引；"
                               + "dtk 由你自己跑服务，OctoGrab 只按地址与 API key 连它。")
                }

                Repeater {
                    id: backendCardsRepeater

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
                        proxyKey: model.proxyKey
                        proxyLabel: model.proxyLabel
                        proxyTone: model.proxyTone
                        tierHint: model.tierHint
                        routeHint: model.routeHint
                        checks: model.checks
                        setupCommands: model.setupCommands
                        percent: model.percent
                        canInstall: model.canInstall
                        canUpdate: model.canUpdate
                        canLogin: model.canLogin
                        canBrowse: model.canBrowse
                        canRecheck: model.canRecheck
                        canStartProxy: model.canStartProxy
                        canStopProxy: model.canStopProxy
                        busy: model.busy
                        configKey: model.configKey
                        addressText: model.addressText
                        apiKeyText: model.apiKeyText
                        testLabel: model.testLabel
                        testTone: model.testTone
                        canTest: model.canTest

                        onInstallClicked: page.session.installBackend(index)
                        onUpdateClicked: page.session.installBackend(index)
                        onRecheckClicked: page.session.recheckBackend(index)
                        onLoginClicked: page.session.startDouyinCookieLogin()
                        onCopyCommandsClicked: page.session.copyText(setupCommands.join("\n"))
                        onTestConnectionClicked: page.session.testDtkConnection()
                        onAddressEdited: page.session.setDtkAddress(address)
                        onApiKeyEdited: page.session.setDtkApiKey(apiKey)
                        // 启动代理要改系统代理、首次还要装根证书（Windows 会弹管理员确认），
                        // 属于 ui.md「需要确认的走对话框」那一档，所以先问一句再起。
                        onStartProxyClicked: startProxyDialog.open()
                        onStopProxyClicked: page.session.stopWeChatProxy()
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
                            font.pixelSize: Theme.fontSizeMeta
                            font.contextFontMerging: true
                            verticalAlignment: Text.AlignVCenter
                            lineHeightMode: Text.FixedHeight
                            lineHeight: Theme.lineHeightMeta
                        }
                    }
                }
            }

            // ---- 默认档位（票 06）----
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.space2

                SectionTitle {
                    text: qsTr("默认档位")
                }

                HintText {
                    text: qsTr("每次启动时工具条上的类型与档位取自这里。粘进来的链接如果路由到"
                               + "兑现不了某一档的后端（抖音没有音频档、最高到 1440p），"
                               + "工具条会改到能用的那一档并说明原因，这里的默认值不动。")
                }

                RowLayout {
                    spacing: Theme.space2

                    FieldLabel {
                        text: qsTr("类型")
                    }

                    ComboBox {
                        model: page.session.mediaTypeLabels
                        // 这两个下拉不按可用性灰：默认值是对"下次粘进来的随便什么链接"说的，
                        // 那时还没有路由上下文，灰掉任何一项都是凭空造一个限制。
                        Component.onCompleted: currentIndex = page.session.defaultMediaTypeIndex
                        onActivated: page.session.setDefaultMediaType(currentIndex)
                    }

                    FieldLabel {
                        text: qsTr("档位")
                        Layout.leftMargin: Theme.space3
                    }

                    ComboBox {
                        model: page.session.qualityTierLabels
                        Component.onCompleted: currentIndex = page.session.defaultQualityTierIndex
                        onActivated: page.session.setDefaultQualityTier(currentIndex)
                    }
                }
            }
        }

        // 附加属性走 Templates，与 Main.qml 的条目列表同一个做法：
        // ScrollBar 这个名字在本模块里是我们自己的覆写，不是附加属性的那个。
        T.ScrollBar.vertical: ScrollBar {}
    }
}
