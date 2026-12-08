project(HeronLauncher)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 COMPONENTS Core Gui Widgets REQUIRED)

add_executable(HeronLauncher
    src/main.cpp
    src/LauncherWindow.h
    src/LauncherWindow.cpp
    ../HeronEditor/src/EditorStyle.h
    ../HeronEditor/src/EditorStyle.cpp
)

target_link_libraries(HeronLauncher PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)

target_include_directories(HeronLauncher PRIVATE
    ../HeronEditor/src
)

target_compile_options(HeronLauncher PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/Zc:__cplusplus /utf-8>)

if(TARGET HeronEditor)
    add_custom_command(TARGET HeronLauncher POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:HeronLauncher>
        $<TARGET_FILE_DIR:HeronEditor>
    )
endif()
