qt_add_executable(octograb
    main.cpp
)

qt_add_qml_module(octograb
    URI OctoGrab
    QML_FILES
        Main.qml
    IMPORTS
        TARGET octograb_ui
)

target_link_libraries(octograb PRIVATE
    Qt6::Quick
    Qt6::QuickControls2
    octograb_ui
)
