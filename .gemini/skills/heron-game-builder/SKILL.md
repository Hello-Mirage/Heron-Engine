---
name: heron-game-builder
description: Build and test 3D games agentically in Heron-Engine using the Heron MCP server and C++ NativeScripts. Activate when the user asks to create, modify, script, or playtest a game or level in Heron-Engine.
---

# Heron-Engine Game Builder

Use the `heron-engine` MCP tools to inspect and edit the live `HeronEditor` scene, and edit `GameProject/src/Game.cpp` to add custom C++ `Heron::ScriptableEntity` behaviors.

## Workflow
1. Call `heron_get_status` (or `heron_launch_editor` if the editor is not running).
2. Inspect the current scene with `heron_list_entities` and available scripts with `heron_list_scripts`.
3. Build the level live using:
   - `heron_create_entity` (`Cube`, `Plane`, `Cylinder`, `Sphere`, `Custom`, or `None`)
   - `heron_set_transform` (`position`, `rotationDeg`, `scale`)
   - `heron_add_or_update_component` (`RigidBody3D`, `BoxCollider3D`, `Camera`, `Light`, `NativeScript`, `Skybox`, `Audio`, `Terrain`)
4. For custom gameplay logic, add a `Heron::ScriptableEntity` subclass in `GameProject/src/Game.cpp`, register it with `HERON_REGISTER_SCRIPT(MyScript);`, and call `heron_compile_scripts` to hot-reload `GameProject.dll`.
5. Save the level with `heron_save_scene`, switch to `Game` view via `heron_set_view_mode`, and test with `heron_play_scene` / `heron_stop_scene`.
