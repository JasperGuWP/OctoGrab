qt_add_library(octograb_core STATIC
    include/core/backendadapter.h
    include/core/backendid.h
    include/core/douyinadapter.h
    include/core/douyinoutput.h
    include/core/mediaentry.h
    include/core/medialibrary.h
    include/core/applicationservice.h
    include/core/platform.h
    include/core/router.h
    include/core/routedentry.h
    include/core/tier.h
    include/core/ytdlpoutput.h
    include/core/ytdlpadapter.h
    applicationservice.cpp
    backendid.cpp
    douyinadapter.cpp
    douyinoutput.cpp
    medialibrary.cpp
    platform.cpp
    router.cpp
    ytdlpoutput.cpp
    ytdlpadapter.cpp
)

target_include_directories(octograb_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# 应用服务层与适配器只依赖 QtCore：QProcess、QJsonDocument 都在这里，不链接 Gui / Quick / Qml。
target_link_libraries(octograb_core
    PUBLIC
        Qt6::Core
)
