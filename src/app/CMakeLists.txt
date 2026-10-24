qt_add_executable(octograb
    main.cpp
)

qt_add_qml_module(octograb
    URI OctoGrab
    QML_FILES
        Main.qml
)

target_link_libraries(octograb PRIVATE
    Qt6::Quick
)
