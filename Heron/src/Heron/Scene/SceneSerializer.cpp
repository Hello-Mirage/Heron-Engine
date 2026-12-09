#include "hrnpch.h"
#include "SceneSerializer.h"
#include "Entity.h"
#include "Components.h"
#include "Heron/Renderer/Texture.h"

#include <yaml-cpp/yaml.h>
#include <fstream>
#include <unordered_set>
#include <filesystem>

namespace YAML {
	template<>
	struct convert<float[3]> {
		static Node encode(const float rhs[3]) {
			Node node;
			node.push_back(rhs[0]);
			node.push_back(rhs[1]);
			node.push_back(rhs[2]);
			return node;
		}
		static bool decode(const Node& node, float rhs[3]) {
			if (!node.IsSequence() || node.size() != 3) return false;
			rhs[0] = node[0].as<float>();
			rhs[1] = node[1].as<float>();
			rhs[2] = node[2].as<float>();
			return true;
		}
	};

	template<>
	struct convert<float[4]> {
		static Node encode(const float rhs[4]) {
			Node node;
			node.push_back(rhs[0]);
			node.push_back(rhs[1]);
			node.push_back(rhs[2]);
			node.push_back(rhs[3]);
			return node;
		}
		static bool decode(const Node& node, float rhs[4]) {
			if (!node.IsSequence() || node.size() != 4) return false;
			rhs[0] = node[0].as<float>();
			rhs[1] = node[1].as<float>();
			rhs[2] = node[2].as<float>();
			rhs[3] = node[3].as<float>();
			return true;
		}
	};
}

namespace Heron {

	#define WRITE_VEC3(out, name, v) \
		out << YAML::Key << name << YAML::Value << YAML::Flow << YAML::BeginSeq << v[0] << v[1] << v[2] << YAML::EndSeq

	#define WRITE_VEC4(out, name, v) \
		out << YAML::Key << name << YAML::Value << YAML::Flow << YAML::BeginSeq << v[0] << v[1] << v[2] << v[3] << YAML::EndSeq

	SceneSerializer::SceneSerializer(const Ref<Scene>& scene)
		: m_Scene(scene), m_RawScene(scene.get())
	{
	}

	SceneSerializer::SceneSerializer(Scene* scene)
		: m_RawScene(scene)
	{
	}

	static void SerializeEntity(YAML::Emitter& out, Entity entity)
	{
		out << YAML::BeginMap; // Entity
		out << YAML::Key << "Entity" << YAML::Value << (uint32_t)entity; // TODO: UUIDs

		if (entity.HasComponent<TagComponent>()) {
			out << YAML::Key << "TagComponent";
			out << YAML::BeginMap;
			auto& tag = entity.GetComponent<TagComponent>().Tag;
			out << YAML::Key << "Tag" << YAML::Value << tag;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<TransformComponent>()) {
			out << YAML::Key << "TransformComponent";
			out << YAML::BeginMap;
			auto& tc = entity.GetComponent<TransformComponent>();
			WRITE_VEC3(out, "Translation", tc.Translation);
			WRITE_VEC3(out, "Rotation", tc.Rotation);
			WRITE_VEC3(out, "Scale", tc.Scale);
			out << YAML::EndMap;
		}

		if (entity.HasComponent<MeshComponent>()) {
			out << YAML::Key << "MeshComponent";
			out << YAML::BeginMap;
			auto& mc = entity.GetComponent<MeshComponent>();
			out << YAML::Key << "Type" << YAML::Value << (int)mc.Type;
			WRITE_VEC4(out, "Color", mc.Color);
			if (!mc.TexturePath.empty())
				out << YAML::Key << "TexturePath" << YAML::Value << mc.TexturePath;
			if (!mc.ModelPath.empty())
				out << YAML::Key << "ModelPath" << YAML::Value << mc.ModelPath;
			out << YAML::Key << "Metallic" << YAML::Value << mc.Metallic;
			out << YAML::Key << "Roughness" << YAML::Value << mc.Roughness;
			WRITE_VEC3(out, "EmissiveColor", mc.EmissiveColor);
			out << YAML::Key << "EmissiveIntensity" << YAML::Value << mc.EmissiveIntensity;
			out << YAML::Key << "CastShadows" << YAML::Value << mc.CastShadows;
			out << YAML::Key << "DoubleSided" << YAML::Value << mc.DoubleSided;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<RigidBody3DComponent>()) {
			out << YAML::Key << "RigidBody3DComponent";
			out << YAML::BeginMap;
			auto& rb = entity.GetComponent<RigidBody3DComponent>();
			out << YAML::Key << "Type" << YAML::Value << (int)rb.Type;
			out << YAML::Key << "FixedRotation" << YAML::Value << rb.FixedRotation;
			out << YAML::Key << "LinearDamping" << YAML::Value << rb.LinearDamping;
			out << YAML::Key << "AngularDamping" << YAML::Value << rb.AngularDamping;
			out << YAML::Key << "GravityScale" << YAML::Value << rb.GravityScale;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<BoxCollider3DComponent>()) {
			out << YAML::Key << "BoxCollider3DComponent";
			out << YAML::BeginMap;
			auto& bc = entity.GetComponent<BoxCollider3DComponent>();
			WRITE_VEC3(out, "HalfSize", bc.HalfSize);
			out << YAML::Key << "IsTrigger" << YAML::Value << bc.IsTrigger;
			out << YAML::Key << "Friction" << YAML::Value << bc.Friction;
			out << YAML::Key << "Restitution" << YAML::Value << bc.Restitution;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<SphereCollider3DComponent>()) {
			out << YAML::Key << "SphereCollider3DComponent";
			out << YAML::BeginMap;
			auto& sc = entity.GetComponent<SphereCollider3DComponent>();
			out << YAML::Key << "Radius" << YAML::Value << sc.Radius;
			out << YAML::Key << "IsTrigger" << YAML::Value << sc.IsTrigger;
			out << YAML::Key << "Friction" << YAML::Value << sc.Friction;
			out << YAML::Key << "Restitution" << YAML::Value << sc.Restitution;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<CapsuleCollider3DComponent>()) {
			out << YAML::Key << "CapsuleCollider3DComponent";
			out << YAML::BeginMap;
			auto& cc = entity.GetComponent<CapsuleCollider3DComponent>();
			out << YAML::Key << "Radius" << YAML::Value << cc.Radius;
			out << YAML::Key << "Height" << YAML::Value << cc.Height;
			out << YAML::Key << "IsTrigger" << YAML::Value << cc.IsTrigger;
			out << YAML::Key << "Friction" << YAML::Value << cc.Friction;
			out << YAML::Key << "Restitution" << YAML::Value << cc.Restitution;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<NativeScriptComponent>()) {
			out << YAML::Key << "NativeScriptComponent";
			out << YAML::BeginMap;
			auto& nsc = entity.GetComponent<NativeScriptComponent>();
			out << YAML::Key << "ScriptName" << YAML::Value << nsc.ScriptName;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<CameraComponent>()) {
			out << YAML::Key << "CameraComponent";
			out << YAML::BeginMap;
			auto& cc = entity.GetComponent<CameraComponent>();
			out << YAML::Key << "Primary" << YAML::Value << cc.Primary;
			out << YAML::Key << "FOV" << YAML::Value << cc.FOV;
			out << YAML::Key << "NearClip" << YAML::Value << cc.NearClip;
			out << YAML::Key << "FarClip" << YAML::Value << cc.FarClip;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<TerrainComponent>()) {
			out << YAML::Key << "TerrainComponent";
			out << YAML::BeginMap;
			auto& tc = entity.GetComponent<TerrainComponent>();
			out << YAML::Key << "HeightmapPath" << YAML::Value << tc.HeightmapPath;
			out << YAML::Key << "TexturePath" << YAML::Value << tc.TexturePath;
			out << YAML::Key << "Size" << YAML::Value << tc.Size;
			out << YAML::Key << "HeightScale" << YAML::Value << tc.HeightScale;
			out << YAML::Key << "Resolution" << YAML::Value << tc.Resolution;
			out << YAML::Key << "TextureTiling" << YAML::Value << tc.TextureTiling;
			out << YAML::Key << "LayerTexturePaths" << YAML::Value << YAML::BeginSeq;
			for (int i = 0; i < 4; ++i) out << tc.LayerTexturePaths[i];
			out << YAML::EndSeq;
			out << YAML::Key << "GrassTexturePath" << YAML::Value << tc.GrassTexturePath;
			out << YAML::Key << "SplatResolution" << YAML::Value << tc.SplatResolution;
			if (!tc.SplatmapData.empty()) {
				out << YAML::Key << "SplatmapData" << YAML::Value << YAML::Flow << YAML::BeginSeq;
				for (uint8_t b : tc.SplatmapData) out << (int)b;
				out << YAML::EndSeq;
			}
			if (!tc.GrassInstances.empty()) {
				out << YAML::Key << "GrassInstances" << YAML::Value << YAML::Flow << YAML::BeginSeq;
				for (const auto& g : tc.GrassInstances) {
					out << g.X << g.Y << g.Z << g.Scale << g.RotationY << g.Tint;
				}
				out << YAML::EndSeq;
			}
			out << YAML::EndMap;
		}

		if (entity.HasComponent<LightComponent>()) {
			out << YAML::Key << "LightComponent";
			out << YAML::BeginMap;
			auto& lc = entity.GetComponent<LightComponent>();
			out << YAML::Key << "Type" << YAML::Value << (int)lc.Type;
			WRITE_VEC3(out, "Color", lc.Color);
			out << YAML::Key << "Intensity" << YAML::Value << lc.Intensity;
			out << YAML::Key << "Range" << YAML::Value << lc.Range;
			out << YAML::Key << "CastShadows" << YAML::Value << lc.CastShadows;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<EnvironmentComponent>()) {
			out << YAML::Key << "EnvironmentComponent";
			out << YAML::BeginMap;
			auto& env = entity.GetComponent<EnvironmentComponent>();
			WRITE_VEC3(out, "AmbientColor", env.AmbientColor);
			out << YAML::Key << "AmbientIntensity" << YAML::Value << env.AmbientIntensity;
			out << YAML::Key << "FogEnabled" << YAML::Value << env.FogEnabled;
			WRITE_VEC3(out, "FogColor", env.FogColor);
			out << YAML::Key << "FogDensity" << YAML::Value << env.FogDensity;
			out << YAML::Key << "Exposure" << YAML::Value << env.Exposure;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<ParticleEmitterComponent>()) {
			out << YAML::Key << "ParticleEmitterComponent";
			out << YAML::BeginMap;
			auto& pe = entity.GetComponent<ParticleEmitterComponent>();
			out << YAML::Key << "Playing" << YAML::Value << pe.Playing;
			out << YAML::Key << "Loop" << YAML::Value << pe.Loop;
			out << YAML::Key << "EmitRate" << YAML::Value << pe.EmitRate;
			out << YAML::Key << "MaxParticles" << YAML::Value << pe.MaxParticles;
			out << YAML::Key << "Lifetime" << YAML::Value << pe.Lifetime;
			out << YAML::Key << "StartSize" << YAML::Value << pe.StartSize;
			out << YAML::Key << "EndSize" << YAML::Value << pe.EndSize;
			WRITE_VEC3(out, "Velocity", pe.Velocity);
			WRITE_VEC3(out, "VelocitySpread", pe.VelocitySpread);
			out << YAML::Key << "Gravity" << YAML::Value << pe.Gravity;
			WRITE_VEC4(out, "StartColor", pe.StartColor);
			WRITE_VEC4(out, "EndColor", pe.EndColor);
			out << YAML::Key << "Additive" << YAML::Value << pe.Additive;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<SkyboxComponent>()) {
			out << YAML::Key << "SkyboxComponent";
			out << YAML::BeginMap;
			auto& sc = entity.GetComponent<SkyboxComponent>();
			out << YAML::Key << "Right" << YAML::Value << sc.TexturePaths[0];
			out << YAML::Key << "Left" << YAML::Value << sc.TexturePaths[1];
			out << YAML::Key << "Top" << YAML::Value << sc.TexturePaths[2];
			out << YAML::Key << "Bottom" << YAML::Value << sc.TexturePaths[3];
			out << YAML::Key << "Front" << YAML::Value << sc.TexturePaths[4];
			out << YAML::Key << "Back" << YAML::Value << sc.TexturePaths[5];
			out << YAML::EndMap;
		}

		if (entity.HasComponent<AudioComponent>()) {
			out << YAML::Key << "AudioComponent";
			out << YAML::BeginMap;
			auto& ac = entity.GetComponent<AudioComponent>();
			out << YAML::Key << "Play" << YAML::Value << ac.Play;
			out << YAML::Key << "Shuffle" << YAML::Value << ac.Shuffle;
			out << YAML::Key << "Loop" << YAML::Value << ac.Loop;
			out << YAML::Key << "Volume" << YAML::Value << ac.Volume;
			out << YAML::Key << "Pitch" << YAML::Value << ac.Pitch;
			out << YAML::Key << "Spatial3D" << YAML::Value << ac.Spatial3D;
			out << YAML::Key << "MinDistance" << YAML::Value << ac.MinDistance;
			out << YAML::Key << "MaxDistance" << YAML::Value << ac.MaxDistance;
			out << YAML::Key << "AudioPaths" << YAML::Value << YAML::BeginSeq;
			for (const auto& path : ac.AudioPaths) {
				out << path;
			}
			out << YAML::EndSeq;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<LuaScriptComponent>()) {
			out << YAML::Key << "LuaScriptComponent";
			out << YAML::BeginMap;
			auto& lsc = entity.GetComponent<LuaScriptComponent>();
			out << YAML::Key << "ScriptPath" << YAML::Value << lsc.ScriptPath;
			out << YAML::Key << "Enabled" << YAML::Value << lsc.Enabled;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<UIWidgetComponent>()) {
			out << YAML::Key << "UIWidgetComponent";
			out << YAML::BeginMap;
			auto& ui = entity.GetComponent<UIWidgetComponent>();
			out << YAML::Key << "Type" << YAML::Value << (int)ui.Type;
			out << YAML::Key << "Text" << YAML::Value << ui.Text;
			out << YAML::Key << "Position" << YAML::Value << YAML::Flow << YAML::BeginSeq << ui.Position[0] << ui.Position[1] << YAML::EndSeq;
			out << YAML::Key << "Size" << YAML::Value << YAML::Flow << YAML::BeginSeq << ui.Size[0] << ui.Size[1] << YAML::EndSeq;
			out << YAML::Key << "FontSize" << YAML::Value << ui.FontSize;
			out << YAML::Key << "Value" << YAML::Value << ui.Value;
			WRITE_VEC4(out, "Color", ui.Color);
			out << YAML::Key << "Visible" << YAML::Value << ui.Visible;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<RelationshipComponent>()) {
			out << YAML::Key << "RelationshipComponent";
			out << YAML::BeginMap;
			auto& rc = entity.GetComponent<RelationshipComponent>();
			out << YAML::Key << "Parent" << YAML::Value << (uint32_t)rc.Parent;
			out << YAML::Key << "Children" << YAML::Value << YAML::BeginSeq;
			for (auto child : rc.Children) {
				out << (uint32_t)child;
			}
			out << YAML::EndSeq;
			out << YAML::EndMap;
		}

		out << YAML::EndMap; // Entity
	}

	std::string SceneSerializer::SerializeToString()
	{
		YAML::Emitter out;
		out << YAML::BeginMap;
		out << YAML::Key << "Scene" << YAML::Value << "Untitled";
		out << YAML::Key << "Entities" << YAML::Value << YAML::BeginSeq;

		if (m_RawScene) {
			m_RawScene->GetRegistry().each([&](auto entityID) {
				Entity entity = { entityID, m_RawScene };
				if (!entity) return;
				SerializeEntity(out, entity);
			});
		}

		out << YAML::EndSeq;
		out << YAML::EndMap;
		return std::string(out.c_str());
	}

	void SceneSerializer::Serialize(const std::string& filepath)
	{
		std::ofstream fout(filepath);
		fout << SerializeToString();
	}

	bool SceneSerializer::Deserialize(const std::string& filepath)
	{
		std::ifstream stream(filepath);
		std::stringstream strStream;
		strStream << stream.rdbuf();
		return DeserializeFromString(strStream.str());
	}

	static Entity DeserializeEntityNode(Scene* scene, const YAML::Node& entity, std::unordered_map<uint32_t, entt::entity>& enttMap)
	{
		uint32_t uuid = entity["Entity"].as<uint32_t>();

		std::string name;
		auto tagComponent = entity["TagComponent"];
		if (tagComponent)
			name = tagComponent["Tag"].as<std::string>();

		Entity deserializedEntity = scene->CreateEntity(name);
		enttMap[uuid] = (entt::entity)deserializedEntity;

		auto transformComponent = entity["TransformComponent"];
		if (transformComponent) {
			auto& tc = deserializedEntity.GetComponent<TransformComponent>();
			tc.Translation[0] = transformComponent["Translation"][0].as<float>();
			tc.Translation[1] = transformComponent["Translation"][1].as<float>();
			tc.Translation[2] = transformComponent["Translation"][2].as<float>();

			tc.Rotation[0] = transformComponent["Rotation"][0].as<float>();
			tc.Rotation[1] = transformComponent["Rotation"][1].as<float>();
			tc.Rotation[2] = transformComponent["Rotation"][2].as<float>();

			tc.Scale[0] = transformComponent["Scale"][0].as<float>();
			tc.Scale[1] = transformComponent["Scale"][1].as<float>();
			tc.Scale[2] = transformComponent["Scale"][2].as<float>();
		}

				auto meshComponent = entity["MeshComponent"];
				if (meshComponent) {
					auto& mc = deserializedEntity.AddComponent<MeshComponent>();
					mc.Type = (PrimitiveType)meshComponent["Type"].as<int>();
					
					mc.Color[0] = meshComponent["Color"][0].as<float>();
					mc.Color[1] = meshComponent["Color"][1].as<float>();
					mc.Color[2] = meshComponent["Color"][2].as<float>();
					mc.Color[3] = meshComponent["Color"][3].as<float>();
					
					if (meshComponent["TexturePath"])
						mc.TexturePath = meshComponent["TexturePath"].as<std::string>();
					if (meshComponent["ModelPath"])
						mc.ModelPath = meshComponent["ModelPath"].as<std::string>();
					if (meshComponent["Metallic"])
						mc.Metallic = meshComponent["Metallic"].as<float>();
					if (meshComponent["Roughness"])
						mc.Roughness = meshComponent["Roughness"].as<float>();
					if (meshComponent["EmissiveColor"]) {
						mc.EmissiveColor[0] = meshComponent["EmissiveColor"][0].as<float>();
						mc.EmissiveColor[1] = meshComponent["EmissiveColor"][1].as<float>();
						mc.EmissiveColor[2] = meshComponent["EmissiveColor"][2].as<float>();
					}
					if (meshComponent["EmissiveIntensity"])
						mc.EmissiveIntensity = meshComponent["EmissiveIntensity"].as<float>();
					if (meshComponent["CastShadows"])
						mc.CastShadows = meshComponent["CastShadows"].as<bool>();
					if (meshComponent["DoubleSided"])
						mc.DoubleSided = meshComponent["DoubleSided"].as<bool>();
				}

				auto rigidBodyComponent = entity["RigidBody3DComponent"];
				if (rigidBodyComponent) {
					auto& rb = deserializedEntity.AddComponent<RigidBody3DComponent>();
					rb.Type = (b3BodyType)rigidBodyComponent["Type"].as<int>();
					if (rigidBodyComponent["FixedRotation"])
						rb.FixedRotation = rigidBodyComponent["FixedRotation"].as<bool>();
					if (rigidBodyComponent["LinearDamping"])
						rb.LinearDamping = rigidBodyComponent["LinearDamping"].as<float>();
					if (rigidBodyComponent["AngularDamping"])
						rb.AngularDamping = rigidBodyComponent["AngularDamping"].as<float>();
					if (rigidBodyComponent["GravityScale"])
						rb.GravityScale = rigidBodyComponent["GravityScale"].as<float>();
				}

				auto boxColliderComponent = entity["BoxCollider3DComponent"];
				if (boxColliderComponent) {
					auto& bc = deserializedEntity.AddComponent<BoxCollider3DComponent>();
					bc.HalfSize[0] = boxColliderComponent["HalfSize"][0].as<float>();
					bc.HalfSize[1] = boxColliderComponent["HalfSize"][1].as<float>();
					bc.HalfSize[2] = boxColliderComponent["HalfSize"][2].as<float>();
					if (boxColliderComponent["IsTrigger"]) bc.IsTrigger = boxColliderComponent["IsTrigger"].as<bool>();
					if (boxColliderComponent["Friction"]) bc.Friction = boxColliderComponent["Friction"].as<float>();
					if (boxColliderComponent["Restitution"]) bc.Restitution = boxColliderComponent["Restitution"].as<float>();
				}

				auto sphereColliderComponent = entity["SphereCollider3DComponent"];
				if (sphereColliderComponent) {
					auto& sc = deserializedEntity.AddComponent<SphereCollider3DComponent>();
					if (sphereColliderComponent["Radius"]) sc.Radius = sphereColliderComponent["Radius"].as<float>();
					if (sphereColliderComponent["IsTrigger"]) sc.IsTrigger = sphereColliderComponent["IsTrigger"].as<bool>();
					if (sphereColliderComponent["Friction"]) sc.Friction = sphereColliderComponent["Friction"].as<float>();
					if (sphereColliderComponent["Restitution"]) sc.Restitution = sphereColliderComponent["Restitution"].as<float>();
				}

				auto capsuleColliderComponent = entity["CapsuleCollider3DComponent"];
				if (capsuleColliderComponent) {
					auto& cc = deserializedEntity.AddComponent<CapsuleCollider3DComponent>();
					if (capsuleColliderComponent["Radius"]) cc.Radius = capsuleColliderComponent["Radius"].as<float>();
					if (capsuleColliderComponent["Height"]) cc.Height = capsuleColliderComponent["Height"].as<float>();
					if (capsuleColliderComponent["IsTrigger"]) cc.IsTrigger = capsuleColliderComponent["IsTrigger"].as<bool>();
					if (capsuleColliderComponent["Friction"]) cc.Friction = capsuleColliderComponent["Friction"].as<float>();
					if (capsuleColliderComponent["Restitution"]) cc.Restitution = capsuleColliderComponent["Restitution"].as<float>();
				}

				auto nativeScriptComponent = entity["NativeScriptComponent"];
				if (nativeScriptComponent) {
					auto& nsc = deserializedEntity.AddComponent<NativeScriptComponent>();
					nsc.ScriptName = nativeScriptComponent["ScriptName"].as<std::string>();
				}

				auto cameraComponent = entity["CameraComponent"];
				if (cameraComponent) {
					auto& cc = deserializedEntity.AddComponent<CameraComponent>();
					cc.Primary = cameraComponent["Primary"].as<bool>();
					cc.FOV = cameraComponent["FOV"].as<float>();
					cc.NearClip = cameraComponent["NearClip"].as<float>();
					cc.FarClip = cameraComponent["FarClip"].as<float>();
				}

				auto lightComponent = entity["LightComponent"];
				if (lightComponent) {
					auto& lc = deserializedEntity.AddComponent<LightComponent>();
					if (lightComponent["Type"]) lc.Type = (LightType)lightComponent["Type"].as<int>();
					lc.Color[0] = lightComponent["Color"][0].as<float>();
					lc.Color[1] = lightComponent["Color"][1].as<float>();
					lc.Color[2] = lightComponent["Color"][2].as<float>();
					lc.Intensity = lightComponent["Intensity"].as<float>();
					if (lightComponent["Range"]) lc.Range = lightComponent["Range"].as<float>();
					if (lightComponent["CastShadows"]) lc.CastShadows = lightComponent["CastShadows"].as<bool>();
				}

				auto envComponent = entity["EnvironmentComponent"];
				if (envComponent) {
					auto& env = deserializedEntity.AddComponent<EnvironmentComponent>();
					if (envComponent["AmbientColor"]) {
						env.AmbientColor[0] = envComponent["AmbientColor"][0].as<float>();
						env.AmbientColor[1] = envComponent["AmbientColor"][1].as<float>();
						env.AmbientColor[2] = envComponent["AmbientColor"][2].as<float>();
					}
					if (envComponent["AmbientIntensity"]) env.AmbientIntensity = envComponent["AmbientIntensity"].as<float>();
					if (envComponent["FogEnabled"]) env.FogEnabled = envComponent["FogEnabled"].as<bool>();
					if (envComponent["FogColor"]) {
						env.FogColor[0] = envComponent["FogColor"][0].as<float>();
						env.FogColor[1] = envComponent["FogColor"][1].as<float>();
						env.FogColor[2] = envComponent["FogColor"][2].as<float>();
					}
					if (envComponent["FogDensity"]) env.FogDensity = envComponent["FogDensity"].as<float>();
					if (envComponent["Exposure"]) env.Exposure = envComponent["Exposure"].as<float>();
				}

				auto particleComponent = entity["ParticleEmitterComponent"];
				if (particleComponent) {
					auto& pe = deserializedEntity.AddComponent<ParticleEmitterComponent>();
					if (particleComponent["Playing"]) pe.Playing = particleComponent["Playing"].as<bool>();
					if (particleComponent["Loop"]) pe.Loop = particleComponent["Loop"].as<bool>();
					if (particleComponent["EmitRate"]) pe.EmitRate = particleComponent["EmitRate"].as<float>();
					if (particleComponent["MaxParticles"]) pe.MaxParticles = particleComponent["MaxParticles"].as<int>();
					if (particleComponent["Lifetime"]) pe.Lifetime = particleComponent["Lifetime"].as<float>();
					if (particleComponent["StartSize"]) pe.StartSize = particleComponent["StartSize"].as<float>();
					if (particleComponent["EndSize"]) pe.EndSize = particleComponent["EndSize"].as<float>();
					if (particleComponent["Velocity"]) {
						pe.Velocity[0] = particleComponent["Velocity"][0].as<float>();
						pe.Velocity[1] = particleComponent["Velocity"][1].as<float>();
						pe.Velocity[2] = particleComponent["Velocity"][2].as<float>();
					}
					if (particleComponent["VelocitySpread"]) {
						pe.VelocitySpread[0] = particleComponent["VelocitySpread"][0].as<float>();
						pe.VelocitySpread[1] = particleComponent["VelocitySpread"][1].as<float>();
						pe.VelocitySpread[2] = particleComponent["VelocitySpread"][2].as<float>();
					}
					if (particleComponent["Gravity"]) pe.Gravity = particleComponent["Gravity"].as<float>();
					if (particleComponent["StartColor"]) {
						for (int i = 0; i < 4; ++i) pe.StartColor[i] = particleComponent["StartColor"][i].as<float>();
					}
					if (particleComponent["EndColor"]) {
						for (int i = 0; i < 4; ++i) pe.EndColor[i] = particleComponent["EndColor"][i].as<float>();
					}
					if (particleComponent["Additive"]) pe.Additive = particleComponent["Additive"].as<bool>();
				}

				auto terrainComponent = entity["TerrainComponent"];
				if (terrainComponent) {
					auto& tc = deserializedEntity.AddComponent<TerrainComponent>();
					tc.HeightmapPath = terrainComponent["HeightmapPath"].as<std::string>();
					tc.TexturePath = terrainComponent["TexturePath"].as<std::string>();
					tc.Size = terrainComponent["Size"].as<float>();
					tc.HeightScale = terrainComponent["HeightScale"].as<float>();
					tc.Resolution = terrainComponent["Resolution"].as<int>();
					if (terrainComponent["TextureTiling"]) {
						tc.TextureTiling = terrainComponent["TextureTiling"].as<float>();
					} else {
						tc.TextureTiling = 1.0f; // Default if not present in older save files
					}
					if (terrainComponent["LayerTexturePaths"]) {
						auto layers = terrainComponent["LayerTexturePaths"];
						for (int i = 0; i < 4 && i < (int)layers.size(); ++i) {
							tc.LayerTexturePaths[i] = layers[i].as<std::string>();
						}
					}
					if (terrainComponent["GrassTexturePath"]) {
						tc.GrassTexturePath = terrainComponent["GrassTexturePath"].as<std::string>();
					}
					if (terrainComponent["SplatResolution"]) {
						tc.SplatResolution = terrainComponent["SplatResolution"].as<int>();
					}
					if (terrainComponent["SplatmapData"]) {
						auto splat = terrainComponent["SplatmapData"];
						tc.SplatmapData.reserve(splat.size());
						for (size_t i = 0; i < splat.size(); ++i) {
							tc.SplatmapData.push_back((uint8_t)splat[i].as<int>());
						}
						tc.SplatmapDirty = true;
					}
					if (terrainComponent["GrassInstances"]) {
						auto grass = terrainComponent["GrassInstances"];
						for (size_t i = 0; i + 5 < grass.size(); i += 6) {
							GrassBlade b;
							b.X = grass[i + 0].as<float>();
							b.Y = grass[i + 1].as<float>();
							b.Z = grass[i + 2].as<float>();
							b.Scale = grass[i + 3].as<float>();
							b.RotationY = grass[i + 4].as<float>();
							b.Tint = grass[i + 5].as<float>();
							tc.GrassInstances.push_back(b);
						}
						tc.GrassDirty = true;
					}
				}

				auto skyboxComponent = entity["SkyboxComponent"];
				if (skyboxComponent) {
					auto& sc = deserializedEntity.AddComponent<SkyboxComponent>();
					sc.TexturePaths[0] = skyboxComponent["Right"].as<std::string>();
					sc.TexturePaths[1] = skyboxComponent["Left"].as<std::string>();
					sc.TexturePaths[2] = skyboxComponent["Top"].as<std::string>();
					sc.TexturePaths[3] = skyboxComponent["Bottom"].as<std::string>();
					sc.TexturePaths[4] = skyboxComponent["Front"].as<std::string>();
					sc.TexturePaths[5] = skyboxComponent["Back"].as<std::string>();
					
					// Pre-load the skybox if paths are somewhat valid
					bool hasAll = true;
					for (int i=0; i<6; i++) {
						if (sc.TexturePaths[i].empty()) hasAll = false;
					}
					if (hasAll) {
						std::vector<std::string> paths;
						for (int i=0; i<6; i++) paths.push_back(sc.TexturePaths[i]);
						sc.Texture = TextureCube::Create(paths);
					}
				}

				auto audioComponent = entity["AudioComponent"];
				if (audioComponent) {
					auto& ac = deserializedEntity.AddComponent<AudioComponent>();
					if (audioComponent["Play"]) ac.Play = audioComponent["Play"].as<bool>();
					if (audioComponent["Shuffle"]) ac.Shuffle = audioComponent["Shuffle"].as<bool>();
					if (audioComponent["Loop"]) ac.Loop = audioComponent["Loop"].as<bool>();
					if (audioComponent["Volume"]) ac.Volume = audioComponent["Volume"].as<float>();
					if (audioComponent["Pitch"]) ac.Pitch = audioComponent["Pitch"].as<float>();
					if (audioComponent["Spatial3D"]) ac.Spatial3D = audioComponent["Spatial3D"].as<bool>();
					if (audioComponent["MinDistance"]) ac.MinDistance = audioComponent["MinDistance"].as<float>();
					if (audioComponent["MaxDistance"]) ac.MaxDistance = audioComponent["MaxDistance"].as<float>();
					auto pathsNode = audioComponent["AudioPaths"];
					if (pathsNode) {
						for (auto pathNode : pathsNode) {
							ac.AudioPaths.push_back(pathNode.as<std::string>());
						}
					}
				}

				auto luaComponent = entity["LuaScriptComponent"];
				if (luaComponent) {
					auto& lsc = deserializedEntity.AddComponent<LuaScriptComponent>();
					if (luaComponent["ScriptPath"]) lsc.ScriptPath = luaComponent["ScriptPath"].as<std::string>();
					if (luaComponent["Enabled"]) lsc.Enabled = luaComponent["Enabled"].as<bool>();
				}

				auto uiComponent = entity["UIWidgetComponent"];
				if (uiComponent) {
					auto& ui = deserializedEntity.AddComponent<UIWidgetComponent>();
					if (uiComponent["Type"]) ui.Type = (UIWidgetType)uiComponent["Type"].as<int>();
					if (uiComponent["Text"]) ui.Text = uiComponent["Text"].as<std::string>();
					if (uiComponent["Position"]) {
						ui.Position[0] = uiComponent["Position"][0].as<float>();
						ui.Position[1] = uiComponent["Position"][1].as<float>();
					}
					if (uiComponent["Size"]) {
						ui.Size[0] = uiComponent["Size"][0].as<float>();
						ui.Size[1] = uiComponent["Size"][1].as<float>();
					}
					if (uiComponent["FontSize"]) ui.FontSize = uiComponent["FontSize"].as<float>();
					if (uiComponent["Value"]) ui.Value = uiComponent["Value"].as<float>();
					if (uiComponent["Color"]) {
						ui.Color[0] = uiComponent["Color"][0].as<float>();
						ui.Color[1] = uiComponent["Color"][1].as<float>();
						ui.Color[2] = uiComponent["Color"][2].as<float>();
						ui.Color[3] = uiComponent["Color"][3].as<float>();
					}
					if (uiComponent["Visible"]) ui.Visible = uiComponent["Visible"].as<bool>();
				}

				auto relComponent = entity["RelationshipComponent"];
				if (relComponent) {
					auto& rc = deserializedEntity.GetComponent<RelationshipComponent>();
					rc.Parent = (entt::entity)relComponent["Parent"].as<uint32_t>();
					rc.Children.clear();
					auto childrenNode = relComponent["Children"];
					if (childrenNode) {
						for (auto child : childrenNode) {
							rc.Children.push_back((entt::entity)child.as<uint32_t>());
						}
					}
				}
		return deserializedEntity;
	}

	static void RemapRelationships(Scene* scene, const std::vector<entt::entity>& targetEntities, const std::unordered_map<uint32_t, entt::entity>& enttMap)
	{
		auto& reg = scene->GetRegistry();
		for (entt::entity entityID : targetEntities) {
			if (!reg.valid(entityID) || !reg.all_of<RelationshipComponent>(entityID)) continue;
			auto& rc = reg.get<RelationshipComponent>(entityID);
			if (rc.Parent != entt::null) {
				auto it = enttMap.find((uint32_t)rc.Parent);
				rc.Parent = (it != enttMap.end()) ? it->second : entt::null;
			}
			for (size_t i = 0; i < rc.Children.size(); i++) {
				auto it = enttMap.find((uint32_t)rc.Children[i]);
				rc.Children[i] = (it != enttMap.end()) ? it->second : entt::null;
			}
			rc.Children.erase(std::remove(rc.Children.begin(), rc.Children.end(), entt::null), rc.Children.end());
		}
	}

	bool SceneSerializer::DeserializeFromString(const std::string& yamlData)
	{
		if (!m_RawScene) return false;
		YAML::Node data = YAML::Load(yamlData);
		if (!data["Scene"])
			return false;

		std::string sceneName = data["Scene"].as<std::string>();
		HRN_CORE_INFO("Deserializing scene '{0}'", sceneName);

		auto entities = data["Entities"];
		if (entities) {
			std::unordered_map<uint32_t, entt::entity> enttMap;
			std::vector<entt::entity> spawned;

			for (auto entity : entities) {
				Entity deserialized = DeserializeEntityNode(m_RawScene, entity, enttMap);
				spawned.push_back((entt::entity)deserialized);
			}

			RemapRelationships(m_RawScene, spawned, enttMap);
		}

		return true;
	}

	static void CollectPrefabSubtree(Scene* scene, Entity entity, std::vector<Entity>& outEntities, std::unordered_set<uint32_t>& visited)
	{
		if (!entity) return;
		uint32_t raw = (uint32_t)(entt::entity)entity;
		if (!visited.insert(raw).second) return;
		outEntities.push_back(entity);
		if (entity.HasComponent<RelationshipComponent>()) {
			const auto& children = entity.GetComponent<RelationshipComponent>().Children;
			for (auto childId : children) {
				if (scene->GetRegistry().valid(childId)) {
					CollectPrefabSubtree(scene, Entity{ childId, scene }, outEntities, visited);
				}
			}
		}
	}

	bool SceneSerializer::SerializePrefab(Entity rootEntity, const std::string& filepath)
	{
		if (!rootEntity || !m_RawScene) return false;
		std::vector<Entity> subtree;
		std::unordered_set<uint32_t> visited;
		CollectPrefabSubtree(m_RawScene, rootEntity, subtree, visited);
		if (subtree.empty()) return false;

		std::filesystem::path outPath(filepath);
		if (outPath.has_parent_path()) {
			std::error_code ec;
			std::filesystem::create_directories(outPath.parent_path(), ec);
		}

		std::string prefabName = rootEntity.HasComponent<TagComponent>()
			? rootEntity.GetComponent<TagComponent>().Tag
			: "Prefab";

		YAML::Emitter out;
		out << YAML::BeginMap;
		out << YAML::Key << "Prefab" << YAML::Value << prefabName;
		out << YAML::Key << "Entities" << YAML::Value << YAML::BeginSeq;
		for (Entity e : subtree) {
			SerializeEntity(out, e);
		}
		out << YAML::EndSeq;
		out << YAML::EndMap;

		std::ofstream fout(filepath);
		if (!fout.is_open()) return false;
		fout << out.c_str();
		return true;
	}

	Entity SceneSerializer::InstantiatePrefab(const std::string& filepath, float x, float y, float z, bool overridePosition)
	{
		if (!m_RawScene) return {};
		std::ifstream stream(filepath);
		if (!stream.is_open()) return {};
		std::stringstream strStream;
		strStream << stream.rdbuf();

		YAML::Node data = YAML::Load(strStream.str());
		if (!data["Entities"]) return {};

		auto entities = data["Entities"];
		std::unordered_map<uint32_t, entt::entity> enttMap;
		std::vector<entt::entity> spawned;

		for (auto entityNode : entities) {
			Entity deserialized = DeserializeEntityNode(m_RawScene, entityNode, enttMap);
			spawned.push_back((entt::entity)deserialized);
		}

		RemapRelationships(m_RawScene, spawned, enttMap);

		if (spawned.empty()) return {};
		Entity root{ spawned.front(), m_RawScene };
		if (root.HasComponent<RelationshipComponent>()) {
			root.GetComponent<RelationshipComponent>().Parent = entt::null;
		}
		if (overridePosition && root.HasComponent<TransformComponent>()) {
			auto& tc = root.GetComponent<TransformComponent>();
			tc.Translation[0] = x;
			tc.Translation[1] = y;
			tc.Translation[2] = z;
		}
		return root;
	}

}
