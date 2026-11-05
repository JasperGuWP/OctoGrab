# PROTOTYPE — 抛弃型探针，验证完就整个目录删掉，不合进 main。
# 结论（挑定哪一档按压）回写 docs/design/ui.md，代码不留。
qt_add_executable(motion_probe
    main.cpp
)

qt_add_qml_module(motion_probe
    URI MotionProbe
    VERSION 1.0
    QML_FILES
        MotionProbe.qml
        CandidateRow.qml
    IMPORTS
        TARGET octograb_ui
)

target_link_libraries(motion_probe PRIVATE
    Qt6::Quick
    Qt6::QuickControls2
    octograb_ui
)

# 探针跑真平台：offscreen 没有字体库，14px Segoe UI Variable 在 scale 下糊不糊这件事
# 只有在真平台上才问得出来（见 .agents/skills/qt-qml-visual-traps）。
add_test(NAME motion_probe_capture
    COMMAND motion_probe "${CMAKE_CURRENT_BINARY_DIR}/probe-shots" --capture
)
set_tests_properties(motion_probe_capture PROPERTIES
    ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1"
)
