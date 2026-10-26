import QtQuick
import QtQuick.Templates as T
import QtQuick.Controls.Basic as Basic

// 对话框（ui.md 基础层）：需要用户确认的动作走这里——票 03 的删除确认，票 08 的提权确认。
// 能就地修复的走内联提示，不用对话框；跨窗口的异步完成才用 toast（契约「反馈三级」）。
//
// 分层不出阴影：1px border.default + canvas.default 底压在遮罩上。
// 模态遮罩的颜色走 overlay.backdrop（[本项目新增]，与缩略图遮罩同族的黑遮罩）。
Basic.Dialog {
    id: control

    // 400 = 两个控件隐式宽：够放一句标题、一段说明与两个按钮，再宽就成了空房间。
    implicitWidth: Theme.controlImplicitWidth * 2
    padding: Theme.space4
    modal: true
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside

    T.Overlay.modal: Rectangle {
        color: Theme.overlayBackdrop
    }

    font.family: Theme.fontFamilyUi
    font.pixelSize: Theme.fontSizeBody
    font.weight: Theme.fontWeightRegular
    font.contextFontMerging: true

    // 标题走 16px 分组标题档。Basic 的默认 header 是配 palette 的 Label，
    // 与 Theme 是两套来源，所以这里自己画。
    header: Item {
        implicitWidth: titleText.implicitWidth + Theme.space4 * 2
        implicitHeight: titleText.implicitHeight + Theme.space4
        visible: control.title.length > 0

        Text {
            id: titleText

            x: Theme.space4
            y: Theme.space4
            width: parent.width - Theme.space4 * 2
            text: control.title
            color: Theme.fgDefault
            font.family: Theme.fontFamilyUi
            font.pixelSize: Theme.fontSizeSection
            font.weight: Theme.fontWeightSemibold
            font.contextFontMerging: true
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.lineHeightSection
            wrapMode: Text.Wrap
        }
    }

    background: Rectangle {
        radius: Theme.radiusLg
        color: Theme.canvasDefault
        border.width: Theme.borderWidth
        border.color: Theme.borderDefault
    }
}
