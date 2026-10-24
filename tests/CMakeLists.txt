qt_add_executable(tst_applicationservice
    tst_applicationservice.cpp
    fakebackendadapter.cpp
    fakebackendadapter.h
)

target_link_libraries(tst_applicationservice PRIVATE
    Qt6::Test
    octograb_core
)

add_test(
    NAME tst_applicationservice
    COMMAND tst_applicationservice
)

# Qt 在 stderr 不是控制台时会丢弃 QTest 的输出，ctest 里失败的测试就会一点诊断信息都没有。
set_tests_properties(tst_applicationservice PROPERTIES
    ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1"
)
