import QtQuick
import QtQuick.Window
import OctoGrab.UI

// PROTOTYPE — 抛弃型探针，别合进 main。挑定档位后把结论回写 docs/design/ui.md，这个目录整个删掉。
//
// 要回答的三件事，全都得在真窗口里问（offscreen 没有字体库，糊不糊根本测不出来）：
//   1. 14px Segoe UI Variable 与 1px 边框在 scale 0.99 / 0.98 / 0.97 下糊不糊
//   2. 按压时命中区跟着 transform 收缩，四边各内缩多少 px —— 实测，不推算
//   3. Dialog 面板 scale 0.96 → 1 进场时，radius.lg=8 与 1px 边框软化到什么程度
//
// 跑法：
//   motion_probe <shotsDir>            活窗口，手点着挑
//   motion_probe <shotsDir> --capture  出静帧 PNG 后自动退出
Window {
    id: root

    width: 1080
    height: 940
    visible: true
    title: "PROTOTYPE · OctoGrab 按压动效探针（抛弃型）"
    color: Theme.canvasDefault

    readonly property string shotsDir: probeShotsDir
    readonly property bool captureMode: probeCapture

    readonly property var rows: [rowBase, rowS99, rowS98, rowS97, rowDy, rowChild]
    readonly property var rowNames: ["0-baseline", "1-scale-0.99", "2-scale-0.98",
        "3-scale-0.96", "4-translate-1px", "5-children-only-0.98"]

    function grab(item, name) {
        item.grabToImage(function (result) {
            statusText.text = (result.saveToFile(shotsDir + "/" + name) ? "已存 " : "存失败 ") + name
        })
    }

    // 每一档截「静置」与「按下定格」两帧：清晰度只能靠这两帧并排比，
    // 补间中途的帧既抓不准也没法当证据。
    //
    // 四相而不是两相，是因为 grabToImage 是异步的：截完静置帧立刻改 down，
    // 那一帧会截到已经按下去的样子。所以「改 down」与「截图」必须隔在两个相位里。
    readonly property int captureSettle: Math.max(Theme.durationFast, Theme.durationBase) + 250
    property int captureIndex: 0
    property int capturePhase: 0

    function captureStep() {
        if (captureIndex >= rows.length) {
            finishCapture()
            return
        }

        var row = rows[captureIndex]
        var name = rowNames[captureIndex]

        if (capturePhase === 0) {
            row.measureRest()
            grab(row.primary, name + "-rest.png")
            stepTimer.interval = 220
        } else if (capturePhase === 1) {
            // 真人一次点击只按约 90ms：这一帧才是"点一下能看见多少"的证据。
            // 定格局部（430ms）会把补间走完，量出来比真手感乐观——首版就是漏了这一帧。
            row.setDown(true)
            stepTimer.interval = 90
        } else if (capturePhase === 2) {
            grab(row.primary, name + "-midclick.png")
            stepTimer.interval = captureSettle - 90
        } else if (capturePhase === 3) {
            row.refreshHit()
            grab(row.primary, name + "-pressed.png")
            stepTimer.interval = 220
        } else {
            row.setDown(false)
            captureIndex++
            capturePhase = -1
            stepTimer.interval = captureSettle
        }

        capturePhase++
        stepTimer.restart()
    }

    function finishCapture() {
        captureIndex = 0
        capturePhase = 0
        grab(panelStrip, "6-dialog-panels.png")
        grab(root.contentItem, "7-window-all.png")
        statusText.text = "出图完成 → " + shotsDir
        if (captureMode)
            quitTimer.start()
    }

    function runCapture() {
        captureIndex = 0
        capturePhase = 0
        stepTimer.interval = 1
        stepTimer.restart()
    }

    Timer { id: stepTimer; onTriggered: captureStep() }

    // 等最后两帧落盘再退，否则 --capture 模式会截掉自己的产物。
    Timer { id: quitTimer; interval: 800; onTriggered: Qt.quit() }

    // 等首帧布局与字体体检落定再出图，否则量到的命中区是布局没撑开时的值。
    Timer { id: captureTimer; interval: 800; onTriggered: runCapture() }

    Component.onCompleted: {
        console.log("DPR screen=" + Screen.devicePixelRatio
                + " window=" + root.effectiveDevicePixelRatio)
        if (captureMode)
            captureTimer.start()
    }

    Flickable {
        anchors.fill: parent
        contentWidth: width
        contentHeight: stack.height + Theme.space4 * 2

        Column {
            id: stack

            x: Theme.space4
            y: Theme.space4
            width: parent.width - Theme.space4 * 2
            spacing: Theme.space3

            Text {
                text: "按压动效候选 · 六个都能真点"
                color: Theme.fgDefault
                font.family: Theme.fontFamilyUi
                font.pixelSize: Theme.fontSizePageTitle
                font.weight: Theme.fontWeightSemibold
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.lineHeightPageTitle
                font.contextFontMerging: true
            }

            // DPR 决定 1px 下压那一档的风险：非整数倍缩放时 1 逻辑像素落不到整数设备像素，
            // 位移本身就会把内容画软，跟 scale 是两种不同的糊。
            Text {
                id: statusText

                width: parent.width
                text: "devicePixelRatio " + Screen.devicePixelRatio.toFixed(3)
                        + "（整数倍：1px 下压档没有非整数 DPI 的额外糊）"
                        + " · 主题 " + (Theme.dark ? "深色" : "浅色")
                        + " · 截图目录 " + root.shotsDir
                color: Theme.fgMuted
                font.family: Theme.fontFamilyMono
                font.pixelSize: Theme.fontSizeMeta
                font.features: { "tnum": 1 }
                wrapMode: Text.Wrap
            }

            Row {
                spacing: Theme.space3

                Button {
                    text: Theme.dark ? "切浅色" : "切深色"
                    onClicked: Qt.styleHints.setColorScheme(
                            Theme.dark ? Qt.ColorScheme.Light : Qt.ColorScheme.Dark)
                }

                Button {
                    text: "出静帧 PNG"
                    role: Button.Primary
                    onClicked: runCapture()
                }

                Button {
                    text: "打开对话框（进场 240ms）"
                    onClicked: liveDialog.open()
                }
            }

            CandidateRow {
                id: rowBase

                width: parent.width
                label: "Z · 基线（现状）"
                note: "无 transform。只有既有的悬停/按压叠加层 120ms 淡入。"
            }

            CandidateRow {
                id: rowS99

                width: parent.width
                label: "A · scale 0.99"
                note: "整控件缩放，按下 120ms / 回弹 180ms。最保守的一档。"
                pressScale: 0.99
            }

            CandidateRow {
                id: rowS98

                width: parent.width
                label: "B · scale 0.98"
                note: "整控件缩放。我推荐的一档：看得出、不显眼。"
                pressScale: 0.98
            }

            CandidateRow {
                id: rowS97

                width: parent.width
                label: "C · scale 0.96"
                note: "首版 0.98 感觉不到的原因：32px 上 2% 只有 0.64px 位移。这档约 1.3px，过阈值。"
                pressScale: 0.96
            }

            CandidateRow {
                id: rowDy

                width: parent.width
                label: "D · 下压 1px"
                note: "transform: Translate，物理按键感。DPR 非整数时这一档有额外的糊。"
                pressDy: 1
            }

            CandidateRow {
                id: rowChild

                width: parent.width
                label: "E · 只缩子项 0.98"
                note: "contentItem 与 background 缩，Control 几何不动 → 命中区零变化。"
                pressScale: 0.98
                childrenOnly: true
            }

            Text {
                text: "Dialog 面板软化对照（静帧，不是动画）"
                color: Theme.fgDefault
                font.family: Theme.fontFamilyUi
                font.pixelSize: Theme.fontSizeSection
                font.weight: Theme.fontWeightSemibold
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.lineHeightSection
                font.contextFontMerging: true
            }

            // 进场最软的那一刻就是 scale 停在 0.96 的那一刻。把它钉死成静帧来比，
            // 比去抓补间中途的一帧靠谱：抓帧的时机对不上，看到的软化程度就是随机的。
            Item {
                id: panelStrip

                width: parent.width
                height: 120

                Row {
                    anchors.centerIn: parent
                    spacing: Theme.space5

                    Repeater {
                        model: [
                            { s: 1.00, t: "scale 1.00（落定）" },
                            { s: 0.98, t: "scale 0.98" },
                            { s: 0.96, t: "scale 0.96（进场起点）" }
                        ]

                        Item {
                            width: 260
                            height: 120

                            Rectangle {
                                anchors.centerIn: parent
                                width: 240
                                height: 96
                                radius: Theme.radiusLg
                                color: Theme.canvasDefault
                                border.width: Theme.borderWidth
                                border.color: Theme.borderDefault
                                scale: modelData.s
                                transformOrigin: Item.Center

                                Text {
                                    x: Theme.space4
                                    y: Theme.space4
                                    width: parent.width - Theme.space4 * 2
                                    text: "删除这条？"
                                    color: Theme.fgDefault
                                    font.family: Theme.fontFamilyUi
                                    font.pixelSize: Theme.fontSizeSection
                                    font.weight: Theme.fontWeightSemibold
                                    lineHeightMode: Text.FixedHeight
                                    lineHeight: Theme.lineHeightSection
                                    font.contextFontMerging: true
                                }

                                Text {
                                    x: Theme.space4
                                    y: Theme.space4 + Theme.lineHeightSection + Theme.space2
                                    width: parent.width - Theme.space4 * 2
                                    text: modelData.t + " · 1px 边框 + radius.lg 8"
                                    color: Theme.fgMuted
                                    font.family: Theme.fontFamilyUi
                                    font.pixelSize: Theme.fontSizeMeta
                                    lineHeightMode: Text.FixedHeight
                                    lineHeight: Theme.lineHeightMeta
                                    font.contextFontMerging: true
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // 活对话框：进场 opacity 0→1 + scale 0.96→1，退场反过来，全走 durationSlow=240。
    // 这一档同时把 slow 激活——它现在是死 token（Theme.qml:160 定义、零个控件用）。
    Dialog {
        id: liveDialog

        x: (root.width - width) / 2
        y: (root.height - height) / 2
        title: "删除这条？"
        modal: true
        transformOrigin: Item.Center

        enter: Transition {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: Theme.durationSlow
                easing.bezierCurve: Theme.easingBezier
            }
            NumberAnimation {
                property: "scale"
                from: 0.96
                to: 1
                duration: Theme.durationSlow
                easing.bezierCurve: Theme.easingBezier
            }
        }

        exit: Transition {
            NumberAnimation {
                property: "opacity"
                from: 1
                to: 0
                duration: Theme.durationSlow
                easing.bezierCurve: Theme.easingBezier
            }
            NumberAnimation {
                property: "scale"
                from: 1
                to: 0.96
                duration: Theme.durationSlow
                easing.bezierCurve: Theme.easingBezier
            }
        }

        Column {
            spacing: Theme.space4

            Text {
                width: 320
                text: "删掉的是本地文件与库记录，上游不动。这一句用来占出真实的正文行长。"
                color: Theme.fgDefault
                font.family: Theme.fontFamilyUi
                font.pixelSize: Theme.fontSizeBody
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.lineHeightBody
                font.contextFontMerging: true
                wrapMode: Text.Wrap
            }

            Row {
                spacing: Theme.space3

                Button {
                    text: "取消"
                    onClicked: liveDialog.close()
                }

                Button {
                    text: "删除"
                    role: Button.Danger
                    onClicked: liveDialog.close()
                }
            }
        }
    }
}
