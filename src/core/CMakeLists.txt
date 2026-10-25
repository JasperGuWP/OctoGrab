qt_add_library(octograb_core STATIC
    include/core/backendadapter.h
    include/core/backendid.h
    include/core/mediaentry.h
    include/core/medialibrary.h
    include/core/applicationservice.h
    include/core/tier.h
    include/core/ytdlpoutput.h
    include/core/ytdlpadapter.h
    applicationservice.cpp
    backendid.cpp
    medialibrary.cpp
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
