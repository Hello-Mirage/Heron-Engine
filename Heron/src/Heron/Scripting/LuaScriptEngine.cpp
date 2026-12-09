#include "hrnpch.h"
#include "LuaScriptEngine.h"
#include "Heron/Scene/Scene.h"
#include "Heron/Scene/Components.h"
#include "Heron/Core/Input.h"
#include "Heron/Core/KeyCodes.h"
#include "Heron/Core/Log.h"
#include "Heron/Audio/AudioSystem.h"
#include "Heron/UI/UISystem.h"

extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}

#include <glm/glm.hpp>
#include <yaml-cpp/yaml.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <unordered_map>

namespace Heron {

    static Entity GetBoundEntity(lua_State* L)
    {
        lua_getfield(L, LUA_REGISTRYINDEX, "HeronEntityID");
        uint32_t rawId = (uint32_t)lua_tointeger(L, -1);
        lua_pop(L, 1);

        lua_getfield(L, LUA_REGISTRYINDEX, "HeronScenePtr");
        Scene* scene = (Scene*)lua_touserdata(L, -1);
        lua_pop(L, 1);

        if (!scene) return {};
        entt::entity entId = (entt::entity)rawId;
        if (!scene->GetRegistry().valid(entId)) return {};
        return Entity{ entId, scene };
    }

    static int ParseKeyCode(const char* name)
    {
        if (!name) return -1;
        std::string k(name);
        std::transform(k.begin(), k.end(), k.begin(), [](unsigned char c) { return (char)std::toupper(c); });

        if (k.size() == 1 && k[0] >= 'A' && k[0] <= 'Z') return Key::A + (k[0] - 'A');
        if (k.size() == 1 && k[0] >= '0' && k[0] <= '9') return Key::D0 + (k[0] - '0');
        if (k == "SPACE") return Key::Space;
        if (k == "ENTER" || k == "RETURN") return Key::Enter;
        if (k == "ESCAPE" || k == "ESC") return Key::Escape;
        if (k == "TAB") return Key::Tab;
        if (k == "LEFTSHIFT" || k == "SHIFT") return Key::LeftShift;
        if (k == "RIGHTSHIFT") return Key::RightShift;
        if (k == "LEFTCTRL" || k == "CTRL") return Key::LeftControl;
        if (k == "UP") return Key::Up;
        if (k == "DOWN") return Key::Down;
        if (k == "LEFT") return Key::Left;
        if (k == "RIGHT") return Key::Right;
        return -1;
    }

    // --- Log ---
    static int Lua_LogInfo(lua_State* L) {
        HRN_CORE_INFO("[Lua] {0}", luaL_optstring(L, 1, ""));
        return 0;
    }
    static int Lua_LogWarn(lua_State* L) {
        HRN_CORE_WARN("[Lua] {0}", luaL_optstring(L, 1, ""));
        return 0;
    }
    static int Lua_LogError(lua_State* L) {
        HRN_CORE_ERROR("[Lua] {0}", luaL_optstring(L, 1, ""));
        return 0;
    }

    // --- Input ---
    static bool s_CursorLockedState = false;

    static int Lua_InputIsKeyPressed(lua_State* L) {
        const char* keyName = luaL_checkstring(L, 1);
        int code = ParseKeyCode(keyName);
        lua_pushboolean(L, (code >= 0) ? Input::IsKeyPressed(code) : false);
        return 1;
    }

    static int Lua_InputIsMousePressed(lua_State* L) {
        int btn = 0;
        if (lua_isnumber(L, 1)) {
            btn = (int)lua_tointeger(L, 1);
        } else if (lua_isstring(L, 1)) {
            std::string s(lua_tostring(L, 1));
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::toupper(c); });
            if (s == "RIGHT" || s == "1") btn = 1;
            else if (s == "MIDDLE" || s == "2") btn = 2;
            else btn = 0;
        }
        lua_pushboolean(L, Input::IsMouseButtonPressed(btn));
        return 1;
    }

    static int Lua_InputGetMousePosition(lua_State* L) {
        auto [mx, my] = Input::GetMousePosition();
        lua_pushnumber(L, mx);
        lua_pushnumber(L, my);
        return 2;
    }

    static int Lua_InputGetMouseDelta(lua_State* L) {
        auto [mx, my] = Input::GetMousePosition();
        lua_getfield(L, LUA_REGISTRYINDEX, "HeronMouseInit");
        bool init = lua_toboolean(L, -1) != 0;
        lua_pop(L, 1);

        if (!init) {
            lua_pushboolean(L, 1);
            lua_setfield(L, LUA_REGISTRYINDEX, "HeronMouseInit");
            lua_pushnumber(L, mx);
            lua_setfield(L, LUA_REGISTRYINDEX, "HeronPrevMouseX");
            lua_pushnumber(L, my);
            lua_setfield(L, LUA_REGISTRYINDEX, "HeronPrevMouseY");
            lua_pushnumber(L, 0.0);
            lua_pushnumber(L, 0.0);
            return 2;
        }

        lua_getfield(L, LUA_REGISTRYINDEX, "HeronPrevMouseX");
        double prevX = lua_tonumber(L, -1);
        lua_pop(L, 1);
        lua_getfield(L, LUA_REGISTRYINDEX, "HeronPrevMouseY");
        double prevY = lua_tonumber(L, -1);
        lua_pop(L, 1);

        double dx = mx - prevX;
        double dy = my - prevY;

        if (s_CursorLockedState) {
            double cx = 640.0, cy = 360.0;
            Input::SetMousePosition((float)cx, (float)cy);
            lua_pushnumber(L, cx);
            lua_setfield(L, LUA_REGISTRYINDEX, "HeronPrevMouseX");
            lua_pushnumber(L, cy);
            lua_setfield(L, LUA_REGISTRYINDEX, "HeronPrevMouseY");
        } else {
            lua_pushnumber(L, mx);
            lua_setfield(L, LUA_REGISTRYINDEX, "HeronPrevMouseX");
            lua_pushnumber(L, my);
            lua_setfield(L, LUA_REGISTRYINDEX, "HeronPrevMouseY");
        }

        lua_pushnumber(L, dx);
        lua_pushnumber(L, dy);
        return 2;
    }

    static int Lua_InputSetCursorLocked(lua_State* L) {
        bool locked = lua_toboolean(L, 1) != 0;
        s_CursorLockedState = locked;
        Input::SetCursorMode(locked ? CursorMode::Locked : CursorMode::Normal);
        if (locked) {
            Input::SetMousePosition(640.0f, 360.0f);
            lua_pushboolean(L, 1);
            lua_setfield(L, LUA_REGISTRYINDEX, "HeronMouseInit");
            lua_pushnumber(L, 640.0);
            lua_setfield(L, LUA_REGISTRYINDEX, "HeronPrevMouseX");
            lua_pushnumber(L, 360.0);
            lua_setfield(L, LUA_REGISTRYINDEX, "HeronPrevMouseY");
        }
        return 0;
    }

    // --- Transform ---
    static int Lua_TransformGetPos(lua_State* L) {
        Entity ent = GetBoundEntity(L);
        if (!ent || !ent.HasComponent<TransformComponent>()) {
            lua_pushnumber(L, 0); lua_pushnumber(L, 0); lua_pushnumber(L, 0);
            return 3;
        }
        auto& tc = ent.GetComponent<TransformComponent>();
        lua_pushnumber(L, tc.Translation[0]);
        lua_pushnumber(L, tc.Translation[1]);
        lua_pushnumber(L, tc.Translation[2]);
        return 3;
    }

    static int Lua_TransformSetPos(lua_State* L) {
        Entity ent = GetBoundEntity(L);
        if (ent && ent.HasComponent<TransformComponent>()) {
            auto& tc = ent.GetComponent<TransformComponent>();
            tc.Translation[0] = (float)luaL_checknumber(L, 1);
            tc.Translation[1] = (float)luaL_checknumber(L, 2);
            tc.Translation[2] = (float)luaL_checknumber(L, 3);
        }
        return 0;
    }

    static int Lua_TransformTranslate(lua_State* L) {
        Entity ent = GetBoundEntity(L);
        if (ent && ent.HasComponent<TransformComponent>()) {
            auto& tc = ent.GetComponent<TransformComponent>();
            tc.Translation[0] += (float)luaL_checknumber(L, 1);
            tc.Translation[1] += (float)luaL_checknumber(L, 2);
            tc.Translation[2] += (float)luaL_checknumber(L, 3);
        }
        return 0;
    }

    static int Lua_TransformGetRot(lua_State* L) {
        Entity ent = GetBoundEntity(L);
        if (!ent || !ent.HasComponent<TransformComponent>()) {
            lua_pushnumber(L, 0); lua_pushnumber(L, 0); lua_pushnumber(L, 0);
            return 3;
        }
        auto& tc = ent.GetComponent<TransformComponent>();
        lua_pushnumber(L, glm::degrees(tc.Rotation[0]));
        lua_pushnumber(L, glm::degrees(tc.Rotation[1]));
        lua_pushnumber(L, glm::degrees(tc.Rotation[2]));
        return 3;
    }

    static int Lua_TransformSetRot(lua_State* L) {
        Entity ent = GetBoundEntity(L);
        if (ent && ent.HasComponent<TransformComponent>()) {
            auto& tc = ent.GetComponent<TransformComponent>();
            tc.Rotation[0] = glm::radians((float)luaL_checknumber(L, 1));
            tc.Rotation[1] = glm::radians((float)luaL_checknumber(L, 2));
            tc.Rotation[2] = glm::radians((float)luaL_checknumber(L, 3));
        }
        return 0;
    }

    static int Lua_TransformSetScale(lua_State* L) {
        Entity ent = GetBoundEntity(L);
        if (ent && ent.HasComponent<TransformComponent>()) {
            auto& tc = ent.GetComponent<TransformComponent>();
            tc.Scale[0] = (float)luaL_checknumber(L, 1);
            tc.Scale[1] = (float)luaL_checknumber(L, 2);
            tc.Scale[2] = (float)luaL_checknumber(L, 3);
        }
        return 0;
    }

    // --- Audio Helper ---
    static void PlayOnEntity(Entity target, lua_State* L, int argIndex)
    {
        if (!target || !target.HasComponent<AudioComponent>()) return;
        auto& ac = target.GetComponent<AudioComponent>();
        uint32_t id = (uint32_t)(entt::entity)target;

        std::string pathToPlay;
        if (lua_gettop(L) >= argIndex && !lua_isnil(L, argIndex)) {
            if (lua_isinteger(L, argIndex)) {
                int idx = (int)lua_tointeger(L, argIndex) - 1; // 1-based in Lua
                if (idx >= 0 && idx < (int)ac.AudioPaths.size()) {
                    ac.CurrentTrackIndex = idx;
                    pathToPlay = ac.AudioPaths[idx];
                }
            } else if (lua_isstring(L, argIndex)) {
                pathToPlay = lua_tostring(L, argIndex);
                auto it = std::find(ac.AudioPaths.begin(), ac.AudioPaths.end(), pathToPlay);
                if (it == ac.AudioPaths.end()) {
                    ac.AudioPaths.push_back(pathToPlay);
                    ac.CurrentTrackIndex = (int)ac.AudioPaths.size() - 1;
                } else {
                    ac.CurrentTrackIndex = (int)std::distance(ac.AudioPaths.begin(), it);
                }
            }
        } else if (!ac.AudioPaths.empty()) {
            if (ac.CurrentTrackIndex < 0 || ac.CurrentTrackIndex >= (int)ac.AudioPaths.size()) {
                ac.CurrentTrackIndex = 0;
            }
            pathToPlay = ac.AudioPaths[ac.CurrentTrackIndex];
        }

        if (!pathToPlay.empty()) {
            ac.Play = true;
            ac.WasPlaying = true;
            AudioSystem::PlayTrack(id, pathToPlay, ac.Volume, ac.Pitch, ac.Spatial3D, ac.MinDistance, ac.MaxDistance);
            if (target.HasComponent<TransformComponent>()) {
                auto& tc = target.GetComponent<TransformComponent>();
                AudioSystem::SetSoundPosition(id, tc.Translation[0], tc.Translation[1], tc.Translation[2]);
            }
        }
    }

    // --- Audio ---
    static int Lua_AudioPlay(lua_State* L) {
        PlayOnEntity(GetBoundEntity(L), L, 1);
        return 0;
    }

    static int Lua_AudioStop(lua_State* L) {
        Entity ent = GetBoundEntity(L);
        if (ent && ent.HasComponent<AudioComponent>()) {
            auto& ac = ent.GetComponent<AudioComponent>();
            ac.Play = false;
            ac.WasPlaying = false;
            AudioSystem::StopTrack((uint32_t)(entt::entity)ent);
        }
        return 0;
    }

    static int Lua_AudioIsPlaying(lua_State* L) {
        Entity ent = GetBoundEntity(L);
        bool playing = ent ? AudioSystem::IsPlaying((uint32_t)(entt::entity)ent) : false;
        lua_pushboolean(L, playing);
        return 1;
    }

    static int Lua_AudioSetVolume(lua_State* L) {
        Entity ent = GetBoundEntity(L);
        float vol = (float)luaL_checknumber(L, 1);
        if (ent && ent.HasComponent<AudioComponent>()) {
            ent.GetComponent<AudioComponent>().Volume = vol;
            AudioSystem::SetVolume((uint32_t)(entt::entity)ent, vol);
        }
        return 0;
    }

    static int Lua_AudioGetVolume(lua_State* L) {
        Entity ent = GetBoundEntity(L);
        float vol = (ent && ent.HasComponent<AudioComponent>()) ? ent.GetComponent<AudioComponent>().Volume : 0.0f;
        lua_pushnumber(L, vol);
        return 1;
    }

    static int Lua_AudioSetPitch(lua_State* L) {
        Entity ent = GetBoundEntity(L);
        float pitch = (float)luaL_checknumber(L, 1);
        if (ent && ent.HasComponent<AudioComponent>()) {
            ent.GetComponent<AudioComponent>().Pitch = pitch;
            AudioSystem::SetPitch((uint32_t)(entt::entity)ent, pitch);
        }
        return 0;
    }

    static int Lua_AudioSetLoop(lua_State* L) {
        Entity ent = GetBoundEntity(L);
        bool loop = lua_toboolean(L, 1) != 0;
        if (ent && ent.HasComponent<AudioComponent>()) {
            ent.GetComponent<AudioComponent>().Loop = loop;
        }
        return 0;
    }

    static int Lua_AudioSetSpatial3D(lua_State* L) {
        Entity ent = GetBoundEntity(L);
        bool spatial = lua_toboolean(L, 1) != 0;
        if (ent && ent.HasComponent<AudioComponent>()) {
            auto& ac = ent.GetComponent<AudioComponent>();
            ac.Spatial3D = spatial;
            AudioSystem::SetSpatialization((uint32_t)(entt::entity)ent, spatial, ac.MinDistance, ac.MaxDistance);
        }
        return 0;
    }

    static int Lua_AudioGetTrackCount(lua_State* L) {
        Entity ent = GetBoundEntity(L);
        int count = (ent && ent.HasComponent<AudioComponent>()) ? (int)ent.GetComponent<AudioComponent>().AudioPaths.size() : 0;
        lua_pushinteger(L, count);
        return 1;
    }

    static int Lua_AudioPlayOn(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        if (self) {
            Entity target = self.GetScene()->FindEntityByName(name);
            PlayOnEntity(target, L, 2);
        }
        return 0;
    }

    static int Lua_AudioStopOn(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        if (self) {
            Entity target = self.GetScene()->FindEntityByName(name);
            if (target && target.HasComponent<AudioComponent>()) {
                auto& ac = target.GetComponent<AudioComponent>();
                ac.Play = false;
                ac.WasPlaying = false;
                AudioSystem::StopTrack((uint32_t)(entt::entity)target);
            }
        }
        return 0;
    }

    static int Lua_AudioSetVolumeOn(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        float vol = (float)luaL_checknumber(L, 2);
        if (self) {
            Entity target = self.GetScene()->FindEntityByName(name);
            if (target && target.HasComponent<AudioComponent>()) {
                target.GetComponent<AudioComponent>().Volume = vol;
                AudioSystem::SetVolume((uint32_t)(entt::entity)target, vol);
            }
        }
        return 0;
    }

    static int Lua_AudioSetPitchOn(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        float pitch = (float)luaL_checknumber(L, 2);
        if (self) {
            Entity target = self.GetScene()->FindEntityByName(name);
            if (target && target.HasComponent<AudioComponent>()) {
                target.GetComponent<AudioComponent>().Pitch = pitch;
                AudioSystem::SetPitch((uint32_t)(entt::entity)target, pitch);
            }
        }
        return 0;
    }

    static int Lua_AudioIsPlayingOn(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        bool playing = false;
        if (self) {
            Entity target = self.GetScene()->FindEntityByName(name);
            if (target) playing = AudioSystem::IsPlaying((uint32_t)(entt::entity)target);
        }
        lua_pushboolean(L, playing);
        return 1;
    }

    // --- Scene ---
    static int Lua_SceneFindEntity(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        bool found = self && (bool)self.GetScene()->FindEntityByName(name);
        lua_pushboolean(L, found);
        return 1;
    }

    static int Lua_SceneGetEntityPos(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        if (self) {
            Entity target = self.GetScene()->FindEntityByName(name);
            if (target && target.HasComponent<TransformComponent>()) {
                auto& tc = target.GetComponent<TransformComponent>();
                lua_pushnumber(L, tc.Translation[0]);
                lua_pushnumber(L, tc.Translation[1]);
                lua_pushnumber(L, tc.Translation[2]);
                return 3;
            }
        }
        lua_pushnumber(L, 0); lua_pushnumber(L, 0); lua_pushnumber(L, 0);
        return 3;
    }

    static int Lua_SceneGetEntityWorldPos(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        if (self) {
            Entity target = self.GetScene()->FindEntityByName(name);
            if (target && target.HasComponent<TransformComponent>()) {
                glm::mat4 world = target.GetWorldTransform();
                lua_pushnumber(L, world[3][0]);
                lua_pushnumber(L, world[3][1]);
                lua_pushnumber(L, world[3][2]);
                return 3;
            }
        }
        lua_pushnumber(L, 0); lua_pushnumber(L, 0); lua_pushnumber(L, 0);
        return 3;
    }

    static int Lua_SceneDistanceTo(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        if (self && self.HasComponent<TransformComponent>()) {
            Entity target = self.GetScene()->FindEntityByName(name);
            if (target && target.HasComponent<TransformComponent>()) {
                auto& a = self.GetComponent<TransformComponent>().Translation;
                auto& b = target.GetComponent<TransformComponent>().Translation;
                float dist = glm::length(glm::vec3(a[0] - b[0], a[1] - b[1], a[2] - b[2]));
                lua_pushnumber(L, dist);
                return 1;
            }
        }
        lua_pushnumber(L, -1.0);
        return 1;
    }

    static int Lua_SceneSpawnPrefab(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* path = luaL_checkstring(L, 1);
        if (!self) {
            lua_pushnil(L);
            return 1;
        }
        bool hasPos = (lua_gettop(L) >= 4);
        float x = hasPos ? (float)luaL_checknumber(L, 2) : 0.0f;
        float y = hasPos ? (float)luaL_checknumber(L, 3) : 0.0f;
        float z = hasPos ? (float)luaL_checknumber(L, 4) : 0.0f;

        Entity spawned = self.GetScene()->InstantiatePrefab(path, x, y, z, hasPos);
        if (!spawned) {
            lua_pushnil(L);
            return 1;
        }
        std::string tag = spawned.HasComponent<TagComponent>() ? spawned.GetComponent<TagComponent>().Tag : "";
        lua_pushstring(L, tag.c_str());
        lua_pushinteger(L, (lua_Integer)(uint32_t)(entt::entity)spawned);
        return 2;
    }

    static int Lua_SceneCreateEntity(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_optstring(L, 1, "Entity");
        if (!self) {
            lua_pushnil(L);
            return 1;
        }
        Entity created = self.GetScene()->CreateEntity(name);
        if (lua_gettop(L) >= 4 && created.HasComponent<TransformComponent>()) {
            auto& tc = created.GetComponent<TransformComponent>();
            tc.Translation[0] = (float)luaL_checknumber(L, 2);
            tc.Translation[1] = (float)luaL_checknumber(L, 3);
            tc.Translation[2] = (float)luaL_checknumber(L, 4);
        }
        lua_pushstring(L, created.GetComponent<TagComponent>().Tag.c_str());
        lua_pushinteger(L, (lua_Integer)(uint32_t)(entt::entity)created);
        return 2;
    }

    static int Lua_SceneDestroyEntity(lua_State* L) {
        Entity self = GetBoundEntity(L);
        if (!self) return 0;
        Scene* scene = self.GetScene();
        if (lua_gettop(L) >= 1 && !lua_isnil(L, 1)) {
            if (lua_isinteger(L, 1)) {
                entt::entity id = (entt::entity)(uint32_t)lua_tointeger(L, 1);
                if (scene->GetRegistry().valid(id)) {
                    scene->DestroyEntity(Entity{ id, scene });
                }
            } else if (lua_isstring(L, 1)) {
                Entity target = scene->FindEntityByName(lua_tostring(L, 1));
                if (target) scene->DestroyEntity(target);
            }
        } else {
            scene->DestroyEntity(self);
        }
        return 0;
    }

    static int Lua_SceneSetEntityPos(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        float x = (float)luaL_checknumber(L, 2);
        float y = (float)luaL_checknumber(L, 3);
        float z = (float)luaL_checknumber(L, 4);
        if (self) {
            Entity target = self.GetScene()->FindEntityByName(name);
            if (target && target.HasComponent<TransformComponent>()) {
                auto& tc = target.GetComponent<TransformComponent>();
                tc.Translation[0] = x;
                tc.Translation[1] = y;
                tc.Translation[2] = z;
            }
        }
        return 0;
    }

    static int Lua_SceneGetEntityRot(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        if (self) {
            Entity target = self.GetScene()->FindEntityByName(name);
            if (target && target.HasComponent<TransformComponent>()) {
                auto& tc = target.GetComponent<TransformComponent>();
                lua_pushnumber(L, glm::degrees(tc.Rotation[0]));
                lua_pushnumber(L, glm::degrees(tc.Rotation[1]));
                lua_pushnumber(L, glm::degrees(tc.Rotation[2]));
                return 3;
            }
        }
        lua_pushnumber(L, 0); lua_pushnumber(L, 0); lua_pushnumber(L, 0);
        return 3;
    }

    static int Lua_SceneSetEntityRot(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        float rx = glm::radians((float)luaL_checknumber(L, 2));
        float ry = glm::radians((float)luaL_checknumber(L, 3));
        float rz = glm::radians((float)luaL_checknumber(L, 4));
        if (self) {
            Entity target = self.GetScene()->FindEntityByName(name);
            if (target && target.HasComponent<TransformComponent>()) {
                auto& tc = target.GetComponent<TransformComponent>();
                tc.Rotation[0] = rx;
                tc.Rotation[1] = ry;
                tc.Rotation[2] = rz;
            }
        }
        return 0;
    }

    static int Lua_SceneSetEntityColor(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        float r = (float)luaL_checknumber(L, 2);
        float g = (float)luaL_checknumber(L, 3);
        float b = (float)luaL_checknumber(L, 4);
        float a = (float)luaL_optnumber(L, 5, 1.0);
        if (self) {
            Entity target = self.GetScene()->FindEntityByName(name);
            if (target && target.HasComponent<MeshComponent>()) {
                auto& mc = target.GetComponent<MeshComponent>();
                mc.Color[0] = r; mc.Color[1] = g; mc.Color[2] = b; mc.Color[3] = a;
            }
        }
        return 0;
    }

    static int Lua_SceneSetEntityMaterial(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        float metallic = (float)luaL_checknumber(L, 2);
        float roughness = (float)luaL_checknumber(L, 3);
        if (self) {
            Entity target = self.GetScene()->FindEntityByName(name);
            if (target && target.HasComponent<MeshComponent>()) {
                auto& mc = target.GetComponent<MeshComponent>();
                mc.Metallic = std::clamp(metallic, 0.0f, 1.0f);
                mc.Roughness = std::clamp(roughness, 0.04f, 1.0f);
            }
        }
        return 0;
    }

    static int Lua_SceneSetEntityEmissive(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        float r = (float)luaL_checknumber(L, 2);
        float g = (float)luaL_checknumber(L, 3);
        float b = (float)luaL_checknumber(L, 4);
        float intensity = (float)luaL_optnumber(L, 5, 1.0);
        if (self) {
            Entity target = self.GetScene()->FindEntityByName(name);
            if (target && target.HasComponent<MeshComponent>()) {
                auto& mc = target.GetComponent<MeshComponent>();
                mc.EmissiveColor[0] = r; mc.EmissiveColor[1] = g; mc.EmissiveColor[2] = b;
                mc.EmissiveIntensity = std::max(0.0f, intensity);
            }
        }
        return 0;
    }

    static int Lua_SceneHasEntity(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        bool exists = false;
        if (self && name) {
            exists = (bool)self.GetScene()->FindEntityByName(name);
        }
        lua_pushboolean(L, exists);
        return 1;
    }

    static int Lua_SceneLoad(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* path = luaL_checkstring(L, 1);
        if (self && path) {
            self.GetScene()->RequestLoadScene(path);
        }
        return 0;
    }

    // --- UI ---
    static int Lua_UI_Text(lua_State* L) {
        const char* text = luaL_checkstring(L, 1);
        float x = (float)luaL_checknumber(L, 2);
        float y = (float)luaL_checknumber(L, 3);
        float size = (float)luaL_optnumber(L, 4, 18.0);
        float r = (float)luaL_optnumber(L, 5, 1.0);
        float g = (float)luaL_optnumber(L, 6, 1.0);
        float b = (float)luaL_optnumber(L, 7, 1.0);
        float a = (float)luaL_optnumber(L, 8, 1.0);
        UISystem::Text(text, x, y, size, r, g, b, a);
        return 0;
    }

    static int Lua_UI_Panel(lua_State* L) {
        float x = (float)luaL_checknumber(L, 1);
        float y = (float)luaL_checknumber(L, 2);
        float w = (float)luaL_checknumber(L, 3);
        float h = (float)luaL_checknumber(L, 4);
        float r = (float)luaL_optnumber(L, 5, 0.08);
        float g = (float)luaL_optnumber(L, 6, 0.10);
        float b = (float)luaL_optnumber(L, 7, 0.14);
        float a = (float)luaL_optnumber(L, 8, 0.85);
        float rad = (float)luaL_optnumber(L, 9, 6.0);
        UISystem::Panel(x, y, w, h, r, g, b, a, rad);
        return 0;
    }

    static int Lua_UI_Bar(lua_State* L) {
        float x = (float)luaL_checknumber(L, 1);
        float y = (float)luaL_checknumber(L, 2);
        float w = (float)luaL_checknumber(L, 3);
        float h = (float)luaL_checknumber(L, 4);
        float val = (float)luaL_checknumber(L, 5);
        float r = (float)luaL_optnumber(L, 6, 0.13);
        float g = (float)luaL_optnumber(L, 7, 0.77);
        float b = (float)luaL_optnumber(L, 8, 0.37);
        float a = (float)luaL_optnumber(L, 9, 1.0);
        UISystem::ProgressBar(x, y, w, h, val, r, g, b, a);
        return 0;
    }

    static int Lua_UI_Button(lua_State* L) {
        const char* label = luaL_checkstring(L, 1);
        float x = (float)luaL_checknumber(L, 2);
        float y = (float)luaL_checknumber(L, 3);
        float w = (float)luaL_checknumber(L, 4);
        float h = (float)luaL_checknumber(L, 5);
        lua_pushboolean(L, UISystem::Button(label, x, y, w, h));
        return 1;
    }

    static int Lua_UI_Crosshair(lua_State* L) {
        float size = (float)luaL_optnumber(L, 1, 10.0);
        float thick = (float)luaL_optnumber(L, 2, 2.0);
        float r = (float)luaL_optnumber(L, 3, 1.0);
        float g = (float)luaL_optnumber(L, 4, 1.0);
        float b = (float)luaL_optnumber(L, 5, 1.0);
        float a = (float)luaL_optnumber(L, 6, 0.9);
        UISystem::Crosshair(size, thick, r, g, b, a);
        return 0;
    }

    static int Lua_UI_GetViewportSize(lua_State* L) {
        lua_pushinteger(L, UISystem::GetViewportWidth());
        lua_pushinteger(L, UISystem::GetViewportHeight());
        return 2;
    }

    static int Lua_UI_SetWidgetText(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        const char* text = luaL_checkstring(L, 2);
        if (self) {
            Entity target = self.GetScene()->FindEntityByName(name);
            if (target && target.HasComponent<UIWidgetComponent>()) {
                target.GetComponent<UIWidgetComponent>().Text = text;
            }
        }
        return 0;
    }

    static int Lua_UI_SetWidgetValue(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        float val = (float)luaL_checknumber(L, 2);
        if (self) {
            Entity target = self.GetScene()->FindEntityByName(name);
            if (target && target.HasComponent<UIWidgetComponent>()) {
                target.GetComponent<UIWidgetComponent>().Value = val;
            }
        }
        return 0;
    }

    static int Lua_UI_SetWidgetVisible(lua_State* L) {
        Entity self = GetBoundEntity(L);
        const char* name = luaL_checkstring(L, 1);
        bool vis = lua_toboolean(L, 2) != 0;
        if (self) {
            Entity target = self.GetScene()->FindEntityByName(name);
            if (target && target.HasComponent<UIWidgetComponent>()) {
                target.GetComponent<UIWidgetComponent>().Visible = vis;
            }
        }
        return 0;
    }

    // --- Physics ---
    static int Lua_Physics_Raycast(lua_State* L) {
        float ox = (float)luaL_checknumber(L, 1);
        float oy = (float)luaL_checknumber(L, 2);
        float oz = (float)luaL_checknumber(L, 3);
        float dx = (float)luaL_checknumber(L, 4);
        float dy = (float)luaL_checknumber(L, 5);
        float dz = (float)luaL_checknumber(L, 6);
        float maxDist = (float)luaL_optnumber(L, 7, 100.0);

        Entity self = GetBoundEntity(L);
        if (!self) {
            lua_pushboolean(L, false);
            return 1;
        }
        RaycastHit hit = self.GetScene()->Raycast(ox, oy, oz, dx, dy, dz, maxDist);
        if (!hit.Hit) {
            lua_pushboolean(L, false);
            return 1;
        }
        lua_pushboolean(L, true);
        lua_pushstring(L, hit.HitEntityName.c_str());
        lua_pushnumber(L, hit.Point[0]);
        lua_pushnumber(L, hit.Point[1]);
        lua_pushnumber(L, hit.Point[2]);
        lua_pushnumber(L, hit.Normal[0]);
        lua_pushnumber(L, hit.Normal[1]);
        lua_pushnumber(L, hit.Normal[2]);
        lua_pushnumber(L, hit.Distance);
        return 9;
    }

    static int Lua_Physics_GetVelocity(lua_State* L) {
        Entity self = GetBoundEntity(L);
        if (self && self.HasComponent<RigidBody3DComponent>()) {
            auto& rb = self.GetComponent<RigidBody3DComponent>();
            if (!B3_IS_NULL(rb.RuntimeBody)) {
                b3Vec3 v = b3Body_GetLinearVelocity(rb.RuntimeBody);
                lua_pushnumber(L, v.x); lua_pushnumber(L, v.y); lua_pushnumber(L, v.z);
                return 3;
            }
        }
        lua_pushnumber(L, 0); lua_pushnumber(L, 0); lua_pushnumber(L, 0);
        return 3;
    }

    static int Lua_Physics_SetVelocity(lua_State* L) {
        Entity self = GetBoundEntity(L);
        float vx = (float)luaL_checknumber(L, 1);
        float vy = (float)luaL_checknumber(L, 2);
        float vz = (float)luaL_checknumber(L, 3);
        if (self && self.HasComponent<RigidBody3DComponent>()) {
            auto& rb = self.GetComponent<RigidBody3DComponent>();
            if (!B3_IS_NULL(rb.RuntimeBody)) {
                b3Body_SetLinearVelocity(rb.RuntimeBody, { vx, vy, vz });
                b3Body_SetAwake(rb.RuntimeBody, true);
            }
        }
        return 0;
    }

    static int Lua_Physics_GetAngularVelocity(lua_State* L) {
        Entity self = GetBoundEntity(L);
        if (self && self.HasComponent<RigidBody3DComponent>()) {
            auto& rb = self.GetComponent<RigidBody3DComponent>();
            if (!B3_IS_NULL(rb.RuntimeBody)) {
                b3Vec3 w = b3Body_GetAngularVelocity(rb.RuntimeBody);
                lua_pushnumber(L, w.x); lua_pushnumber(L, w.y); lua_pushnumber(L, w.z);
                return 3;
            }
        }
        lua_pushnumber(L, 0); lua_pushnumber(L, 0); lua_pushnumber(L, 0);
        return 3;
    }

    static int Lua_Physics_SetAngularVelocity(lua_State* L) {
        Entity self = GetBoundEntity(L);
        float wx = (float)luaL_checknumber(L, 1);
        float wy = (float)luaL_checknumber(L, 2);
        float wz = (float)luaL_checknumber(L, 3);
        if (self && self.HasComponent<RigidBody3DComponent>()) {
            auto& rb = self.GetComponent<RigidBody3DComponent>();
            if (!B3_IS_NULL(rb.RuntimeBody)) {
                b3Body_SetAngularVelocity(rb.RuntimeBody, { wx, wy, wz });
                b3Body_SetAwake(rb.RuntimeBody, true);
            }
        }
        return 0;
    }

    static int Lua_Physics_AddForce(lua_State* L) {
        Entity self = GetBoundEntity(L);
        float fx = (float)luaL_checknumber(L, 1);
        float fy = (float)luaL_checknumber(L, 2);
        float fz = (float)luaL_checknumber(L, 3);
        if (self && self.HasComponent<RigidBody3DComponent>()) {
            auto& rb = self.GetComponent<RigidBody3DComponent>();
            if (!B3_IS_NULL(rb.RuntimeBody)) {
                b3Body_ApplyForceToCenter(rb.RuntimeBody, { fx, fy, fz }, true);
            }
        }
        return 0;
    }

    static int Lua_Physics_AddImpulse(lua_State* L) {
        Entity self = GetBoundEntity(L);
        float ix = (float)luaL_checknumber(L, 1);
        float iy = (float)luaL_checknumber(L, 2);
        float iz = (float)luaL_checknumber(L, 3);
        if (self && self.HasComponent<RigidBody3DComponent>()) {
            auto& rb = self.GetComponent<RigidBody3DComponent>();
            if (!B3_IS_NULL(rb.RuntimeBody)) {
                b3Body_ApplyLinearImpulseToCenter(rb.RuntimeBody, { ix, iy, iz }, true);
            }
        }
        return 0;
    }

    static int Lua_Physics_AddTorque(lua_State* L) {
        Entity self = GetBoundEntity(L);
        float tx = (float)luaL_checknumber(L, 1);
        float ty = (float)luaL_checknumber(L, 2);
        float tz = (float)luaL_checknumber(L, 3);
        if (self && self.HasComponent<RigidBody3DComponent>()) {
            auto& rb = self.GetComponent<RigidBody3DComponent>();
            if (!B3_IS_NULL(rb.RuntimeBody)) {
                b3Body_ApplyTorque(rb.RuntimeBody, { tx, ty, tz }, true);
            }
        }
        return 0;
    }

    static int Lua_Physics_SetPosition(lua_State* L) {
        Entity self = GetBoundEntity(L);
        float px = (float)luaL_checknumber(L, 1);
        float py = (float)luaL_checknumber(L, 2);
        float pz = (float)luaL_checknumber(L, 3);
        if (self && self.HasComponent<TransformComponent>()) {
            auto& tc = self.GetComponent<TransformComponent>();
            tc.Translation[0] = px;
            tc.Translation[1] = py;
            tc.Translation[2] = pz;
            if (self.HasComponent<RigidBody3DComponent>()) {
                auto& rb = self.GetComponent<RigidBody3DComponent>();
                rb.PreviousTranslation[0] = px;
                rb.PreviousTranslation[1] = py;
                rb.PreviousTranslation[2] = pz;
                if (!B3_IS_NULL(rb.RuntimeBody)) {
                    b3Quat rot = b3Body_GetRotation(rb.RuntimeBody);
                    b3Body_SetTransform(rb.RuntimeBody, { px, py, pz }, rot);
                    b3Body_SetAwake(rb.RuntimeBody, true);
                }
            }
        }
        return 0;
    }

    // --- Particles ---
    static Entity ResolveParticleTarget(lua_State* L, int argIdx) {
        Entity self = GetBoundEntity(L);
        if (!self) return {};
        if (lua_gettop(L) >= argIdx && lua_isstring(L, argIdx)) {
            return self.GetScene()->FindEntityByName(lua_tostring(L, argIdx));
        }
        return self;
    }

    static int Lua_Particles_Play(lua_State* L) {
        Entity target = ResolveParticleTarget(L, 1);
        if (target && target.HasComponent<ParticleEmitterComponent>()) {
            target.GetComponent<ParticleEmitterComponent>().Playing = true;
        }
        return 0;
    }

    static int Lua_Particles_Stop(lua_State* L) {
        Entity target = ResolveParticleTarget(L, 1);
        if (target && target.HasComponent<ParticleEmitterComponent>()) {
            target.GetComponent<ParticleEmitterComponent>().Playing = false;
        }
        return 0;
    }

    static int Lua_Particles_Burst(lua_State* L) {
        int count = std::max(0, (int)luaL_checkinteger(L, 1));
        Entity target = ResolveParticleTarget(L, 2);
        if (target && target.HasComponent<ParticleEmitterComponent>()) {
            target.GetComponent<ParticleEmitterComponent>().PendingBurst += count;
        }
        return 0;
    }

    static int Lua_Particles_Clear(lua_State* L) {
        Entity target = ResolveParticleTarget(L, 1);
        if (target && target.HasComponent<ParticleEmitterComponent>()) {
            target.GetComponent<ParticleEmitterComponent>().Particles.clear();
        }
        return 0;
    }

    static int Lua_Particles_SetRate(lua_State* L) {
        float rate = std::max(0.0f, (float)luaL_checknumber(L, 1));
        Entity target = ResolveParticleTarget(L, 2);
        if (target && target.HasComponent<ParticleEmitterComponent>()) {
            target.GetComponent<ParticleEmitterComponent>().EmitRate = rate;
        }
        return 0;
    }

    static int Lua_Particles_SetColors(lua_State* L) {
        Entity target = ResolveParticleTarget(L, 9);
        if (target && target.HasComponent<ParticleEmitterComponent>()) {
            auto& pe = target.GetComponent<ParticleEmitterComponent>();
            pe.StartColor[0] = (float)luaL_checknumber(L, 1);
            pe.StartColor[1] = (float)luaL_checknumber(L, 2);
            pe.StartColor[2] = (float)luaL_checknumber(L, 3);
            pe.StartColor[3] = (float)luaL_checknumber(L, 4);
            pe.EndColor[0]   = (float)luaL_checknumber(L, 5);
            pe.EndColor[1]   = (float)luaL_checknumber(L, 6);
            pe.EndColor[2]   = (float)luaL_checknumber(L, 7);
            pe.EndColor[3]   = (float)luaL_checknumber(L, 8);
        }
        return 0;
    }

    // --- Save Data (persistent YAML store) ---
    static std::string GetSaveFilePath()
    {
        if (std::filesystem::exists("assets")) return "assets/save_data.yaml";
        return "save_data.yaml";
    }

    static YAML::Node LoadSaveRoot()
    {
        std::string path = GetSaveFilePath();
        if (std::filesystem::exists(path)) {
            try {
                YAML::Node n = YAML::LoadFile(path);
                if (n && n.IsMap()) return n;
            } catch (...) {}
        }
        return YAML::Node(YAML::NodeType::Map);
    }

    static void WriteSaveRoot(const YAML::Node& root)
    {
        std::ofstream fout(GetSaveFilePath());
        if (fout.is_open()) {
            fout << root;
        }
    }

    static int Lua_Save_Set(lua_State* L) {
        const char* key = luaL_checkstring(L, 1);
        YAML::Node root = LoadSaveRoot();
        if (lua_isboolean(L, 2)) {
            YAML::Node entry;
            entry["type"] = "bool";
            entry["val"] = (bool)(lua_toboolean(L, 2) != 0);
            root[key] = entry;
        } else if (lua_isnumber(L, 2)) {
            YAML::Node entry;
            entry["type"] = "num";
            entry["val"] = (double)lua_tonumber(L, 2);
            root[key] = entry;
        } else {
            YAML::Node entry;
            entry["type"] = "str";
            entry["val"] = std::string(luaL_optstring(L, 2, ""));
            root[key] = entry;
        }
        WriteSaveRoot(root);
        return 0;
    }

    static int Lua_Save_Get(lua_State* L) {
        const char* key = luaL_checkstring(L, 1);
        YAML::Node root = LoadSaveRoot();
        YAML::Node entry = root[key];
        if (entry && entry.IsMap() && entry["val"]) {
            std::string t = entry["type"] ? entry["type"].as<std::string>() : "str";
            if (t == "bool") {
                lua_pushboolean(L, entry["val"].as<bool>());
                return 1;
            }
            if (t == "num") {
                lua_pushnumber(L, entry["val"].as<double>());
                return 1;
            }
            lua_pushstring(L, entry["val"].as<std::string>().c_str());
            return 1;
        }
        if (lua_gettop(L) >= 2) {
            lua_pushvalue(L, 2);
            return 1;
        }
        lua_pushnil(L);
        return 1;
    }

    static int Lua_Save_HasKey(lua_State* L) {
        const char* key = luaL_checkstring(L, 1);
        YAML::Node root = LoadSaveRoot();
        lua_pushboolean(L, root[key] ? 1 : 0);
        return 1;
    }

    static int Lua_Save_Delete(lua_State* L) {
        const char* key = luaL_checkstring(L, 1);
        YAML::Node root = LoadSaveRoot();
        root.remove(key);
        WriteSaveRoot(root);
        return 0;
    }

    static int Lua_Save_Clear(lua_State* L) {
        (void)L;
        YAML::Node empty(YAML::NodeType::Map);
        WriteSaveRoot(empty);
        return 0;
    }

    // --- Time & Tween Math ---
    static int Lua_Time_Clamp(lua_State* L) {
        double x = luaL_checknumber(L, 1);
        double lo = luaL_checknumber(L, 2);
        double hi = luaL_checknumber(L, 3);
        lua_pushnumber(L, std::max(lo, std::min(hi, x)));
        return 1;
    }

    static int Lua_Time_Lerp(lua_State* L) {
        double a = luaL_checknumber(L, 1);
        double b = luaL_checknumber(L, 2);
        double t = std::max(0.0, std::min(1.0, luaL_checknumber(L, 3)));
        lua_pushnumber(L, a + (b - a) * t);
        return 1;
    }

    static int Lua_Time_Smoothstep(lua_State* L) {
        double e0 = luaL_checknumber(L, 1);
        double e1 = luaL_checknumber(L, 2);
        double x  = luaL_checknumber(L, 3);
        double t = (std::abs(e1 - e0) > 1e-9) ? std::max(0.0, std::min(1.0, (x - e0) / (e1 - e0))) : 0.0;
        lua_pushnumber(L, t * t * (3.0 - 2.0 * t));
        return 1;
    }

    static int Lua_Time_PingPong(lua_State* L) {
        double t = luaL_checknumber(L, 1);
        double len = luaL_checknumber(L, 2);
        if (len <= 1e-9) { lua_pushnumber(L, 0.0); return 1; }
        double r = std::fmod(std::abs(t), len * 2.0);
        lua_pushnumber(L, (r <= len) ? r : (len * 2.0 - r));
        return 1;
    }

    // --- In-memory Cross-Entity Game State ---
    struct RuntimeGameVar {
        enum class Kind { Num, Bool, Str } kind = Kind::Num;
        double num = 0.0;
        bool b = false;
        std::string str;
    };
    static std::unordered_map<std::string, RuntimeGameVar> s_RuntimeGameState;

    void LuaScriptEngine::ClearGameState()
    {
        s_RuntimeGameState.clear();
    }

    static int Lua_Game_Set(lua_State* L) {
        const char* key = luaL_checkstring(L, 1);
        RuntimeGameVar v;
        if (lua_isboolean(L, 2)) {
            v.kind = RuntimeGameVar::Kind::Bool;
            v.b = lua_toboolean(L, 2) != 0;
        } else if (lua_isnumber(L, 2)) {
            v.kind = RuntimeGameVar::Kind::Num;
            v.num = lua_tonumber(L, 2);
        } else {
            v.kind = RuntimeGameVar::Kind::Str;
            v.str = luaL_optstring(L, 2, "");
        }
        s_RuntimeGameState[key] = v;
        return 0;
    }

    static int Lua_Game_Get(lua_State* L) {
        const char* key = luaL_checkstring(L, 1);
        auto it = s_RuntimeGameState.find(key);
        if (it != s_RuntimeGameState.end()) {
            const auto& v = it->second;
            if (v.kind == RuntimeGameVar::Kind::Bool) { lua_pushboolean(L, v.b); return 1; }
            if (v.kind == RuntimeGameVar::Kind::Num)  { lua_pushnumber(L, v.num); return 1; }
            lua_pushstring(L, v.str.c_str());
            return 1;
        }
        if (lua_gettop(L) >= 2) {
            lua_pushvalue(L, 2);
            return 1;
        }
        lua_pushnil(L);
        return 1;
    }

    static int Lua_Game_Add(lua_State* L) {
        const char* key = luaL_checkstring(L, 1);
        double delta = luaL_checknumber(L, 2);
        auto& v = s_RuntimeGameState[key];
        v.kind = RuntimeGameVar::Kind::Num;
        v.num += delta;
        lua_pushnumber(L, v.num);
        return 1;
    }

    static int Lua_Game_Clear(lua_State* L) {
        (void)L;
        s_RuntimeGameState.clear();
        return 0;
    }

    static void RegisterTable(lua_State* L, const char* tableName, const luaL_Reg* funcs)
    {
        lua_newtable(L);
        luaL_setfuncs(L, funcs, 0);
        lua_setglobal(L, tableName);
    }

    void LuaScriptEngine::InitEntity(Entity entity)
    {
        if (!entity || !entity.HasComponent<LuaScriptComponent>()) return;
        auto& lsc = entity.GetComponent<LuaScriptComponent>();
        if (!lsc.Enabled || lsc.ScriptPath.empty() || lsc.Initialized) return;

        lua_State* L = luaL_newstate();
        if (!L) return;
        luaL_openlibs(L);

        // Bind entity and scene into registry
        lua_pushinteger(L, (lua_Integer)(uint32_t)(entt::entity)entity);
        lua_setfield(L, LUA_REGISTRYINDEX, "HeronEntityID");
        lua_pushlightuserdata(L, (void*)entity.GetScene());
        lua_setfield(L, LUA_REGISTRYINDEX, "HeronScenePtr");

        static const luaL_Reg logFuncs[] = {
            {"Info", Lua_LogInfo},
            {"Warn", Lua_LogWarn},
            {"Error", Lua_LogError},
            {nullptr, nullptr}
        };
        RegisterTable(L, "Log", logFuncs);

        static const luaL_Reg inputFuncs[] = {
            {"IsKeyPressed", Lua_InputIsKeyPressed},
            {"IsMousePressed", Lua_InputIsMousePressed},
            {"GetMousePosition", Lua_InputGetMousePosition},
            {"GetMouseDelta", Lua_InputGetMouseDelta},
            {"SetCursorLocked", Lua_InputSetCursorLocked},
            {nullptr, nullptr}
        };
        RegisterTable(L, "Input", inputFuncs);

        static const luaL_Reg transformFuncs[] = {
            {"GetPosition", Lua_TransformGetPos},
            {"SetPosition", Lua_TransformSetPos},
            {"Translate", Lua_TransformTranslate},
            {"GetRotation", Lua_TransformGetRot},
            {"SetRotation", Lua_TransformSetRot},
            {"SetScale", Lua_TransformSetScale},
            {nullptr, nullptr}
        };
        RegisterTable(L, "Transform", transformFuncs);

        static const luaL_Reg audioFuncs[] = {
            {"Play", Lua_AudioPlay},
            {"Stop", Lua_AudioStop},
            {"IsPlaying", Lua_AudioIsPlaying},
            {"SetVolume", Lua_AudioSetVolume},
            {"GetVolume", Lua_AudioGetVolume},
            {"SetPitch", Lua_AudioSetPitch},
            {"SetLoop", Lua_AudioSetLoop},
            {"SetSpatial3D", Lua_AudioSetSpatial3D},
            {"GetTrackCount", Lua_AudioGetTrackCount},
            {"PlayOn", Lua_AudioPlayOn},
            {"StopOn", Lua_AudioStopOn},
            {"SetVolumeOn", Lua_AudioSetVolumeOn},
            {"SetPitchOn", Lua_AudioSetPitchOn},
            {"IsPlayingOn", Lua_AudioIsPlayingOn},
            {nullptr, nullptr}
        };
        RegisterTable(L, "Audio", audioFuncs);

        static const luaL_Reg sceneFuncs[] = {
            {"FindEntity", Lua_SceneFindEntity},
            {"GetEntityPosition", Lua_SceneGetEntityPos},
            {"GetEntityWorldPosition", Lua_SceneGetEntityWorldPos},
            {"SetEntityPosition", Lua_SceneSetEntityPos},
            {"GetEntityRotation", Lua_SceneGetEntityRot},
            {"SetEntityRotation", Lua_SceneSetEntityRot},
            {"SetEntityColor", Lua_SceneSetEntityColor},
            {"SetEntityMaterial", Lua_SceneSetEntityMaterial},
            {"SetEntityEmissive", Lua_SceneSetEntityEmissive},
            {"HasEntity", Lua_SceneHasEntity},
            {"DistanceTo", Lua_SceneDistanceTo},
            {"SpawnPrefab", Lua_SceneSpawnPrefab},
            {"CreateEntity", Lua_SceneCreateEntity},
            {"DestroyEntity", Lua_SceneDestroyEntity},
            {"Load", Lua_SceneLoad},
            {nullptr, nullptr}
        };
        RegisterTable(L, "Scene", sceneFuncs);

        static const luaL_Reg uiFuncs[] = {
            {"Text", Lua_UI_Text},
            {"Panel", Lua_UI_Panel},
            {"Bar", Lua_UI_Bar},
            {"Button", Lua_UI_Button},
            {"Crosshair", Lua_UI_Crosshair},
            {"GetViewportSize", Lua_UI_GetViewportSize},
            {"SetWidgetText", Lua_UI_SetWidgetText},
            {"SetWidgetValue", Lua_UI_SetWidgetValue},
            {"SetWidgetVisible", Lua_UI_SetWidgetVisible},
            {nullptr, nullptr}
        };
        RegisterTable(L, "UI", uiFuncs);

        static const luaL_Reg physicsFuncs[] = {
            {"Raycast", Lua_Physics_Raycast},
            {"GetVelocity", Lua_Physics_GetVelocity},
            {"SetVelocity", Lua_Physics_SetVelocity},
            {"GetAngularVelocity", Lua_Physics_GetAngularVelocity},
            {"SetAngularVelocity", Lua_Physics_SetAngularVelocity},
            {"AddForce", Lua_Physics_AddForce},
            {"AddImpulse", Lua_Physics_AddImpulse},
            {"AddTorque", Lua_Physics_AddTorque},
            {"SetPosition", Lua_Physics_SetPosition},
            {nullptr, nullptr}
        };
        RegisterTable(L, "Physics", physicsFuncs);

        static const luaL_Reg particleFuncs[] = {
            {"Play", Lua_Particles_Play},
            {"Stop", Lua_Particles_Stop},
            {"Burst", Lua_Particles_Burst},
            {"Clear", Lua_Particles_Clear},
            {"SetRate", Lua_Particles_SetRate},
            {"SetColors", Lua_Particles_SetColors},
            {nullptr, nullptr}
        };
        RegisterTable(L, "Particles", particleFuncs);

        static const luaL_Reg saveFuncs[] = {
            {"Set", Lua_Save_Set},
            {"Get", Lua_Save_Get},
            {"HasKey", Lua_Save_HasKey},
            {"Delete", Lua_Save_Delete},
            {"Clear", Lua_Save_Clear},
            {nullptr, nullptr}
        };
        RegisterTable(L, "Save", saveFuncs);

        static const luaL_Reg timeFuncs[] = {
            {"Clamp", Lua_Time_Clamp},
            {"Lerp", Lua_Time_Lerp},
            {"Smoothstep", Lua_Time_Smoothstep},
            {"PingPong", Lua_Time_PingPong},
            {nullptr, nullptr}
        };
        RegisterTable(L, "Time", timeFuncs);

        static const luaL_Reg gameFuncs[] = {
            {"Set", Lua_Game_Set},
            {"Get", Lua_Game_Get},
            {"Add", Lua_Game_Add},
            {"Clear", Lua_Game_Clear},
            {nullptr, nullptr}
        };
        RegisterTable(L, "Game", gameFuncs);

        if (luaL_dofile(L, lsc.ScriptPath.c_str()) != LUA_OK) {
            HRN_CORE_ERROR("Lua error loading '{0}': {1}", lsc.ScriptPath, lua_tostring(L, -1));
            lua_close(L);
            lsc.Initialized = true;
            return;
        }

        lsc.RuntimeState = L;
        lsc.Initialized = true;

        lua_getglobal(L, "OnCreate");
        if (lua_isfunction(L, -1)) {
            if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
                HRN_CORE_ERROR("Lua OnCreate error ({0}): {1}", lsc.ScriptPath, lua_tostring(L, -1));
                lua_pop(L, 1);
            }
        } else {
            lua_pop(L, 1);
        }
    }

    void LuaScriptEngine::UpdateEntity(Entity entity, float deltaTime)
    {
        if (!entity || !entity.HasComponent<LuaScriptComponent>()) return;
        auto& lsc = entity.GetComponent<LuaScriptComponent>();
        if (!lsc.Enabled) return;

        if (!lsc.Initialized) {
            InitEntity(entity);
        }
        if (!lsc.RuntimeState) return;

        lua_State* L = lsc.RuntimeState;
        lua_getglobal(L, "OnUpdate");
        if (lua_isfunction(L, -1)) {
            lua_pushnumber(L, deltaTime);
            if (lua_pcall(L, 1, 0, 0) != LUA_OK) {
                HRN_CORE_ERROR("Lua OnUpdate error ({0}): {1}", lsc.ScriptPath, lua_tostring(L, -1));
                lua_pop(L, 1);
            }
        } else {
            lua_pop(L, 1);
        }
    }

    void LuaScriptEngine::DestroyEntity(Entity entity)
    {
        if (!entity || !entity.HasComponent<LuaScriptComponent>()) return;
        auto& lsc = entity.GetComponent<LuaScriptComponent>();
        if (lsc.RuntimeState) {
            lua_State* L = lsc.RuntimeState;
            lua_getglobal(L, "OnDestroy");
            if (lua_isfunction(L, -1)) {
                if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
                    HRN_CORE_ERROR("Lua OnDestroy error ({0}): {1}", lsc.ScriptPath, lua_tostring(L, -1));
                    lua_pop(L, 1);
                }
            } else {
                lua_pop(L, 1);
            }
            lua_close(L);
            lsc.RuntimeState = nullptr;
        }
        lsc.Initialized = false;
    }

    void LuaScriptEngine::DispatchCollisionEvent(Entity entity, const char* callbackName, Entity other)
    {
        if (!entity || !other || !entity.HasComponent<LuaScriptComponent>()) return;
        auto& lsc = entity.GetComponent<LuaScriptComponent>();
        if (!lsc.Enabled || !lsc.RuntimeState) return;

        lua_State* L = lsc.RuntimeState;
        lua_getglobal(L, callbackName);
        if (lua_isfunction(L, -1)) {
            std::string otherName = other.HasComponent<TagComponent>() ? other.GetComponent<TagComponent>().Tag : "";
            lua_pushstring(L, otherName.c_str());
            lua_pushinteger(L, (lua_Integer)(uint32_t)(entt::entity)other);
            if (lua_pcall(L, 2, 0, 0) != LUA_OK) {
                HRN_CORE_ERROR("Lua {0} error ({1}): {2}", callbackName, lsc.ScriptPath, lua_tostring(L, -1));
                lua_pop(L, 1);
            }
        } else {
            lua_pop(L, 1);
        }
    }

}
