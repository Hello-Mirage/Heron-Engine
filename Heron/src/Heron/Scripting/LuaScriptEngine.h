#pragma once

#include "Heron/Scene/Entity.h"

struct lua_State;

namespace Heron {

    class LuaScriptEngine {
    public:
        static void InitEntity(Entity entity);
        static void UpdateEntity(Entity entity, float deltaTime);
        static void DestroyEntity(Entity entity);
        static void DispatchCollisionEvent(Entity entity, const char* callbackName, Entity other);
        static void ClearGameState();
    };

}
