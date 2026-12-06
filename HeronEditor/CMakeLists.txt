project(HeronEditor)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# Find Qt6
find_package(Qt6 COMPONENTS Core Gui Widgets OpenGLWidgets Network REQUIRED)

add_executable(HeronEditor
    src/main.cpp
    src/EditorStyle.h
    src/EditorStyle.cpp
    src/EditorUndo.h
    src/HeronBridgeServer.h
    src/HeronBridgeServer.cpp
    src/EditorWindow.h
    src/EditorWindow.cpp
    src/ViewportWidget.h
    src/ViewportWidget.cpp
    src/SceneHierarchyPanel.h
    src/SceneHierarchyPanel.cpp
    src/PropertiesPanel.h
    src/PropertiesPanel.cpp
    src/TerrainEditorPanel.h
    src/TerrainEditorPanel.cpp
    src/ContentBrowserPanel.h
    src/ContentBrowserPanel.cpp
)

target_link_libraries(HeronEditor PRIVATE
    Heron
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::OpenGLWidgets
    Qt6::Network
)

target_compile_options(HeronEditor PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/Zc:__cplusplus /utf-8>)
if(MINGW)
    target_compile_options(HeronEditor PRIVATE -Wa,-mbig-obj)
endif()
target_include_directories(HeronEditor PRIVATE 
    ../Heron/vendor/glad/include
    ../Heron/vendor/tinyobjloader
)

add_custom_command(TARGET HeronEditor POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    $<TARGET_FILE:Heron>
    $<TARGET_FILE_DIR:HeronEditor>
)

