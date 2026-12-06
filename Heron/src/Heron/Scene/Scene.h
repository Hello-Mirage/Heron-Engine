#pragma once

#include "hrnpch.h"
#include <entt/entt.hpp>
#include <box3d/box3d.h>

namespace Heron {

	class Entity;

	struct RaycastHit {
		bool Hit = false;
		entt::entity HitEntity = entt::null;
		std::string HitEntityName;
		float Distance = 0.0f;
		float Point[3] = { 0.0f, 0.0f, 0.0f };
		float Normal[3] = { 0.0f, 0.0f, 0.0f };
	};

	class Scene {
	public:
		Scene();
		~Scene();
		static Ref<Scene> Copy(Ref<Scene> other);

		Entity CreateEntity(const std::string& name = std::string());
		void DestroyEntity(Entity entity);
		Entity DuplicateEntity(Entity entity);
		Entity FindEntityByName(const std::string& name);
		Entity InstantiatePrefab(const std::string& filepath, float x = 0.0f, float y = 0.0f, float z = 0.0f, bool overridePosition = false);

		RaycastHit Raycast(float ox, float oy, float oz, float dx, float dy, float dz, float maxDistance = 100.0f) const;
		b3WorldId GetPhysicsWorld() const { return m_PhysicsWorld; }

		void RequestLoadScene(const std::string& filepath);
		std::string ConsumePendingSceneLoad();

		void OnUpdateEditor(float deltaTime);
		void OnUpdateRuntime(float deltaTime);

		entt::registry& GetRegistry() { return m_Registry; }

	private:
		void UpdateParticles(float deltaTime);
		Entity FindEntityByBody(b3BodyId bodyId);
		void DispatchPhysicsCallback(Entity entity, const char* callbackName, Entity other);

		entt::registry m_Registry;
		b3WorldId m_PhysicsWorld;
		std::string m_PendingSceneLoad;

		friend class Entity;
	};

}
