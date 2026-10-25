import QtQuick
import QtQuick.Controls
import QtTest
import OctoGrab.UI

// 票 10 的人工验收样张：一个控件 × 一个状态 × 一套主题 = 一张小图，落在 tests/shots/ 下。
// 进 ctest（跑真平台，会闪窗口）；文件名不带 tst_ 前缀，所以只能靠 -input 显式跑，见 tests/CMakeLists.txt。
//
// 每格底下垫一层 canvas.default：控件本身有透明的（ghost 按钮、焦点环外圈），
// 不垫底色的话 PNG 是透明背景，深色主题那批在任何看图器里都会看成白底。
TestCase {
    id: testCase
    name: "gallery"
    when: windowShown
    width: 1240
    height: 940

    component Cell: Rectangle {
        color: Theme.canvasDefault
        width: 224
        height: 72
        radius: Theme.radiusSm
        border.width: Theme.borderWidth
        border.color: Theme.borderMuted
    }

    // 鼠标停泊处：抓非 hover 格之前先把鼠标挪开，否则上一格的 hover 会赖着不走。
    Item { id: mousePark; x: 8; y: 8; width: 8; height: 8 }

    Column {
        id: page
        anchors.fill: parent
        anchors.margins: Theme.space4
        spacing: Theme.space3

        Text {
            text: "OctoGrab 视觉地基样张（" + (Theme.dark ? "深色" : "浅色") + "）"
            color: Theme.fgDefault
            font.family: Theme.fontFamilyUi
            font.pixelSize: Theme.fontSizeSection
            font.weight: Theme.fontWeightSemibold
            font.contextFontMerging: true
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.lineHeightSection
        }

        Grid {
            columns: 5
            spacing: Theme.space3

            // ---- Button primary ----
            Cell { Button { id: bpRest; anchors.centerIn: parent; text: "下载"; role: Button.Primary } }
            Cell { Button { id: bpHover; anchors.centerIn: parent; text: "下载"; role: Button.Primary } }
            Cell { Button { id: bpActive; anchors.centerIn: parent; text: "下载"; role: Button.Primary; down: true } }
            Cell { Button { id: bpFocus; anchors.centerIn: parent; text: "下载"; role: Button.Primary } }
            Cell { Button { id: bpDisabled; anchors.centerIn: parent; text: "下载"; role: Button.Primary; enabled: false } }

            // ---- Button default ----
            Cell { Button { id: bdRest; anchors.centerIn: parent; text: "打开位置" } }
            Cell { Button { id: bdHover; anchors.centerIn: parent; text: "打开位置" } }
            Cell { Button { id: bdActive; anchors.centerIn: parent; text: "打开位置"; down: true } }
            Cell { Button { id: bdFocus; anchors.centerIn: parent; text: "打开位置" } }
            Cell { Button { id: bdDisabled; anchors.centerIn: parent; text: "打开位置"; enabled: false } }

            // ---- Button ghost ----
            Cell { Button { id: bgRest; anchors.centerIn: parent; text: "重试"; role: Button.Ghost } }
            Cell { Button { id: bgHover; anchors.centerIn: parent; text: "重试"; role: Button.Ghost } }
            Cell { Button { id: bgActive; anchors.centerIn: parent; text: "重试"; role: Button.Ghost; down: true } }
            Cell { Button { id: bgFocus; anchors.centerIn: parent; text: "重试"; role: Button.Ghost } }
            Cell { Button { id: bgDisabled; anchors.centerIn: parent; text: "重试"; role: Button.Ghost; enabled: false } }

            // ---- Button danger ----
            Cell { Button { id: bxRest; anchors.centerIn: parent; text: "删除"; role: Button.Danger } }
            Cell { Button { id: bxHover; anchors.centerIn: parent; text: "删除"; role: Button.Danger } }
            Cell { Button { id: bxActive; anchors.centerIn: parent; text: "删除"; role: Button.Danger; down: true } }
            Cell { Button { id: bxFocus; anchors.centerIn: parent; text: "删除"; role: Button.Danger } }
            Cell { Button { id: bxDisabled; anchors.centerIn: parent; text: "删除"; role: Button.Danger; enabled: false } }

            // ---- TextField ----
            Cell { TextField { id: tfRest; anchors.centerIn: parent; width: 200; placeholderText: "粘贴链接" } }
            Cell { TextField { id: tfHover; anchors.centerIn: parent; width: 200; text: "https://youtu.be/dQw4w9WgXcQ" } }
            Cell { TextField { id: tfActive; anchors.centerIn: parent; width: 200; text: "https://youtu.be/dQw4w9WgXcQ"; readOnly: true } }
            Cell { TextField { id: tfFocus; anchors.centerIn: parent; width: 200; text: "https://youtu.be/dQw4w9WgXcQ" } }
            Cell { TextField { id: tfDisabled; anchors.centerIn: parent; width: 200; text: "已停用"; enabled: false } }

            // ---- ComboBox ----
            Cell { ComboBox { id: cbRest; anchors.centerIn: parent; width: 190; model: tierModel } }
            Cell { ComboBox { id: cbHover; anchors.centerIn: parent; width: 190; currentIndex: 1; model: tierModel } }
            Cell { ComboBox { id: cbActive; anchors.centerIn: parent; width: 190; currentIndex: 1; down: true; model: tierModel } }
            Cell { ComboBox { id: cbFocus; anchors.centerIn: parent; width: 190; model: tierModel } }
            Cell { ComboBox { id: cbDisabled; anchors.centerIn: parent; width: 190; enabled: false; model: tierModel } }

            // ---- CheckBox ----
            Cell { CheckBox { id: ckRest; anchors.centerIn: parent; text: "未勾选" } }
            Cell { CheckBox { id: ckHover; anchors.centerIn: parent; text: "已勾选"; checked: true } }
            Cell { CheckBox { id: ckActive; anchors.centerIn: parent; text: "按下"; checked: true; down: true } }
            Cell { CheckBox { id: ckFocus; anchors.centerIn: parent; text: "已勾选"; checked: true } }
            Cell { CheckBox { id: ckDisabled; anchors.centerIn: parent; text: "停用"; checked: true; enabled: false } }

            // ---- CheckBox 半选（票 05 的全选框要用）----
            Cell { CheckBox { id: ckPartial; anchors.centerIn: parent; text: "半选"; checkState: Qt.PartiallyChecked } }

            // ---- ProgressBar：没有 hover/active/focus 语义，换成有信息的档 ----
            Cell { ProgressBar { id: pbRest; anchors.centerIn: parent; width: 190; value: 0 } }
            Cell { ProgressBar { id: pbHover; anchors.centerIn: parent; width: 190; value: 0.35 } }
            Cell { ProgressBar { id: pbActive; anchors.centerIn: parent; width: 190; value: 1 } }
            Cell { ProgressBar { id: pbFocus; anchors.centerIn: parent; width: 190; indeterminate: true } }
            Cell { ProgressBar { id: pbDisabled; anchors.centerIn: parent; width: 190; value: 0.5; enabled: false } }

            // ---- ScrollBar：静置 / 悬停 / 拖动 / 挂在 ScrollView 上 ----
            Cell { ScrollBar { id: sbRest; anchors.centerIn: parent; height: 56; size: 0.4; position: 0.2; policy: ScrollBar.AlwaysOn } }
            Cell { ScrollBar { id: sbHover; anchors.centerIn: parent; height: 56; size: 0.4; position: 0.2; policy: ScrollBar.AlwaysOn } }
            Cell { ScrollBar { id: sbActive; anchors.centerIn: parent; height: 56; size: 0.4; position: 0.2; pressed: true; policy: ScrollBar.AlwaysOn } }
            Cell {
                ScrollView {
                    id: sbInPane
                    anchors.centerIn: parent
                    width: 200
                    height: 56
                    ScrollBar.vertical.policy: ScrollBar.AlwaysOn
                    contentItem: Flickable {
                        contentHeight: paneColumn.height
                        Column {
                            id: paneColumn
                            spacing: Theme.space1
                            Repeater {
                                model: 8
                                Text {
                                    text: "第 " + index + " 行 · 1080p · 245 MB"
                                    color: Theme.fgDefault
                                    font.family: Theme.fontFamilyUi
                                    font.pixelSize: Theme.fontSizeBody
                                    font.contextFontMerging: true
                                    lineHeightMode: Text.FixedHeight
                                    lineHeight: Theme.lineHeightBody
                                }
                            }
                        }
                    }
                }
            }
        }

        // 色板：派生色与状态色一眼看全
        Row {
            spacing: Theme.space2
            Repeater {
                model: [Theme.buttonPrimaryBg, Theme.buttonPrimaryBgHover, Theme.buttonPrimaryBgActive,
                    Theme.buttonDangerBg, Theme.buttonDangerBgHover, Theme.buttonDangerBgActive,
                    Theme.buttonDefaultBg, Theme.buttonDefaultBgHover, Theme.buttonDefaultBgActive,
                    Theme.buttonInvisibleBgHover, Theme.buttonInvisibleBgActive, Theme.buttonBgDisabled,
                    Theme.canvasDefault, Theme.canvasSubtle, Theme.canvasInset, Theme.borderDefault,
                    Theme.borderMuted, Theme.fgDefault, Theme.fgMuted, Theme.fgDisabled, Theme.accentFg,
                    Theme.accentEmphasis, Theme.accentMuted, Theme.successFg, Theme.successMuted,
                    Theme.dangerFg, Theme.dangerMuted, Theme.severeFg, Theme.severeMuted,
                    Theme.attentionFg, Theme.doneFg, Theme.doneMuted, Theme.neutralEmphasis,
                    Theme.neutralMuted, Theme.rowHover, Theme.thumbnailScrim]
                Rectangle {
                    required property var modelData
                    width: 32
                    height: 32
                    radius: Theme.radiusSm
                    color: modelData
                    border.width: Theme.borderWidth
                    border.color: Theme.borderDefault
                }
            }
        }

    }

    // 弹出层挂在 Overlay 上，不是 page 的子项：单独抓窗口才带得到它。
    ComboBox {
        id: popupCombo
        x: Theme.space5
        y: 820
        width: 240
        model: tierModel
    }

    ListModel {
        id: tierModel
        ListElement { text: "1080p · 245 MB" }
        ListElement { text: "720p · 118 MB" }
        ListElement { text: "480p · 62 MB" }
        ListElement { text: "360p · 31 MB" }
    }

    // 控件名 → 五个状态格。名字就是文件名前缀。
    readonly property var matrix: [
        { name: "button-primary", cells: [bpRest, bpHover, bpActive, bpFocus, bpDisabled] },
        { name: "button-default", cells: [bdRest, bdHover, bdActive, bdFocus, bdDisabled] },
        { name: "button-ghost", cells: [bgRest, bgHover, bgActive, bgFocus, bgDisabled] },
        { name: "button-danger", cells: [bxRest, bxHover, bxActive, bxFocus, bxDisabled] },
        { name: "textfield", cells: [tfRest, tfHover, tfActive, tfFocus, tfDisabled] },
        { name: "combobox", cells: [cbRest, cbHover, cbActive, cbFocus, cbDisabled] },
        { name: "checkbox", cells: [ckRest, ckHover, ckActive, ckFocus, ckDisabled] },
        { name: "checkbox-partial", cells: [ckPartial] },
        { name: "progressbar", cells: [pbRest, pbHover, pbActive, pbFocus, pbDisabled] },
        { name: "scrollbar", cells: [sbRest, sbHover, sbActive, sbInPane] }
    ]
    readonly property var stateNames: ["rest", "hover", "active", "focus", "disabled", "extra"]

    function test_gallery() {
        var schemes = [{ name: "light", value: Qt.ColorScheme.Light }, { name: "dark", value: Qt.ColorScheme.Dark }]

        for (var s = 0; s < schemes.length; ++s) {
            Qt.styleHints.colorScheme = schemes[s].value
            wait(500)
            console.log("GALLERY 主题", schemes[s].name, "| Theme.dark =", Theme.dark,
                        "| UI 字体", Theme.fontFamilyUi, "实际匹配", fontProbe.fontInfo.family,
                        "| 图标字体", Theme.fontFamilyIcon)

            for (var m = 0; m < matrix.length; ++m) {
                var entry = matrix[m]
                for (var c = 0; c < entry.cells.length; ++c) {
                    var control = entry.cells[c]
                    var state = stateNames[c]

                    if (state === "focus" && control.forceActiveFocus)
                        control.forceActiveFocus(Qt.TabFocusReason)
                    // hovered 只读，只能真把鼠标移过去；其余格先把鼠标挪到停泊处。
                    if (state === "hover")
                        mouseMove(control, control.width / 2, control.height / 2)
                    else
                        mouseMove(mousePark, 4, 4)
                    wait(450)

                    // 抓格子而不是控件：格子上有主题底色。
                    grabItem(control.parent, entry.name + "-" + state + "-" + schemes[s].name + ".png")
                }
            }

            popupCombo.popup.open()
            wait(700)
            grabItem(testCase.Window.window.contentItem, "combobox-popup-" + schemes[s].name + ".png")
            popupCombo.popup.close()
            wait(300)

            grabItem(page, "page-" + schemes[s].name + ".png")
        }

        Qt.styleHints.colorScheme = Qt.ColorScheme.Unknown

        // 每张图都必须真存盘：存盘失败会让样张变成"跑过但什么都没留下"的假绿。
        var expected = 4   // 每主题 popup 与整页各一张
        for (var e = 0; e < matrix.length; ++e)
            expected += matrix[e].cells.length * 2
        compare(savedCount, expected)
    }

    property int savedCount: 0

    function grabItem(item, fileName) {
        var saved = false
        item.grabToImage(function (result) {
            saved = result.saveToFile(fileName)
        })
        tryVerify(function () { return saved }, 5000, "存图失败：" + fileName)
        savedCount += 1
    }

    Text { id: fontProbe; visible: false; text: "Aa"; font.family: Theme.fontFamilyUi; font.pixelSize: Theme.fontSizeBody }
}
