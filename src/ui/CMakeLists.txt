qt_add_library(octograb_ui STATIC)

# Theme 是单例：源属性必须在 qt_add_qml_module 之前设，否则生成的 qmldir 里不会写 singleton 指令。
set_source_files_properties(Theme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(octograb_ui
    URI OctoGrab.UI
    # 纯 QML 模块，没有 C++ 类型要注册：不生成插件。留默认值会让 qmldir 写上
    # plugin octograb_uiplugin，而静态库形态下引擎在 :/qt/qml/OctoGrab/UI 找不到这个动态插件，
    # 整个 import 连带 OctoGrab 一起失败。
    NO_PLUGIN
    QML_FILES
        Theme.qml
        ControlSurface.qml
        FocusRing.qml
        Button.qml
        CheckBox.qml
        ComboBox.qml
        ProgressBar.qml
        ScrollBar.qml
        TextField.qml
)

# 纯 QML 模块：控件基线（QtQuick.Controls.Basic）是运行时按模块名加载的，
# 这里只需要 Qt6::Quick 提供 QML 引擎与类型注册。
target_link_libraries(octograb_ui PUBLIC
    Qt6::Quick
)
