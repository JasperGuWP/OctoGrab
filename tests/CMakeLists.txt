qt_add_executable(tst_applicationservice
    tst_applicationservice.cpp
    fakebackendadapter.cpp
    fakebackendadapter.h
)

target_link_libraries(tst_applicationservice PRIVATE
    Qt6::Test
    octograb_core
)

qt_add_executable(tst_ytdlpadapter
    tst_ytdlpadapter.cpp
)

target_link_libraries(tst_ytdlpadapter PRIVATE
    Qt6::Test
    octograb_core
)

# 录制 fixture 就地读取，不复制到构建目录：复制品会与仓库里的原件悄悄跑偏。
target_compile_definitions(tst_ytdlpadapter PRIVATE
    OCTOGRAB_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
)

foreach(test IN ITEMS tst_applicationservice tst_ytdlpadapter)
    add_test(NAME ${test} COMMAND ${test})

    # Qt 在 stderr 不是控制台时会丢弃 QTest 的输出，ctest 里失败的测试就会一点诊断信息都没有。
    set_tests_properties(${test} PROPERTIES
        ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1"
    )
endforeach()
