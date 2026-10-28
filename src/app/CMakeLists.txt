qt_add_executable(octograb
    main.cpp
)

qt_add_qml_module(octograb
    URI OctoGrab
    QML_FILES
        Main.qml
        SettingsPage.qml
    # 只有 AppSession 带 QML_ELEMENT：它是 QML 面前那一层，也是全项目唯一链接 Qml 的类型。
    SOURCES
        appsession.h
        appsession.cpp
    IMPORTS
        TARGET octograb_ui
        # 设置页选目录用 QtQuick.Dialogs 的 FolderDialog。声明在 IMPORTS 里，
        # qmldir 与 windeployqt 才看得到这条依赖；它的类型名（FolderDialog 等）
        # 不与 OctoGrab.UI 里任何控件重名，不会像 QtQuick.Controls 那样制造二义性。
        QtQuick.Dialogs
)

# EntryListModel、BackendStatusModel 与 tierchoices 不带任何 QML 宏，只依赖 QtCore，
# 所以 tests/ 下的测试能把这些 .cpp 直接编进去，在无 GUI 的环境里跑。
target_sources(octograb PRIVATE
    backendstatusmodel.h
    backendstatusmodel.cpp
    entrylistmodel.h
    entrylistmodel.cpp
    tierchoices.h
    tierchoices.cpp
)

target_link_libraries(octograb PRIVATE
    Qt6::Quick
    Qt6::QuickControls2
    octograb_ui
    octograb_core
)
