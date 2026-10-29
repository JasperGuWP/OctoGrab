import QtQuick
import QtQuick.Templates as T

// 微信代理状态的常驻芯片（ui.md 屏幕骨架 7，票 08 建）。
//
// 常驻是因为系统代理会被别的程序改掉：不一直看得见，"代理在跑"这条承诺就立不住。
// 它是一个按钮而不是一格纯指示——点进去落到设置页的微信状态卡，起停在那儿做：
// 起停要过提权确认（ui.md 反馈三级：需要确认的走对话框），工具条上放不下那一层。
//
// 契约给芯片定的是两档（运行中 success / 已停止 severe）；票 08 补了两档过渡与失败
//（启动中 accent / 启动失败 danger），理由与回写见 ui.md 屏幕骨架 7。
// 文案与配色由调用方给，与状态卡上那一行共用 backendstatusmodel 里的同一张表。
T.AbstractButton {
    id: chip

    property string stateLabel
    // success / severe / accent / danger。
    property string tone

    readonly property color toneFg: tone === "success" ? Theme.successFg
            : tone === "danger" ? Theme.dangerFg
            : tone === "accent" ? Theme.accentFg
            : Theme.severeFg
    readonly property color toneBg: tone === "success" ? Theme.successMuted
            : tone === "danger" ? Theme.dangerMuted
            : tone === "accent" ? Theme.accentMuted
            : Theme.severeMuted

    // 视觉是 24px 的药丸，命中区撑到工具条那一档 32（ui.md 无障碍：命中区不许缩）。
    // 与 IconButton 同一个做法：background 铺满命中区、只负责悬停与焦点环，药丸画在 contentItem 里。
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
                    // 「视频号」这个前缀是芯片自己带的：工具条上光写"已停止"看不出停的是什么。
                    text: qsTr("视频号 %1").arg(chip.stateLabel)
                    color: chip.toneFg
                    font.family: Theme.fontFamilyUi
                    font.pixelSize: Theme.fontSizeMeta
                    font.weight: Theme.fontWeightSemibold
                    font.contextFontMerging: true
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
