import QtQuick

// 控件的标准底：1px 边框 + 圆角 + 悬停/按压叠加层 + 焦点环，四条契约一次给全。
//
// 基础层控件的背景一律用它。焦点环跟着底走，就不会出现"新控件忘了画环"——
// 忘画环和忘画底是同一件事，而后者一眼就看得见。
//
// 只画底，不管底色怎么来：配色由使用方按角色算好传进来（交互态也传布尔，
// 因为 Control 有 hovered 而 down 只有 AbstractButton 才有，这里不假设宿主类型）。
Rectangle {
    id: surface

    property color fill: Theme.canvasDefault
    property color fillHover: fill
    property color fillActive: fill
    property color edge: Theme.borderDefault
    property real cornerRadius: Theme.radiusMd

    property bool hovered: false
    property bool pressed: false
    property bool interactive: true
    // 焦点环绑哪个：按钮那类只管键盘聚焦的绑 visualFocus，输入框那类点一下就该显环的绑 activeFocus。
    property bool focused: false

    radius: cornerRadius
    color: fill
    border.width: Theme.borderWidth
    border.color: edge

    // 悬停与按压是叠加层淡入淡出，不给 color 做补间：ui.md 只允许动 opacity 与 transform。
    // 不写 visible: opacity > 0 那类门闩：opacity 为 0 本来就不画东西，而那条绑定实测不会
    // 跟着 opacity 重算，会把整层（连焦点环）留在 visible=false 上。
    Rectangle {
        id: overlayRect

        anchors.fill: parent
        radius: surface.cornerRadius
        color: surface.pressed ? surface.fillActive : surface.fillHover
        opacity: surface.interactive && (surface.pressed || surface.hovered) ? 1 : 0

        Behavior on opacity {
            NumberAnimation { duration: Theme.durationFast; easing.bezierCurve: Theme.easingBezier }
        }
    }

    FocusRing {
        id: focusRing

        anchors.fill: parent
        cornerRadius: surface.cornerRadius
        opacity: surface.focused ? 1 : 0

        // 与同底的悬停层同一条时间轴：环硬切而悬停渐变，Tab 导航时就是同一个组件两条时间轴。
        Behavior on opacity {
            NumberAnimation { duration: Theme.durationFast; easing.bezierCurve: Theme.easingBezier }
        }
    }

    // hover / active 两态只体现在这两个子项上，而 hovered 在真控件上是只读的（只能靠真鼠标），
    // 所以把它们开出来给测试与少数要微调的控件用。
    readonly property alias overlay: overlayRect
    readonly property alias ring: focusRing
}
