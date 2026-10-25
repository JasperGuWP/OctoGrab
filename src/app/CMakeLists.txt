qt_add_executable(octograb
    main.cpp
)

qt_add_qml_module(octograb
    URI OctoGrab
    QML_FILES
        Main.qml
    # 只有 AppSession 带 QML_ELEMENT：它是 QML 面前那一层，也是全项目唯一链接 Qml 的类型。
    SOURCES
        appsession.h
        appsession.cpp
    IMPORTS
        TARGET octograb_ui
)

# EntryListModel 与 tierchoices 不带任何 QML 宏，只依赖 QtCore，
# 所以 tests/tst_entrylist.cpp 能把这两个 .cpp 直接编进去，在无 GUI 的环境里跑。
target_sources(octograb PRIVATE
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
