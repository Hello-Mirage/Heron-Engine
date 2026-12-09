# Heron Engine

Heron Engine is a versatile, lightweight 3D game engine and studio toolset built in C++20. It includes a modular runtime library (`Heron`), a Qt 6 studio editor (`HeronEditor`), a Qt 6 project hub (`HeronLauncher`), a standalone game player (`HeronRuntime`), Lua 5.4 and hot-reloadable native C++ gameplay scripting, Erin Catto's Box3D rigid-body/heightfield physics, and a live **Model Context Protocol (MCP)** bridge for agentic game creation.

---

## Key Features

### Project Hub & Standalone Export (`HeronLauncher` & `HeronRuntime`)
- **Project Hub (`HeronLauncher.exe`):** Manage recent projects, open existing folders from disk (`project.heronproj`), scaffold new projects from built-in templates (`Off-Road Rally`, `3D Terrain`, `Physics Sandbox`, `Blank 3D Scene`), select startup scenes, and launch either `HeronEditor` or `HeronRuntime`.
- **Standalone Runtime & Export (`HeronRuntime.exe`):** Export playable standalone builds (`File -> Export Standalone Game...` or `heron_export_game`) packaging the executable, runtime DLLs, Qt plugins, assets, `main.heron`, and `heron_game.cfg` (with `F11` fullscreen toggle).

### Studio Editor UI (`HeronEditor`)
- **Dark Slate Studio Theme:** Styled Qt 6 interface (`EditorStyle`) with vector icons, Play/Stop transport controls (`F5` / `Shift+F5`), live `EDIT` / `PLAYING` state badge, `Scene` / `Game` viewport tabs, and status bar.
- **Undo / Redo (`QUndoStack`):** Full undo/redo history (`Ctrl+Z` / `Ctrl+Y`) across transform gizmo edits, inspector transform changes, terrain sculpt/paint/grass strokes, and scene/hierarchy mutations.
- **Viewport Camera Controls:** Orbit (`Alt + LMB`), pan (`MMB`), zoom (scroll wheel), fly camera (`RMB + WASD/QE`), focus selected entity (`F`), view presets (`Perspective`, `Top`, `Front`, `Right`), and align game camera to editor view (`Ctrl+Shift+F`).
- **Scene Hierarchy & Inspector:** Entity search filter, quick-create menu, drag-and-drop parent-child reparenting (`RelationshipComponent`), prefab instantiation, color-coded transform/collider/light/camera/audio/particle/Lua/UI widget rows, and unified `Add Component` menu.
- **Terrain Sculpt, Paint & Grass Tools:** Dockable terrain editor with height sculpting (`Raise`, `Lower`, `Flatten`, `Smooth`), 4-layer texture splatmap painting, and instanced wind-animated grass painting.
- **Content Browser:** Asset tree and icon grid supporting drag-and-drop `.heron` scenes, `.prefab` spawning, and Lua script creation.

### Graphics, Physics, Audio & Scripting
- **Rendering:** OpenGL / Vulkan abstraction (`RenderCommand`, `Shader`, `VertexArray`, `Texture`), GGX/Schlick PBR-lite materials (`Metallic`, `Roughness`, `EmissiveColor`, `EmissiveIntensity`, `CastShadows`, `DoubleSided`), frustum culling, back-to-front alpha transparency sorting, stabilized texel-snapped directional shadow mapping, procedural primitives (`Cube`, `Plane`, `Cylinder`, `Sphere`), custom `.obj` loading (`tinyobjloader`) with alpha-cutout support, 4-layer splatmap terrain, instanced grass blades, additive/alpha particle emitters, and cubemap skyboxes.
- **Physics & Simulation Loop:** Frame-rate independent `QElapsedTimer` delta-time loop driving Erin Catto's Box3D (`RigidBody3DComponent` with `LinearDamping`, `AngularDamping`, and `GravityScale`, plus `BoxCollider3DComponent`, `SphereCollider3DComponent`, `CapsuleCollider3DComponent`, static terrain heightfields, trigger callbacks, and raycasting).
- **Audio:** `miniaudio` (`AudioSystem`, `AudioComponent`) supporting multi-track playlists, spatial 3D audio, Play/Shuffle/Loop, and per-entity audio playback from scripts.
- **Lua 5.4 & C++ Scripting:**
  - Attach `.lua` scripts via `LuaScriptComponent` with `Transform`, `Physics`, `Input`, `Scene` (including `SetEntityMaterial`, `SetEntityEmissive`, `HasEntity`), `Audio`, `Particles`, `UI`, `Game`, `Save`, `Time`, and `Log` APIs (`OnCreate`, `OnUpdate`, `OnCollisionEnter/Exit`, `OnTriggerEnter/Exit`).
  - Subclass `Heron::ScriptableEntity` in `GameProject` and register with `HERON_REGISTER_SCRIPT(...)`, then compile and hot-reload (`Ctrl+B` or **Compile**).
- **Serialization & Prefabs:** Human-readable YAML `.heron` scenes and `.prefab` assets via `yaml-cpp` (`SceneSerializer`).

### Showcase Scene (Off-Road Rally)
- **Scene:** `assets/scenes/RallyGame.heron` (set as `defaultScene` in `project.heronproj`)
- **Scripts:** `assets/scripts/car_controller.lua` (terrain-tilting vehicle physics, boost pads, lap/checkpoint tracking, persistent best lap/score via `Save`) and `assets/scripts/chase_camera.lua` (`[C]` toggles `CHASE` / `WIDE` / `HOOD` camera modes), plus `assets/scripts/proximity_audio.lua`.

### Antigravity AI / MCP Integration
- **Live Editor Bridge (`HeronBridgeServer`):** Embedded HTTP+JSON server inside `HeronEditor` listening on `http://127.0.0.1:45123`.
- **Stdio MCP Server (`tools/heron-mcp-server.mjs`):** Zero-dependency Node.js MCP server exposing 19 tools so an agent can inspect and edit scenes, manage prefabs, compile scripts, control Play/Stop/View mode, and export standalone games.

---

## Prerequisites

- **OS:** Windows 10/11 (x64)
- **Compiler & Build Tools:**
  - **MinGW-w64** (tested with GCC 15.1.0 from Qt Tools) + **Ninja** *(recommended when using the MinGW Qt kit)*, or **MSVC** with an MSVC Qt kit
  - **CMake 3.20+**
- **Qt 6:** `Qt6Core`, `Qt6Gui`, `Qt6Widgets`, `Qt6OpenGLWidgets`, `Qt6Network` (e.g., `D:\Qt\6.12.1\mingw_64`)
- **Vulkan SDK:** Installed locally (e.g., `D:\vulkan`). Update `VULKAN_SDK_PATH` in `Heron/CMakeLists.txt` if installed elsewhere.
- **Node.js:** v18+ (tested with v24.19.0) for running `tools/heron-mcp-server.mjs`.

---

## Setup & Build Instructions (MinGW + Qt 6)

### 1. Clone & Verify Dependencies
```powershell
git clone https://github.com/Hello-Mirage/Heron-Engine.git
cd Heron-Engine
```
Ensure the vendor libraries in `Heron/vendor/` are present (`box3d`, `entt`, `glad`, `glfw`, `glm`, `imgui`, `lua`, `miniaudio`, `spdlog`, `stb_image`, `tinyobjloader`, `yaml-cpp`).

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

### 3. Build Engine, GameProject, Editor, Launcher & Runtime
```powershell
cmake --build build-mingw --target Heron GameProject HeronEditor HeronLauncher HeronRuntime
```

### 4. Deploy Qt Runtime DLLs (First-Time Setup)
Copy `windeployqt` outputs and engine DLLs next to the executables (or copy `HeronLauncher.exe` and `HeronRuntime.exe` into `build-mingw\HeronEditor\` so all tools share one deployed runtime folder):
```powershell
D:\Qt\6.12.1\mingw_64\bin\windeployqt.exe .\build-mingw\HeronEditor\HeronEditor.exe
Copy-Item .\build-mingw\Heron\libHeron.dll .\build-mingw\HeronEditor\ -Force
Copy-Item .\build-mingw\Heron\vendor\box3d\bin\libbox3d.dll .\build-mingw\HeronEditor\ -Force
Copy-Item .\build-mingw\HeronLauncher\HeronLauncher.exe .\build-mingw\HeronEditor\ -Force
Copy-Item .\build-mingw\HeronRuntime\HeronRuntime.exe .\build-mingw\HeronEditor\ -Force
```

### 5. Launch
Open the Project Hub (`HeronLauncher.exe`) or launch the Editor directly on the workspace:
```powershell
Start-Process -FilePath "D:\Heron-Engine\build-mingw\HeronEditor\HeronLauncher.exe" -WorkingDirectory "D:\Heron-Engine"
# or open the editor directly:
Start-Process -FilePath "D:\Heron-Engine\build-mingw\HeronEditor\HeronEditor.exe" -ArgumentList "--project","D:\Heron-Engine" -WorkingDirectory "D:\Heron-Engine"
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
2. Reload MCP servers in Antigravity and start `HeronEditor.exe` (or launch it via `heron_launch_editor`).

### Available MCP Tools (19)
- **Editor & Status:** `heron_launch_editor`, `heron_get_status`, `heron_set_view_mode`, `heron_play_scene`, `heron_stop_scene`, `heron_compile_scripts`
- **Scene Management:** `heron_new_scene`, `heron_open_scene`, `heron_save_scene`, `heron_list_entities`, `heron_list_scripts`
- **Entity & Component Editing:** `heron_create_entity`, `heron_delete_entity`, `heron_select_entity`, `heron_set_transform`, `heron_add_or_update_component`
- **Prefabs & Export:** `heron_save_prefab`, `heron_instantiate_prefab`, `heron_export_game`

---

## Project Structure

- `Heron/` - Core engine library (`libHeron.dll`): ECS, OpenGL/Vulkan renderers, Box3D physics, terrain & grass, audio, UI, Lua 5.4 scripting, YAML serialization.
- `HeronEditor/` - Qt 6 studio editor (`HeronEditor.exe`), viewport, undo stack, panels, theme, and `HeronBridgeServer`.
- `HeronLauncher/` - Qt 6 Project Hub (`HeronLauncher.exe`) for creating, browsing, and launching projects/scenes.
- `HeronRuntime/` - Standalone runtime player (`HeronRuntime.exe`) for shipped builds and direct scene playback.
- `GameProject/` - Hot-reloadable C++ gameplay project (`GameProject.dll`).
- `sandbox/` - Standalone C++ sandbox test application.
- `assets/` - Off-Road Rally showcase scene (`RallyGame.heron`), Lua gameplay scripts, textures, and audio.
- `tools/` - `heron-mcp-server.mjs` and `mcp_config.example.json`.

---

## License

Heron Engine is licensed under the **GNU General Public License v3.0 (GPL-3.0)**. See [LICENSE](LICENSE) for the full license text.
