# 视觉 token 经 QML 单例 Theme 提供

界面需要浅/深双主题（对标现代桌面应用的期待，也是 ADR-0004 选 QML 换"更现代质感"的兑现），token 的落地方式有四种：Qt Quick Controls 的自定义 Style 包、`Qt.application.palette`、C++ QObject 暴露 `Q_PROPERTY`、纯 QML 单例。决定用纯 QML 单例 `Theme`——每个 token 是一个响应式属性，色值按 `Qt.styleHints.colorScheme` 三元取值。

palette 覆盖不到徽章底、进度条、缩略图遮罩这类自绘内容，且它的槽位语义（`Window`/`Button`/`Highlight`）与界面用的 Primer 语义（`fg`/`canvas`/`border`）不同名；自定义 Style 包要为单窗口应用建独立模块、文档薄；token 是静态值加一个绑定，没有 C++ 才能做的事。

代价：QML 单例属性名不能带点，`fg.muted` 只能写成 `Theme.fgMuted`，所以文档名与代码名靠固定映射 `group.role → groupRole` 对应；嵌套 `var` 对象里的颜色不是响应式的，主题切换不会重绑，故必须扁平。单例属性变化会触发全窗口重绑，切换时付一次重排开销。
