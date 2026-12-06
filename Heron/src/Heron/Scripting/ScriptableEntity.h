#pragma once

#include "Heron/Scene/Entity.h"
#include "Heron/Scene/Components.h"

namespace Heron {

	class ScriptableEntity {
	public:
		virtual ~ScriptableEntity() = default;

		template<typename T>
		T& GetComponent() {
			return m_Entity.GetComponent<T>();
		}

		template<typename T>
		bool HasComponent() {
			return m_Entity.HasComponent<T>();
		}

	protected:
		virtual void OnCreate() {}
		virtual void OnUpdate(float dt) {}
		virtual void OnDestroy() {}
		virtual void OnCollisionEnter(Entity other) {}
		virtual void OnCollisionExit(Entity other) {}
		virtual void OnTriggerEnter(Entity other) {}
		virtual void OnTriggerExit(Entity other) {}

		RaycastHit Raycast(float ox, float oy, float oz, float dx, float dy, float dz, float maxDistance = 100.0f) {
			return m_Entity.m_Scene->Raycast(ox, oy, oz, dx, dy, dz, maxDistance);
		}

		Entity Instantiate(const std::string& name = "Entity") {
			return m_Entity.m_Scene->CreateEntity(name);
		}

		Entity InstantiatePrefab(const std::string& filepath, float x = 0.0f, float y = 0.0f, float z = 0.0f, bool overridePosition = false) {
			return m_Entity.m_Scene->InstantiatePrefab(filepath, x, y, z, overridePosition);
		}

		void LoadScene(const std::string& filepath) {
			m_Entity.m_Scene->RequestLoadScene(filepath);
		}

		void Destroy(Entity entity) {
			m_Entity.m_Scene->DestroyEntity(entity);
		}

		Entity FindEntityByName(const std::string& name) {
			return m_Entity.m_Scene->FindEntityByName(name);
		}

		Entity GetEntity() { return m_Entity; }
		Scene* GetScene() { return m_Entity.m_Scene; }

	private:
		Entity m_Entity;
		friend class Scene;
	};

}
