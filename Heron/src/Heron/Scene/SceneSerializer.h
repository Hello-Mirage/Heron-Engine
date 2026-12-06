#pragma once

#include "Heron/Scene/Scene.h"
#include "Heron/Core/Core.h"

namespace Heron {

	class SceneSerializer
	{
	public:
		SceneSerializer(const Ref<Scene>& scene);
		SceneSerializer(Scene* scene);

		void Serialize(const std::string& filepath);
		bool Deserialize(const std::string& filepath);

		std::string SerializeToString();
		bool DeserializeFromString(const std::string& yamlData);

		bool SerializePrefab(Entity rootEntity, const std::string& filepath);
		Entity InstantiatePrefab(const std::string& filepath, float x = 0.0f, float y = 0.0f, float z = 0.0f, bool overridePosition = false);

	private:
		Ref<Scene> m_Scene;
		Scene* m_RawScene = nullptr;
	};

}
