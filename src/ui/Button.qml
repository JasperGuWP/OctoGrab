import QtQuick
import QtQuick.Controls.Basic as Basic

// ui.md「基础层」的 Button，四种角色变体。
// 图标不用 AbstractButton.icon（icon.name 走 freedesktop 主题，Windows 上静默空白）；
// 要图标按钮就让使用方自己塞 contentItem，宽度下限已经保证 24px 命中区。
Basic.Button {
    id: control

    enum Role { Primary, Default, Ghost, Danger }

    property int role: Button.Default

    // 填充型（primary / danger）禁用时换底色，非填充型只把字色降下去。
    readonly property bool filled: role === Button.Primary || role === Button.Danger

    readonly property color fillRest: role === Button.Primary ? Theme.buttonPrimaryBg
            : role === Button.Danger ? Theme.buttonDangerBg
            : role === Button.Ghost ? Theme.transparent
            : Theme.buttonDefaultBg
    readonly property color fillHover: role === Button.Primary ? Theme.buttonPrimaryBgHover
            : role === Button.Danger ? Theme.buttonDangerBgHover
            : role === Button.Ghost ? Theme.buttonInvisibleBgHover
            : Theme.buttonDefaultBgHover
    readonly property color fillActive: role === Button.Primary ? Theme.buttonPrimaryBgActive
            : role === Button.Danger ? Theme.buttonDangerBgActive
            : role === Button.Ghost ? Theme.buttonInvisibleBgActive
            : Theme.buttonDefaultBgActive
    readonly property color fill: !enabled ? (filled ? Theme.buttonBgDisabled : fillRest)
            : down ? fillActive
            : hovered ? fillHover
            : fillRest
    // 禁用的填充型按钮底是 fg.disabled，字必须留在 fg.onEmphasis，否则灰字压灰底等于没字。
    readonly property color labelColor: !enabled ? (filled ? Theme.fgOnEmphasis : Theme.fgDisabled)
            : role === Button.Primary ? Theme.buttonPrimaryFg
            : role === Button.Danger ? Theme.buttonDangerFg
            : Theme.buttonDefaultFg
    // 填充型的边框跟底色走：边框统一 1px，同色才看得出是"无边框"。
    readonly property color edgeColor: filled ? fill
            : role === Button.Ghost ? Theme.borderTransparent
            : Theme.buttonDefaultBorder

    // 按压手感：只缩 contentItem 与 background 两个子项，Control 自身几何不动——
    // 动效探针实测整控件 scale 会让命中区跟着变换收缩（0.98 档左右各让 0.52px、
    // 上下各 0.32px），最外圈那不到半像素的点击会被吞；只缩子项则 scale 恒 1，
    // 命中区与悬停区零变化。按下 fast、回弹 base 的不对称时序。见 ui.md「动效」。
    // 不能是 readonly：Behavior 在补间期间要往这个属性里写值。
    property real pressAmount: down ? Theme.pressScale : 1

    Behavior on pressAmount {
        NumberAnimation {
            duration: down ? Theme.durationFast : Theme.durationBase
            easing.bezierCurve: Theme.easingBezier
        }
    }

    // Basic 的公式再加上 24px 命中区下限：空文字的图标按钮靠 padding 也能撑到 24×32。
    implicitWidth: Math.max(Theme.hitAreaIcon, implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(Theme.hitAreaIcon, implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    horizontalPadding: Theme.space3
    verticalPadding: Theme.space1

    font.family: Theme.fontFamilyUi
    font.pixelSize: Theme.fontSizeBody
    font.weight: Theme.fontWeightRegular
    font.contextFontMerging: true

    contentItem: Text {
        text: control.text
        font: control.font
        color: control.labelColor
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.lineHeightBody
        elide: Text.ElideRight
        scale: control.pressAmount
        transformOrigin: Item.Center
    }

    background: ControlSurface {
        implicitHeight: Theme.controlHeight
        cornerRadius: Theme.radiusMd
        // 底要接算好的 fill 而不是 fillRest：fill 里才有禁用态的降级，
        // 接 fillRest 会让禁用的主按钮画成和静置一模一样（票 02 的第一屏上抓到的）。
        fill: control.fill
        fillHover: control.fillHover
        fillActive: control.fillActive
        edge: control.edgeColor
        hovered: control.hovered
        pressed: control.down
        interactive: control.enabled
        focused: control.visualFocus
        scale: control.pressAmount
        transformOrigin: Item.Center
    }
}
