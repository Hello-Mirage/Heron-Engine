#include "hrnpch.h"
#include "LuaScriptEngine.h"
#include "Heron/Scene/Scene.h"
#include "Heron/Scene/Components.h"
#include "Heron/Core/Input.h"
#include "Heron/Core/KeyCodes.h"
#include "Heron/Core/Log.h"
#include "Heron/Audio/AudioSystem.h"

extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}

#include <glm/glm.hpp>
#include <algorithm>
#include <cctype>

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
    static int Lua_InputIsKeyPressed(lua_State* L) {
        const char* keyName = luaL_checkstring(L, 1);
        int code = ParseKeyCode(keyName);
        lua_pushboolean(L, (code >= 0) ? Input::IsKeyPressed(code) : false);
        return 1;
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
            {nullptr, nullptr}
        };
        RegisterTable(L, "Input", inputFuncs);

        static const luaL_Reg transformFuncs[] = {
            {"GetPosition", Lua_TransformGetPos},
            {"SetPosition", Lua_TransformSetPos},
            {"Translate", Lua_TransformTranslate},
            {"GetRotation", Lua_TransformGetRot},
            {"SetRotation", Lua_TransformSetRot},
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
            {"DistanceTo", Lua_SceneDistanceTo},
            {nullptr, nullptr}
        };
        RegisterTable(L, "Scene", sceneFuncs);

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

}
