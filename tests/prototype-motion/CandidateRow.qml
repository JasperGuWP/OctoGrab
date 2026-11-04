import QtQuick

// PROTOTYPE — 抛弃型。一行 = 一种按压候选，右边三个按钮都能真点。
//
// 三种机制互斥：整控件 scale / 整控件 transform:Translate 下压 / 只缩 contentItem 与 background。
// 位移那一档走 transform 而不是 y，因为 ui.md 的硬规则只放行 opacity 与 transform。
Rectangle {
    id: row

    property string label: ""
    property string note: ""
    property real pressScale: 1        // 1 = 不缩放（基线行）
    property real pressDy: 0           // >0 = 按下时下压这么多 px
    property bool childrenOnly: false  // true = Control 自身几何不动，只缩两个子项
    property int inDuration: Theme.durationFast
    property int outDuration: Theme.durationBase

    property string hitReadout: "命中区：未测"

    readonly property alias primary: primaryBtn

    height: 96
    radius: Theme.radiusMd
    color: Theme.canvasSubtle
    border.width: Theme.borderWidth
    border.color: Theme.borderDefault

    function setDown(on) {
        primaryBtn.down = on
        defaultBtn.down = on
        iconBtn.down = on
    }

    // mapToItem 走的是含变换的矩阵，所以量出来的就是缩放/位移之后的真实命中几何。
    function measureRest() {
        var wasDown = primaryBtn.down
        primaryBtn.down = false
        restTl = primaryBtn.mapToItem(row, 0, 0)
        restBr = primaryBtn.mapToItem(row, primaryBtn.width, primaryBtn.height)
        primaryBtn.down = wasDown
        refreshHit()
    }

    function refreshHit() {
        var tl = primaryBtn.mapToItem(row, 0, 0)
        var br = primaryBtn.mapToItem(row, primaryBtn.width, primaryBtn.height)
        var rw = restBr.x - restTl.x
        var rh = restBr.y - restTl.y
        var w = br.x - tl.x
        var h = br.y - tl.y
        console.log("HIT " + label + " down=" + primaryBtn.down
                + " scale=" + primaryBtn.scale.toFixed(4)
                + " pressAmount=" + primaryBtn.pressAmount.toFixed(4)
                + " tl=" + tl.x.toFixed(2) + "," + tl.y.toFixed(2)
                + " br=" + br.x.toFixed(2) + "," + br.y.toFixed(2))
        hitReadout = "命中区 " + rw.toFixed(1) + "×" + rh.toFixed(1) + " → "
                + w.toFixed(1) + "×" + h.toFixed(1)
                + "   左右各内缩 " + ((rw - w) / 2).toFixed(2) + "px"
                + "，上下各 " + ((rh - h) / 2).toFixed(2) + "px"
                // 下压档不缩尺寸，它的代价是顶边整段让出去：单独报，别混进内缩里装成 0。
                + "   顶边位移 +" + (tl.y - restTl.y).toFixed(2) + "px"
    }

    property point restTl: Qt.point(0, 0)
    property point restBr: Qt.point(0, 0)

    Component.onCompleted: measureRest()

    // 按压动画要落定了再量，否则量到的是补间的起点。
    // 只在还按着的时候刷：松手后再刷一次会把按压态的测量值覆盖回静置值，
    // 窗口上就永远看到「内缩 0.00px」——第一版探针就是这么骗过自己的。
    Timer {
        id: settleTimer
        interval: Math.max(row.inDuration, row.outDuration) + 150
        onTriggered: {
            if (primaryBtn.down)
                row.refreshHit()
        }
    }

    Text {
        id: labelText

        x: Theme.space3
        y: Theme.space2
        width: 250
        text: row.label
        color: Theme.fgDefault
        font.family: Theme.fontFamilyUi
        font.pixelSize: Theme.fontSizeBody
        font.weight: Theme.fontWeightSemibold
        font.contextFontMerging: true
    }

    Text {
        id: noteText

        x: Theme.space3
        y: labelText.y + labelText.height + 2
        width: 250
        text: row.note
        color: Theme.fgMuted
        font.family: Theme.fontFamilyUi
        font.pixelSize: Theme.fontSizeMeta
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.lineHeightMeta
        font.contextFontMerging: true
        wrapMode: Text.Wrap
    }

    Text {
        id: hitText

        x: Theme.space3
        y: row.height - Theme.space2 - height
        width: 700
        text: row.hitReadout
        color: Theme.fgMuted
        font.family: Theme.fontFamilyMono
        font.pixelSize: Theme.fontSizeMeta
        font.features: { "tnum": 1 }
    }

    Row {
        x: 280
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space4

        // 每个按钮套一层固定尺寸的 wrapper：位移档要动 transform，wrapper 保证它不碰邻居。
        Item {
            width: primaryBtn.width + Theme.space2
            height: 56

            Button {
                id: primaryBtn

                // 一条补间喂两个机制：整控件 scale 与只缩子项读的是同一个动画值，不会失步。
                property real pressAmount: down ? row.pressScale : 1

                anchors.horizontalCenter: parent.horizontalCenter
                y: (parent.height - height) / 2
                role: Button.Primary
                text: "下载"
                transformOrigin: Item.Center
                scale: row.childrenOnly ? 1 : pressAmount
                contentItem.transformOrigin: Item.Center
                contentItem.scale: row.childrenOnly ? pressAmount : 1
                background.transformOrigin: Item.Center
                background.scale: row.childrenOnly ? pressAmount : 1

                transform: Translate {
                    y: primaryBtn.down ? row.pressDy : 0

                    Behavior on y {
                        NumberAnimation {
                            duration: primaryBtn.down ? row.inDuration : row.outDuration
                            easing.bezierCurve: Theme.easingBezier
                        }
                    }
                }

                Behavior on pressAmount {
                    NumberAnimation {
                        duration: primaryBtn.down ? row.inDuration : row.outDuration
                        easing.bezierCurve: Theme.easingBezier
                    }
                }

                onDownChanged: settleTimer.restart()
            }
        }

        Item {
            width: defaultBtn.width + Theme.space2
            height: 56

            Button {
                id: defaultBtn

                property real pressAmount: down ? row.pressScale : 1

                anchors.horizontalCenter: parent.horizontalCenter
                y: (parent.height - height) / 2
                role: Button.Default
                text: "重试"
                transformOrigin: Item.Center
                scale: row.childrenOnly ? 1 : pressAmount
                contentItem.transformOrigin: Item.Center
                contentItem.scale: row.childrenOnly ? pressAmount : 1
                background.transformOrigin: Item.Center
                background.scale: row.childrenOnly ? pressAmount : 1

                transform: Translate {
                    y: defaultBtn.down ? row.pressDy : 0

                    Behavior on y {
                        NumberAnimation {
                            duration: defaultBtn.down ? row.inDuration : row.outDuration
                            easing.bezierCurve: Theme.easingBezier
                        }
                    }
                }

                Behavior on pressAmount {
                    NumberAnimation {
                        duration: defaultBtn.down ? row.inDuration : row.outDuration
                        easing.bezierCurve: Theme.easingBezier
                    }
                }
            }
        }

        Item {
            width: iconBtn.width + Theme.space2
            height: 56

            IconButton {
                id: iconBtn

                property real pressAmount: down ? row.pressScale : 1

                anchors.horizontalCenter: parent.horizontalCenter
                y: (parent.height - height) / 2
                glyph: "\uE74D"
                danger: true
                transformOrigin: Item.Center
                scale: row.childrenOnly ? 1 : pressAmount
                contentItem.transformOrigin: Item.Center
                contentItem.scale: row.childrenOnly ? pressAmount : 1
                background.transformOrigin: Item.Center
                background.scale: row.childrenOnly ? pressAmount : 1

                Behavior on pressAmount {
                    NumberAnimation {
                        duration: iconBtn.down ? row.inDuration : row.outDuration
                        easing.bezierCurve: Theme.easingBezier
                    }
                }
            }
        }
    }
}
