cmake_minimum_required(VERSION 3.12)
project(Whiteboard VERSION 2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ============================================================
# Qt5 配置 - 修改此路径为你的Qt安装目录
# ============================================================
# set(Qt5_DIR "C:/Qt/5.15.2/msvc2017_64/lib/cmake/Qt5")
# 或使用环境变量 QTDIR

find_package(Qt5 REQUIRED COMPONENTS
    Core Gui Widgets PrintSupport Svg WebEngineWidgets
)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# 包含目录
include_directories(
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/core
    ${CMAKE_SOURCE_DIR}/src/modules/undo
    ${CMAKE_SOURCE_DIR}/src/modules/layers
    ${CMAKE_SOURCE_DIR}/src/modules/export
    ${CMAKE_SOURCE_DIR}/src/modules/webpage
    ${CMAKE_SOURCE_DIR}/src/modules/shapes
    ${CMAKE_SOURCE_DIR}/src/modules/calligraphy
    ${CMAKE_SOURCE_DIR}/src/tools
    ${CMAKE_SOURCE_DIR}/src/ui
)

# 源文件
file(GLOB_RECURSE SOURCES
    "src/*.cpp"
    "src/*.h"
    "resources/*.qrc"
)

add_executable(Whiteboard WIN32 ${SOURCES})

target_link_libraries(Whiteboard PRIVATE
    Qt5::Core
    Qt5::Gui
    Qt5::Widgets
    Qt5::PrintSupport
    Qt5::Svg
    Qt5::WebEngineWidgets
)

# Windows特定设置
if(WIN32)
    set_target_properties(Whiteboard PROPERTIES
        WIN32_EXECUTABLE TRUE
    )
    # MSVC2017 设置
    if(MSVC)
        target_compile_options(Whiteboard PRIVATE
            /W3 /wd4100 /wd4189 /wd4458
            /MP      # 多核编译
            /utf-8   # 源码UTF-8，支持中文注释和字符串
        )
        add_definitions(-D_CRT_SECURE_NO_WARNINGS)
        add_definitions(-DUNICODE -D_UNICODE)
    endif()
endif()

# 输出路径
set_target_properties(Whiteboard PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

message(STATUS "Qt5 白板工具配置完成")
message(STATUS "项目版本：${PROJECT_VERSION}")
