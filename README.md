# Heron Engine

Heron Engine is a standalone, lightweight 3D game engine and scene editor built in C++20. It features a modular core (`Heron`), a Qt 6 studio editor (`HeronEditor`), hot-reloadable native C++ gameplay scripting (`GameProject`), Box3D rigid-body and heightfield physics, and a live **Model Context Protocol (MCP)** bridge for agentic game creation with Antigravity.

---

## Key Features & Recent Updates

### Studio Editor UI (`HeronEditor`)
- **Dark Slate Studio Theme:** Styled Qt 6 interface (`EditorStyle`) with custom `QPainter` vector icons, a centered Play/Stop transport bar, live `EDIT` / `PLAYING` state badge, `Scene` / `Game` viewport switcher, and status bar.
- **Scene Hierarchy Panel:** Live entity search filter, `+` quick-create menu (Empty Entity, Cube, Plane, Sphere, Camera, Point Light), context menu, and drag-and-drop parent-child reparenting (`RelationshipComponent`).
- **Properties Inspector:** Empty-selection placeholder, color-coded `X` / `Y` / `Z` horizontal Transform and Box Collider rows, hex-labeled color pickers, and a unified `Add Component` menu.
- **Terrain Sculptor:** Dockable 2x2 sculpting brush grid (`Raise`, `Lower`, `Flatten`, `Smooth`) with adjustable brush size and strength.
- **Content Browser:** Clean project file tree rooted to the active workspace or opened project directory.

### Antigravity AI / MCP Integration
- **Live Editor Bridge (`HeronBridgeServer`):** Embedded HTTP+JSON server inside `HeronEditor` listening on `http://127.0.0.1:45123` on the Qt main thread.
- **Stdio MCP Server (`tools/heron-mcp-server.mjs`):** Zero-dependency Node.js MCP server exposing 16 tools so Antigravity can inspect scenes, spawn entities, configure physics/lighting/cameras/audio/skyboxes, compile `GameProject` scripts, save `.heron` scenes, and start/stop Play mode live.
- **Workspace Skill:** `.gemini/skills/heron-game-builder/SKILL.md` documents the engine workflow for AI-assisted level and gameplay creation.

### Graphics, Physics, Audio & Scripting
- **Rendering:** Dual OpenGL / Vulkan abstraction (`RenderCommand`, `Shader`, `VertexArray`, `Texture`), procedural primitives (`Cube`, `Plane`, `Cylinder`, `Sphere`), custom `.obj` loading (`tinyobjloader`), directional lighting (`LightComponent`), and cubemap skyboxes (`SkyboxComponent`).
- **Terrain:** Procedural and heightmap-driven terrain generation (`TerrainGenerator`) with Box3D heightfield collision and live viewport sculpting.
- **Physics:** Erin Catto's **Box3D** (`RigidBody3DComponent`, `BoxCollider3DComponent`, static terrain heightfields).
- **Audio:** **miniaudio** (`AudioSystem`, `AudioComponent`) supporting multi-track playlists, Play, Shuffle, Loop, and full `.heron` YAML serialization.
- **Native C++ Scripting:** Subclass `Heron::ScriptableEntity` and register with `HERON_REGISTER_SCRIPT(MyScript)`. Compile and hot-reload `GameProject.dll` directly from the editor (`Ctrl+B` or **Compile**).
- **Serialization:** Human-readable YAML `.heron` scenes (`SceneSerializer` via `yaml-cpp`).

---

## Prerequisites

- **OS:** Windows 10/11 (x64)
- **Compiler & Build Tools:**
  - **MinGW-w64** (tested with GCC 15.1.0 from Qt Tools) + **Ninja** *(recommended when using the MinGW Qt kit)*, or **MSVC** (Visual Studio 2022/2026) with an MSVC Qt kit
  - **CMake 3.20+**
- **Qt 6:** `Qt6Core`, `Qt6Gui`, `Qt6Widgets`, `Qt6OpenGLWidgets`, `Qt6Network` (e.g., `D:\Qt\6.12.1\mingw_64`)
- **Vulkan SDK:** Installed locally (e.g., `D:\vulkan`). Update `VULKAN_SDK_PATH` in `Heron/CMakeLists.txt` if installed elsewhere.
- **Node.js:** v18+ (tested with v24.19.0) for running the MCP server.

---

## Setup & Build Instructions (MinGW + Qt 6)

### 1. Clone & Verify Dependencies
```powershell
git clone https://github.com/Hello-Mirage/Heron-Engine.git
cd Heron-Engine
```
Ensure the vendor libraries in `Heron/vendor/` are present (`box3d`, `entt`, `glad`, `glfw`, `glm`, `imgui`, `miniaudio`, `spdlog`, `stb_image`, `tinyobjloader`, `yaml-cpp`).

### 2. Configure with CMake & Ninja
Add MinGW and Ninja to your `PATH` (adjust paths to match your Qt and CMake/Ninja installations):
```powershell
$env:PATH = "D:\Qt\Tools\mingw1510_64\bin;C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;$env:PATH"

cmake -B build-mingw -G Ninja `
  -DCMAKE_C_COMPILER=gcc `
  -DCMAKE_CXX_COMPILER=g++ `
  -DCMAKE_PREFIX_PATH=D:\Qt\6.12.1\mingw_64 `
  "-DCMAKE_POLICY_VERSION_MINIMUM=3.5"
```
*(Note: `-DCMAKE_POLICY_VERSION_MINIMUM=3.5` is required on CMake 4.x for `yaml-cpp` compatibility.)*

### 3. Build the Engine, GameProject, and Editor
```powershell
cmake --build build-mingw --target Heron GameProject HeronEditor
```

### 4. Deploy Qt Runtime DLLs (First-Time Setup)
Run `windeployqt` so `HeronEditor.exe` has all required Qt6 and MinGW DLLs alongside it:
```powershell
D:\Qt\6.12.1\mingw_64\bin\windeployqt.exe .\build-mingw\HeronEditor\HeronEditor.exe
Copy-Item .\build-mingw\Heron\libHeron.dll .\build-mingw\HeronEditor\ -Force
Copy-Item .\build-mingw\Heron\vendor\box3d\bin\libbox3d.dll .\build-mingw\HeronEditor\ -Force
```

### 5. Launch the Editor
Run from the repository root (`D:\Heron-Engine`) so relative asset paths resolve cleanly:
```powershell
Start-Process -FilePath "D:\Heron-Engine\build-mingw\HeronEditor\HeronEditor.exe" -WorkingDirectory "D:\Heron-Engine"
```

---

## Connecting Heron Engine to Antigravity (MCP)

1. Copy or merge `tools/mcp_config.example.json` into your global Antigravity MCP config (`C:\Users\<YourUser>\.gemini\config\mcp_config.json`):
   ```json
   {
     "mcpServers": {
       "heron-engine": {
         "command": "node",
         "args": ["D:/Heron-Engine/tools/heron-mcp-server.mjs"]
       }
     }
   }
   ```
2. Reload MCP servers in Antigravity and start `HeronEditor.exe` (or let Antigravity launch it via `heron_launch_editor`).
3. Ask Antigravity to build a game, edit entities, write scripts in `GameProject/src/Game.cpp`, compile, and run Play mode.

### Available MCP Tools
- **Editor & Status:** `heron_launch_editor`, `heron_get_status`, `heron_set_view_mode`, `heron_play_scene`, `heron_stop_scene`, `heron_compile_scripts`
- **Scene Management:** `heron_new_scene`, `heron_open_scene`, `heron_save_scene`, `heron_list_entities`, `heron_list_scripts`
- **Entity & Component Editing:** `heron_create_entity`, `heron_delete_entity`, `heron_select_entity`, `heron_set_transform`, `heron_add_or_update_component`

---

## Project Structure

- `Heron/` - Core engine library (`libHeron.dll`): ECS, OpenGL/Vulkan renderers, Box3D physics, terrain, audio, serialization, scripting.
- `HeronEditor/` - Qt 6 studio editor (`HeronEditor.exe`), viewport, panels, theme, and `HeronBridgeServer`.
- `GameProject/` - Hot-reloadable C++ gameplay project (`GameProject.dll`).
- `sandbox/` - Standalone C++ sandbox test application.
- `tools/` - `heron-mcp-server.mjs` and `mcp_config.example.json`.
- `SkyGauntlet.heron` / `NeonRunner.heron` - Sample playable `.heron` scenes built via MCP.
