import QtQuick
import QtQuick.Controls.Basic as Basic

Basic.TextField {
    id: control

    // TextField 的 QML 原型是 TextInput 而不是 Control，没有 horizontalPadding / verticalPadding，
    // 只能用四条边各自的 padding。
    padding: Theme.space1
    leftPadding: Theme.space2
    rightPadding: Theme.space2

    font.family: Theme.fontFamilyUi
    font.pixelSize: Theme.fontSizeBody
    font.weight: Theme.fontWeightRegular
    font.contextFontMerging: true

    color: enabled ? Theme.fgDefault : Theme.fgDisabled
    selectionColor: Theme.accentEmphasis
    selectedTextColor: Theme.fgOnEmphasis
    placeholderTextColor: Theme.fgMuted
    verticalAlignment: TextInput.AlignVCenter

    // 内凹底：ui.md 把 canvas.inset 指给粘贴框与搜索框。
    // 焦点环绑 activeFocus 而不是只管键盘的 visualFocus：输入框点一下就该显环。
    background: ControlSurface {
        implicitWidth: Theme.controlImplicitWidth
        implicitHeight: Theme.controlHeight
        cornerRadius: Theme.radiusMd
        fill: control.enabled ? Theme.canvasInset : Theme.canvasSubtle
        edge: control.enabled ? Theme.borderDefault : Theme.borderMuted
        interactive: control.enabled
        focused: control.activeFocus
    }
}
