import QtQuick
import QtQuick.Templates as T

// 「待挑选 N 条」重开芯片（ui.md 屏幕骨架 11，票 18 建，ADR-0011）。
//
// 解析窗关即藏：批次留在内存里，这颗芯片是它唯一的重开入口。窗口开着时不出现
// （重开入口在窗口可见时是冗余）。三档：待挑选 neutral / 正在解析 accent / 解析失败 danger——
// 失败是需要修复的信息，把它的唯一住所藏到没有入口等于把信息弄丢，所以 danger 档保留。
//
// 形状参照 ProxyChip（24px 药丸、命中区撑到工具条那一档 32）；文案与配色由调用方给，
// 状态源在 AppSession（可勾行数、resolving 标志、解析失败事实）。
T.AbstractButton {
    id: chip

    property string stateLabel
    // neutral / accent / danger。
    property string tone

    readonly property color toneFg: tone === "danger" ? Theme.dangerFg
            : tone === "accent" ? Theme.accentFg
            : Theme.fgMuted
    readonly property color toneBg: tone === "danger" ? Theme.dangerMuted
            : tone === "accent" ? Theme.accentMuted
            : Theme.neutralMuted

    implicitWidth: pill.implicitWidth + Theme.space2 * 2
    implicitHeight: Theme.hitAreaToolbar
    padding: 0

    contentItem: Item {
        implicitWidth: pill.implicitWidth
        implicitHeight: pill.implicitHeight

        Rectangle {
            id: pill

            anchors.centerIn: parent
            implicitWidth: caption.implicitWidth + Theme.space2 * 2
            implicitHeight: Theme.lineHeightMeta + Theme.space1 * 2
            radius: Theme.radiusFull
            color: chip.toneBg

            Row {
                id: caption

                anchors.centerIn: parent
                spacing: Theme.space1

                Rectangle {
                    width: Theme.space2
                    height: Theme.space2
                    anchors.verticalCenter: parent.verticalCenter
                    radius: Theme.radiusFull
                    color: chip.toneFg
                }

                Text {
                    text: chip.stateLabel
                    color: chip.toneFg
                    font.pixelSize: Theme.fontSizeMeta
                    font.weight: Theme.fontWeightSemibold
                    font.contextFontMerging: true
                    // 条数是数字列，等宽字形才不会 N 每变一次整颗芯片就晃一下。
                    font.features: Theme.fontFeaturesTabular
                    verticalAlignment: Text.AlignVCenter
                    lineHeightMode: Text.FixedHeight
                    lineHeight: Theme.lineHeightMeta
                }
            }
        }
    }

    background: ControlSurface {
        cornerRadius: Theme.radiusFull
        fill: Theme.transparent
        fillHover: Theme.buttonInvisibleBgHover
        fillActive: Theme.buttonInvisibleBgActive
        edge: Theme.borderTransparent
        hovered: chip.hovered
        pressed: chip.down
        interactive: chip.enabled
        focused: chip.visualFocus
    }
}