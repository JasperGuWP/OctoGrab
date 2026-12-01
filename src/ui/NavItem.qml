import QtQuick
import QtQuick.Controls.Basic as Basic

// 设置窗左栏的竖向导航行（v0.2 票 02，ui.md 组件归属表）。持久选中态是基础层的新形状：
// Button 四档 role 没有它，TabButton 是横向指示条语义，MenuItem 菜单专用。
// 选中 treatment 照 MenuItem 的 checked：accentMuted 持久底 + accentFg 半粗（中文不用 700）；
// 悬停/按下走既有叠加层淡入，焦点环跟底走（ControlSurface 一次给全）。
//
// 刻意不 checkable：checked 由调用方绑到选中下标，点击不自翻——自翻会打断调用方的绑定
// （与设置窗输入框「初值取一次自己管」同一个坑的反面）。选中以 clicked 递出去。
// 键盘：Tab 聚焦 + Space/Enter 选中。AbstractButton 只认空格不认回车（票 19 真窗口实测，
// SaveLocationPath 同款坑），Enter 那路用 Keys 补；StrongFocus 才进得了 Tab 链
// （Control 默认 NoFocus）。不做组内 roving focus：五个分类 Tab 五下就到。
Basic.AbstractButton {
    id: control

    implicitWidth: Math.max(Theme.hitAreaToolbar,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Theme.controlHeight
    leftPadding: Theme.space3
    rightPadding: Theme.space3
    verticalPadding: Theme.space1

    focusPolicy: Qt.StrongFocus
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()

    font.pixelSize: Theme.fontSizeBody
    font.weight: control.checked ? Theme.fontWeightSemibold : Theme.fontWeightRegular
    font.contextFontMerging: true

    contentItem: Text {
        text: control.text
        font: control.font
        color: !control.enabled ? Theme.fgDisabled
               : control.checked ? Theme.accentFg
               : Theme.fgDefault
        horizontalAlignment: Text.AlignLeft
        verticalAlignment: Text.AlignVCenter
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.lineHeightBody
        elide: Text.ElideRight
    }

    background: ControlSurface {
        implicitHeight: Theme.controlHeight
        cornerRadius: Theme.radiusSm
        fill: control.checked ? Theme.accentMuted : Theme.transparent
        fillHover: Theme.buttonInvisibleBgHover
        fillActive: Theme.buttonInvisibleBgActive
        edge: Theme.borderTransparent
        // 选中项不叠悬停底（同 TabButton 的理由）：它已经有持久底与 accent 字色，
        // 再叠一层会让人以为还能再选一次。
        hovered: control.hovered && !control.checked
        pressed: control.down
        interactive: control.enabled
        focused: control.visualFocus
    }
}