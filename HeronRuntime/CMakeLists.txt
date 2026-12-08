project(HeronRuntime)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 COMPONENTS Core Gui Widgets OpenGLWidgets Network REQUIRED)

add_executable(HeronRuntime
    src/main.cpp
    ../HeronEditor/src/ViewportWidget.h
    ../HeronEditor/src/ViewportWidget.cpp
)

target_compile_definitions(HeronRuntime PRIVATE HERON_RUNTIME_ONLY)

target_link_libraries(HeronRuntime PRIVATE
    Heron
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::OpenGLWidgets
    Qt6::Network
)

target_compile_options(HeronRuntime PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/Zc:__cplusplus /utf-8>)
if(MINGW)
    target_compile_options(HeronRuntime PRIVATE -Wa,-mbig-obj)
endif()

target_include_directories(HeronRuntime PRIVATE
    ../HeronEditor/src
    ../Heron/vendor/glad/include
    ../Heron/vendor/tinyobjloader
)

add_custom_command(TARGET HeronRuntime POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    $<TARGET_FILE:Heron>
    $<TARGET_FILE_DIR:HeronRuntime>
)

if(TARGET HeronEditor)
    add_custom_command(TARGET HeronRuntime POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:HeronRuntime>
        $<TARGET_FILE_DIR:HeronEditor>
    )
endif()
