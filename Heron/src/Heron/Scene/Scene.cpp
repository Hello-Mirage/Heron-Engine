#include "hrnpch.h"
#include "Scene.h"
#include "Entity.h"
#include "Components.h"
#include "Heron/Scripting/ScriptableEntity.h"
#include "Heron/Scripting/ScriptRegistry.h"
#include "Heron/Scripting/LuaScriptEngine.h"
#include "Heron/Audio/AudioSystem.h"
#include "Heron/UI/UISystem.h"
#include "Heron/Renderer/TerrainGenerator.h"
#include "SceneSerializer.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <random>


namespace Heron {

	Scene::Scene() {
		b3WorldDef worldDef = b3DefaultWorldDef();
		m_PhysicsWorld = b3CreateWorld(&worldDef);
	}

	Scene::~Scene() {
		auto scriptView = m_Registry.view<NativeScriptComponent>();
		for (auto e : scriptView) {
			auto& nsc = scriptView.get<NativeScriptComponent>(e);
			if (nsc.Instance) {
				nsc.Instance->OnDestroy();
				delete nsc.Instance;
				nsc.Instance = nullptr;
			}
		}

		auto luaView = m_Registry.view<LuaScriptComponent>();
		for (auto e : luaView) {
			LuaScriptEngine::DestroyEntity(Entity{ e, this });
		}

		if (!B3_IS_NULL(m_PhysicsWorld)) {
			b3DestroyWorld(m_PhysicsWorld);
			m_PhysicsWorld = b3_nullWorldId;
		}

		auto terrainView = m_Registry.view<TerrainComponent>();
		for (auto e : terrainView) {
			auto& terrain = terrainView.get<TerrainComponent>(e);
			terrain.RuntimeBody = b3_nullBodyId;
			if (terrain.RuntimeHeightField) {
				b3DestroyHeightField(terrain.RuntimeHeightField);
				terrain.RuntimeHeightField = nullptr;
			}
		}
	}

	template<typename Component>
	static void CopyComponent(entt::registry& dst, entt::registry& src, const std::unordered_map<entt::entity, entt::entity>& enttMap)
	{
		auto view = src.view<Component>();
		for (auto e : view)
		{
			entt::entity dstEnttID = enttMap.at(e);
			auto& component = src.get<Component>(e);
			dst.emplace_or_replace<Component>(dstEnttID, component);
		}
	}

	template<typename Component>
	static void CopyComponentIfExists(Entity dst, Entity src)
	{
		if (src.HasComponent<Component>())
			dst.AddOrReplaceComponent<Component>(src.GetComponent<Component>());
	}

	Ref<Scene> Scene::Copy(Ref<Scene> other) {
		Ref<Scene> newScene = CreateRef<Scene>();
		
		std::unordered_map<entt::entity, entt::entity> enttMap;
		
		auto& srcRegistry = other->m_Registry;
		auto& dstRegistry = newScene->m_Registry;
		
		auto idView = srcRegistry.view<TagComponent>();
		for (auto e : idView)
		{
			auto& tag = srcRegistry.get<TagComponent>(e).Tag;
			Entity newEntity = newScene->CreateEntity(tag);
			enttMap[e] = (entt::entity)newEntity;
		}
		
		CopyComponent<TransformComponent>(dstRegistry, srcRegistry, enttMap);
		CopyComponent<SpriteRendererComponent>(dstRegistry, srcRegistry, enttMap);
		CopyComponent<MeshComponent>(dstRegistry, srcRegistry, enttMap);
		CopyComponent<LightComponent>(dstRegistry, srcRegistry, enttMap);
		CopyComponent<EnvironmentComponent>(dstRegistry, srcRegistry, enttMap);
		CopyComponent<ParticleEmitterComponent>(dstRegistry, srcRegistry, enttMap);
		CopyComponent<RigidBody3DComponent>(dstRegistry, srcRegistry, enttMap);
		CopyComponent<BoxCollider3DComponent>(dstRegistry, srcRegistry, enttMap);
		CopyComponent<SphereCollider3DComponent>(dstRegistry, srcRegistry, enttMap);
		CopyComponent<CapsuleCollider3DComponent>(dstRegistry, srcRegistry, enttMap);
		CopyComponent<NativeScriptComponent>(dstRegistry, srcRegistry, enttMap);
		CopyComponent<LuaScriptComponent>(dstRegistry, srcRegistry, enttMap);
		CopyComponent<CameraComponent>(dstRegistry, srcRegistry, enttMap);
		CopyComponent<SkyboxComponent>(dstRegistry, srcRegistry, enttMap);
		CopyComponent<AudioComponent>(dstRegistry, srcRegistry, enttMap);
		CopyComponent<TerrainComponent>(dstRegistry, srcRegistry, enttMap);
		CopyComponent<UIWidgetComponent>(dstRegistry, srcRegistry, enttMap);

		// Manually copy RelationshipComponent to remap entities
		auto relView = srcRegistry.view<RelationshipComponent>();
		for (auto e : relView) {
			entt::entity dstEnttID = enttMap.at(e);
			auto& srcRel = srcRegistry.get<RelationshipComponent>(e);
			auto& dstRel = dstRegistry.emplace_or_replace<RelationshipComponent>(dstEnttID);
			
			if (srcRel.Parent != entt::null && enttMap.find(srcRel.Parent) != enttMap.end()) {
				dstRel.Parent = enttMap.at(srcRel.Parent);
			}
			for (auto child : srcRel.Children) {
				if (enttMap.find(child) != enttMap.end()) {
					dstRel.Children.push_back(enttMap.at(child));
				}
			}
		}

		// Reset runtime physics bodies in the new scene
		auto rbView = dstRegistry.view<RigidBody3DComponent>();
		for (auto e : rbView) {
			auto& rb = dstRegistry.get<RigidBody3DComponent>(e);
			rb.RuntimeBody = b3_nullBodyId;
		}
		auto boxView = dstRegistry.view<BoxCollider3DComponent>();
		for (auto e : boxView) {
			auto& box = dstRegistry.get<BoxCollider3DComponent>(e);
			box.RuntimeBody = b3_nullBodyId;
		}
		auto sphereView = dstRegistry.view<SphereCollider3DComponent>();
		for (auto e : sphereView) {
			auto& sphere = dstRegistry.get<SphereCollider3DComponent>(e);
			sphere.RuntimeBody = b3_nullBodyId;
		}
		auto capsuleView = dstRegistry.view<CapsuleCollider3DComponent>();
		for (auto e : capsuleView) {
			auto& cap = dstRegistry.get<CapsuleCollider3DComponent>(e);
			cap.RuntimeBody = b3_nullBodyId;
		}
		auto terrainView = dstRegistry.view<TerrainComponent>();
		for (auto e : terrainView) {
			auto& terrain = dstRegistry.get<TerrainComponent>(e);
			terrain.RuntimeBody = b3_nullBodyId;
			terrain.RuntimeHeightField = nullptr;
		}
		auto audioView = dstRegistry.view<AudioComponent>();
		for (auto e : audioView) {
			auto& audio = dstRegistry.get<AudioComponent>(e);
			audio.WasPlaying = false;
			audio.CurrentTrackIndex = -1;
		}
		auto particleView = dstRegistry.view<ParticleEmitterComponent>();
		for (auto e : particleView) {
			auto& pe = dstRegistry.get<ParticleEmitterComponent>(e);
			pe.Particles.clear();
			pe.EmitAccumulator = 0.0f;
			pe.PendingBurst = 0;
		}

		return newScene;
	}

	Entity Scene::CreateEntity(const std::string& name) {
		Entity entity = { m_Registry.create(), this };
		entity.AddComponent<TransformComponent>();
		entity.AddComponent<RelationshipComponent>();
		auto& tag = entity.AddComponent<TagComponent>();
		tag.Tag = name.empty() ? "Entity" : name;
		return entity;
	}

	void Scene::DestroyEntity(Entity entity) {
		// Clean up relationships
		if (m_Registry.any_of<RelationshipComponent>((entt::entity)entity)) {
			auto& rc = m_Registry.get<RelationshipComponent>((entt::entity)entity);
			// Copy children array since destroying children will modify it
			auto children = rc.Children;
			for (auto child : children) {
				DestroyEntity(Entity{ child, this });
			}

			// Remove from parent
			if (rc.Parent != entt::null) {
				auto& parentRc = m_Registry.get<RelationshipComponent>(rc.Parent);
				parentRc.Children.erase(std::remove(parentRc.Children.begin(), parentRc.Children.end(), (entt::entity)entity), parentRc.Children.end());
			}
		}

		// Clean up script instance if present
		if (m_Registry.any_of<NativeScriptComponent>((entt::entity)entity)) {
			auto& nsc = m_Registry.get<NativeScriptComponent>((entt::entity)entity);
			if (nsc.Instance) {
				nsc.Instance->OnDestroy();
				delete nsc.Instance;
				nsc.Instance = nullptr;
			}
		}
		if (m_Registry.any_of<LuaScriptComponent>((entt::entity)entity)) {
			LuaScriptEngine::DestroyEntity(entity);
		}

		// Clean up physics body
		b3BodyId destroyedBody = b3_nullBodyId;
		if (m_Registry.any_of<RigidBody3DComponent>((entt::entity)entity)) {
			auto& rb = m_Registry.get<RigidBody3DComponent>((entt::entity)entity);
			if (!B3_IS_NULL(rb.RuntimeBody)) {
				b3DestroyBody(rb.RuntimeBody);
				destroyedBody = rb.RuntimeBody;
			}
		}

        // Clean up terrain height field
        if (m_Registry.any_of<TerrainComponent>((entt::entity)entity)) {
            auto& terrain = m_Registry.get<TerrainComponent>((entt::entity)entity);
            if (terrain.RuntimeHeightField) {
                b3DestroyHeightField(terrain.RuntimeHeightField);
                terrain.RuntimeHeightField = nullptr;
            }
            if (!B3_IS_NULL(terrain.RuntimeBody) && !B3_ID_EQUALS(terrain.RuntimeBody, destroyedBody)) {
                b3DestroyBody(terrain.RuntimeBody);
                terrain.RuntimeBody = b3_nullBodyId;
            }
        }

		auto destroyUniqueBody = [&](b3BodyId bodyId) {
			if (!B3_IS_NULL(bodyId) && !B3_ID_EQUALS(bodyId, destroyedBody)) {
				b3DestroyBody(bodyId);
				if (B3_IS_NULL(destroyedBody)) destroyedBody = bodyId;
			}
		};

		if (m_Registry.any_of<BoxCollider3DComponent>((entt::entity)entity)) {
			auto& bc = m_Registry.get<BoxCollider3DComponent>((entt::entity)entity);
			destroyUniqueBody(bc.RuntimeBody);
			bc.RuntimeBody = b3_nullBodyId;
		}
		if (m_Registry.any_of<SphereCollider3DComponent>((entt::entity)entity)) {
			auto& sc = m_Registry.get<SphereCollider3DComponent>((entt::entity)entity);
			destroyUniqueBody(sc.RuntimeBody);
			sc.RuntimeBody = b3_nullBodyId;
		}
		if (m_Registry.any_of<CapsuleCollider3DComponent>((entt::entity)entity)) {
			auto& cc = m_Registry.get<CapsuleCollider3DComponent>((entt::entity)entity);
			destroyUniqueBody(cc.RuntimeBody);
			cc.RuntimeBody = b3_nullBodyId;
		}

		m_Registry.destroy(entity);
	}

	Entity Scene::DuplicateEntity(Entity entity) {
		std::string name = entity.GetComponent<TagComponent>().Tag;
		Entity newEntity = CreateEntity(name + " (Copy)");

		CopyComponentIfExists<TransformComponent>(newEntity, entity);
		CopyComponentIfExists<SpriteRendererComponent>(newEntity, entity);
		CopyComponentIfExists<MeshComponent>(newEntity, entity);
		CopyComponentIfExists<LightComponent>(newEntity, entity);
		CopyComponentIfExists<EnvironmentComponent>(newEntity, entity);
		CopyComponentIfExists<ParticleEmitterComponent>(newEntity, entity);
		CopyComponentIfExists<RigidBody3DComponent>(newEntity, entity);
		CopyComponentIfExists<BoxCollider3DComponent>(newEntity, entity);
		CopyComponentIfExists<SphereCollider3DComponent>(newEntity, entity);
		CopyComponentIfExists<CapsuleCollider3DComponent>(newEntity, entity);
		CopyComponentIfExists<NativeScriptComponent>(newEntity, entity);
		CopyComponentIfExists<LuaScriptComponent>(newEntity, entity);
		CopyComponentIfExists<SkyboxComponent>(newEntity, entity);
		CopyComponentIfExists<CameraComponent>(newEntity, entity);
		CopyComponentIfExists<AudioComponent>(newEntity, entity);
		CopyComponentIfExists<TerrainComponent>(newEntity, entity);
		CopyComponentIfExists<UIWidgetComponent>(newEntity, entity);

		// Duplicate relationship (children recursively)
		if (entity.HasComponent<RelationshipComponent>()) {
			auto& srcRc = entity.GetComponent<RelationshipComponent>();
			auto& dstRc = newEntity.GetComponent<RelationshipComponent>();
			// We do NOT copy the parent! The duplicated entity is spawned at the root level by default.
			for (auto child : srcRc.Children) {
				Entity newChild = DuplicateEntity(Entity{ child, this });
				
				// Re-link parent-child for the duplicate
				auto& childRc = newChild.GetComponent<RelationshipComponent>();
				childRc.Parent = (entt::entity)newEntity;
				dstRc.Children.push_back((entt::entity)newChild);
			}
		}

		// Reset runtime physics bodies in the new entity so they are regenerated
		if (newEntity.HasComponent<RigidBody3DComponent>())
			newEntity.GetComponent<RigidBody3DComponent>().RuntimeBody = b3_nullBodyId;
		if (newEntity.HasComponent<BoxCollider3DComponent>())
			newEntity.GetComponent<BoxCollider3DComponent>().RuntimeBody = b3_nullBodyId;
		if (newEntity.HasComponent<SphereCollider3DComponent>())
			newEntity.GetComponent<SphereCollider3DComponent>().RuntimeBody = b3_nullBodyId;
		if (newEntity.HasComponent<CapsuleCollider3DComponent>())
			newEntity.GetComponent<CapsuleCollider3DComponent>().RuntimeBody = b3_nullBodyId;
		if (newEntity.HasComponent<TerrainComponent>()) {
			auto& tc = newEntity.GetComponent<TerrainComponent>();
			tc.RuntimeBody = b3_nullBodyId;
			tc.RuntimeHeightField = nullptr;
		}
		if (newEntity.HasComponent<ParticleEmitterComponent>()) {
			auto& pe = newEntity.GetComponent<ParticleEmitterComponent>();
			pe.Particles.clear();
			pe.EmitAccumulator = 0.0f;
			pe.PendingBurst = 0;
		}

		return newEntity;
	}

	Entity Scene::FindEntityByName(const std::string& name) {

		auto view = m_Registry.view<TagComponent>();
		for (auto entity : view) {
			const auto& tc = view.get<TagComponent>(entity);
			if (tc.Tag == name)
				return Entity{ entity, this };
		}
		return {};
	}

	Entity Scene::InstantiatePrefab(const std::string& filepath, float x, float y, float z, bool overridePosition) {
		SceneSerializer serializer(this);
		return serializer.InstantiatePrefab(filepath, x, y, z, overridePosition);
	}

	void Scene::RequestLoadScene(const std::string& filepath) {
		m_PendingSceneLoad = filepath;
	}

	std::string Scene::ConsumePendingSceneLoad() {
		std::string out = std::move(m_PendingSceneLoad);
		m_PendingSceneLoad.clear();
		return out;
	}

	void Scene::OnUpdateEditor(float deltaTime) {
		UpdateParticles(deltaTime);

        // Dummy use to force template instantiation for HeronEditor to link against
        if (false) {
            auto view = m_Registry.view<TerrainComponent>();
            (void)view;
        }
	}

	void Scene::OnUpdateRuntime(float deltaTime) {
		// === Script Update ===
		{
			std::vector<entt::entity> scriptEntities;
			auto scriptView = m_Registry.view<NativeScriptComponent>();
			for (auto e : scriptView) scriptEntities.push_back(e);

			for (auto e : scriptEntities) {
				if (!m_Registry.valid(e) || !m_Registry.all_of<NativeScriptComponent>(e)) continue;
				auto& nsc = m_Registry.get<NativeScriptComponent>(e);

				if (!nsc.Instance && !nsc.ScriptName.empty()) {
					HRN_CORE_INFO("Instantiating script: {0}", nsc.ScriptName);
					nsc.Instance = ScriptRegistry::Create(nsc.ScriptName);
					if (nsc.Instance) {
						nsc.Instance->m_Entity = Entity{ e, this };
						nsc.Instance->OnCreate();
					}
				}

				if (m_Registry.valid(e) && m_Registry.all_of<NativeScriptComponent>(e)) {
					auto& updatedNsc = m_Registry.get<NativeScriptComponent>(e);
					if (updatedNsc.Instance) {
						updatedNsc.Instance->OnUpdate(deltaTime);
					}
				}
			}
		}

		// === Lua Script Update ===
		{
			std::vector<entt::entity> luaEntities;
			auto luaView = m_Registry.view<LuaScriptComponent>();
			for (auto e : luaView) luaEntities.push_back(e);

			for (auto e : luaEntities) {
				if (!m_Registry.valid(e) || !m_Registry.all_of<LuaScriptComponent>(e)) continue;
				LuaScriptEngine::UpdateEntity(Entity{ e, this }, deltaTime);
			}
		}

		// === Physics Step ===
		if (deltaTime > 0.0f) {
			auto makeBodyDef = [](b3BodyType type, const TransformComponent& transform, const RigidBody3DComponent* rbComp, bool fixedRot) {
				b3BodyDef bodyDef = b3DefaultBodyDef();
				bodyDef.type = type;
				bodyDef.position = { transform.Translation[0], transform.Translation[1], transform.Translation[2] };
				b3Quat rot = b3MakeQuatFromAxisAngle({1, 0, 0}, transform.Rotation[0]);
				rot = b3MulQuat(rot, b3MakeQuatFromAxisAngle({0, 1, 0}, transform.Rotation[1]));
				rot = b3MulQuat(rot, b3MakeQuatFromAxisAngle({0, 0, 1}, transform.Rotation[2]));
				bodyDef.rotation = rot;
				if (rbComp) {
					bodyDef.linearDamping = rbComp->LinearDamping;
					bodyDef.angularDamping = rbComp->AngularDamping;
					bodyDef.gravityScale = rbComp->GravityScale;
				}
				if (fixedRot) {
					bodyDef.motionLocks.angularX = true;
					bodyDef.motionLocks.angularY = true;
					bodyDef.motionLocks.angularZ = true;
				}
				return bodyDef;
			};

			auto setBodyUserData = [](b3BodyId bodyId, entt::entity e) {
				b3Body_SetUserData(bodyId, (void*)(uintptr_t)((uint32_t)e + 1));
			};

			auto makeShapeDef = [](bool isTrigger, float friction, float restitution) {
				b3ShapeDef shapeDef = b3DefaultShapeDef();
				shapeDef.density = 1.0f;
				shapeDef.isSensor = isTrigger;
				shapeDef.enableSensorEvents = true;
				shapeDef.enableContactEvents = !isTrigger;
				shapeDef.baseMaterial.friction = friction;
				shapeDef.baseMaterial.restitution = restitution;
				return shapeDef;
			};

			auto attachCollidersToBody = [&](entt::entity e, b3BodyId bodyId, const TransformComponent& transform) {
				if (m_Registry.all_of<BoxCollider3DComponent>(e)) {
					auto& box = m_Registry.get<BoxCollider3DComponent>(e);
					b3ShapeDef shapeDef = makeShapeDef(box.IsTrigger, box.Friction, box.Restitution);
					b3BoxHull boxHull = b3MakeBoxHull(
						std::max(0.001f, std::abs(box.HalfSize[0] * transform.Scale[0])),
						std::max(0.001f, std::abs(box.HalfSize[1] * transform.Scale[1])),
						std::max(0.001f, std::abs(box.HalfSize[2] * transform.Scale[2]))
					);
					b3CreateHullShape(bodyId, &shapeDef, &boxHull.base);
					box.RuntimeBody = bodyId;
				}
				if (m_Registry.all_of<SphereCollider3DComponent>(e)) {
					auto& sc = m_Registry.get<SphereCollider3DComponent>(e);
					b3ShapeDef shapeDef = makeShapeDef(sc.IsTrigger, sc.Friction, sc.Restitution);
					float maxScale = std::max({ std::abs(transform.Scale[0]), std::abs(transform.Scale[1]), std::abs(transform.Scale[2]) });
					b3Sphere sphere{};
					sphere.center = { 0.0f, 0.0f, 0.0f };
					sphere.radius = std::max(0.001f, sc.Radius * maxScale);
					b3CreateSphereShape(bodyId, &shapeDef, &sphere);
					sc.RuntimeBody = bodyId;
				}
				if (m_Registry.all_of<CapsuleCollider3DComponent>(e)) {
					auto& cc = m_Registry.get<CapsuleCollider3DComponent>(e);
					b3ShapeDef shapeDef = makeShapeDef(cc.IsTrigger, cc.Friction, cc.Restitution);
					float radialScale = std::max(std::abs(transform.Scale[0]), std::abs(transform.Scale[2]));
					float radius = std::max(0.001f, cc.Radius * radialScale);
					float halfHeight = std::max(0.001f, (cc.Height * 0.5f) * std::abs(transform.Scale[1]) - radius);
					b3Capsule capsule{};
					capsule.center1 = { 0.0f, -halfHeight, 0.0f };
					capsule.center2 = { 0.0f,  halfHeight, 0.0f };
					capsule.radius = radius;
					b3CreateCapsuleShape(bodyId, &shapeDef, &capsule);
					cc.RuntimeBody = bodyId;
				}
			};

			// Instantiate bodies if not created
			auto view = m_Registry.view<RigidBody3DComponent, TransformComponent>();
			for (auto e : view) {
				auto [rb, transform] = view.get<RigidBody3DComponent, TransformComponent>(e);

				if (B3_IS_NULL(rb.RuntimeBody)) {
					b3BodyDef bodyDef = makeBodyDef(rb.Type, transform, &rb, rb.FixedRotation);
					rb.RuntimeBody = b3CreateBody(m_PhysicsWorld, &bodyDef);
					setBodyUserData(rb.RuntimeBody, e);
					HRN_CORE_INFO("Physics Step: Created Body ID (index1={0}, world0={1}, gen={2})", rb.RuntimeBody.index1, rb.RuntimeBody.world0, rb.RuntimeBody.generation);

					// Initialize previous transform tracking
					rb.PreviousTranslation[0] = transform.Translation[0];
					rb.PreviousTranslation[1] = transform.Translation[1];
					rb.PreviousTranslation[2] = transform.Translation[2];
					rb.PreviousRotation[0] = transform.Rotation[0];
					rb.PreviousRotation[1] = transform.Rotation[1];
					rb.PreviousRotation[2] = transform.Rotation[2];

					attachCollidersToBody(e, rb.RuntimeBody, transform);
				} else {
					// Body already exists - check if script or gizmo modified the ECS transform
					bool positionChanged = false;
					b3Vec3 desiredVel = b3Body_GetLinearVelocity(rb.RuntimeBody);

					if (transform.Translation[0] != rb.PreviousTranslation[0]) {
					    desiredVel.x = (transform.Translation[0] - rb.PreviousTranslation[0]) / deltaTime;
					    positionChanged = true;
					}
					if (transform.Translation[1] != rb.PreviousTranslation[1]) {
					    desiredVel.y = (transform.Translation[1] - rb.PreviousTranslation[1]) / deltaTime;
					    positionChanged = true;
					}
					if (transform.Translation[2] != rb.PreviousTranslation[2]) {
					    desiredVel.z = (transform.Translation[2] - rb.PreviousTranslation[2]) / deltaTime;
					    positionChanged = true;
					}

					bool rotationChanged = false;
					if (transform.Rotation[0] != rb.PreviousRotation[0] ||
					    transform.Rotation[1] != rb.PreviousRotation[1] ||
					    transform.Rotation[2] != rb.PreviousRotation[2]) {
					    rotationChanged = true;
					}

					if (positionChanged) {
					    b3Body_SetLinearVelocity(rb.RuntimeBody, desiredVel);
					    b3Body_SetAwake(rb.RuntimeBody, true);
					}
					
					if (rotationChanged && !rb.FixedRotation) {
					    b3Quat rot = b3MakeQuatFromAxisAngle({1, 0, 0}, transform.Rotation[0]);
					    rot = b3MulQuat(rot, b3MakeQuatFromAxisAngle({0, 1, 0}, transform.Rotation[1]));
					    rot = b3MulQuat(rot, b3MakeQuatFromAxisAngle({0, 0, 1}, transform.Rotation[2]));
					    
					    b3Pos pos = b3Body_GetPosition(rb.RuntimeBody);
					    b3Body_SetTransform(rb.RuntimeBody, pos, rot);
					    b3Body_SetAwake(rb.RuntimeBody, true);
					}
				}
			}

			// Instantiate bodies for standalone colliders (static bodies)
			auto ensureStaticColliderEntity = [&](entt::entity e, const TransformComponent& transform) {
				b3BodyId existingBody = b3_nullBodyId;
				if (m_Registry.all_of<BoxCollider3DComponent>(e)) {
					auto& bc = m_Registry.get<BoxCollider3DComponent>(e);
					if (!B3_IS_NULL(bc.RuntimeBody)) existingBody = bc.RuntimeBody;
				}
				if (B3_IS_NULL(existingBody) && m_Registry.all_of<SphereCollider3DComponent>(e)) {
					auto& sc = m_Registry.get<SphereCollider3DComponent>(e);
					if (!B3_IS_NULL(sc.RuntimeBody)) existingBody = sc.RuntimeBody;
				}
				if (B3_IS_NULL(existingBody) && m_Registry.all_of<CapsuleCollider3DComponent>(e)) {
					auto& cc = m_Registry.get<CapsuleCollider3DComponent>(e);
					if (!B3_IS_NULL(cc.RuntimeBody)) existingBody = cc.RuntimeBody;
				}
				if (B3_IS_NULL(existingBody)) {
					b3BodyDef bodyDef = makeBodyDef(b3_staticBody, transform, nullptr, false);
					b3BodyId staticBody = b3CreateBody(m_PhysicsWorld, &bodyDef);
					setBodyUserData(staticBody, e);
					attachCollidersToBody(e, staticBody, transform);
				}
			};

			auto viewBox = m_Registry.view<BoxCollider3DComponent, TransformComponent>(entt::exclude<RigidBody3DComponent>);
			for (auto e : viewBox) {
				auto [box, transform] = viewBox.get<BoxCollider3DComponent, TransformComponent>(e);
				if (B3_IS_NULL(box.RuntimeBody)) ensureStaticColliderEntity(e, transform);
			}
			auto viewSphere = m_Registry.view<SphereCollider3DComponent, TransformComponent>(entt::exclude<RigidBody3DComponent>);
			for (auto e : viewSphere) {
				auto [sphere, transform] = viewSphere.get<SphereCollider3DComponent, TransformComponent>(e);
				if (B3_IS_NULL(sphere.RuntimeBody)) ensureStaticColliderEntity(e, transform);
			}
			auto viewCapsule = m_Registry.view<CapsuleCollider3DComponent, TransformComponent>(entt::exclude<RigidBody3DComponent>);
			for (auto e : viewCapsule) {
				auto [cap, transform] = viewCapsule.get<CapsuleCollider3DComponent, TransformComponent>(e);
				if (B3_IS_NULL(cap.RuntimeBody)) ensureStaticColliderEntity(e, transform);
			}

			// Instantiate bodies for standalone Terrains (static bodies)
			auto viewTerrain = m_Registry.view<TerrainComponent, TransformComponent>();
			for (auto e : viewTerrain) {
				auto [terrain, transform] = viewTerrain.get<TerrainComponent, TransformComponent>(e);
				TerrainGenerator::EnsureHeightData(terrain);

				b3BodyId bodyToAttach = b3_nullBodyId;
				if (m_Registry.all_of<RigidBody3DComponent>(e)) {
					bodyToAttach = m_Registry.get<RigidBody3DComponent>(e).RuntimeBody;
				}

				if (B3_IS_NULL(bodyToAttach)) {
					if (B3_IS_NULL(terrain.RuntimeBody)) {
						b3BodyDef bodyDef = makeBodyDef(b3_staticBody, transform, nullptr, false);
						terrain.RuntimeBody = b3CreateBody(m_PhysicsWorld, &bodyDef);
						setBodyUserData(terrain.RuntimeBody, e);
					}
					bodyToAttach = terrain.RuntimeBody;
				}

				if (!terrain.RuntimeHeightField && !terrain.RuntimeHeightData.empty()) {
					float minH = 0.0f;
					float maxH = terrain.HeightScale;
					for (float h : terrain.RuntimeHeightData) {
						if (h < minH) minH = h;
						if (h > maxH) maxH = h;
					}
					if (maxH <= minH) maxH = minH + 1.0f;

					b3HeightFieldDef hfDef = { 0 };
					hfDef.heights = terrain.RuntimeHeightData.data();
					hfDef.countX = terrain.HeightmapWidth;
					hfDef.countZ = terrain.HeightmapHeight;
					hfDef.globalMinimumHeight = minH;
					hfDef.globalMaximumHeight = maxH;
					hfDef.scale = { terrain.Size / (float)(terrain.HeightmapWidth - 1),
									1.0f,
									terrain.Size / (float)(terrain.HeightmapHeight - 1) };

					terrain.RuntimeHeightField = b3CreateHeightField(&hfDef);

					b3ShapeDef shapeDef = b3DefaultShapeDef();
					shapeDef.density = 0.0f; // Static terrain
					shapeDef.enableSensorEvents = false;
					shapeDef.enableContactEvents = true;
					b3CreateHeightFieldShape(bodyToAttach, &shapeDef, terrain.RuntimeHeightField);
				}
			}

			// Step Simulation
			int subStepCount = 4;
			b3World_Step(m_PhysicsWorld, deltaTime, subStepCount);

			// Retrieve transforms from Physics engine
			for (auto e : view) {
				auto [rb, transform] = view.get<RigidBody3DComponent, TransformComponent>(e);
				if (!B3_IS_NULL(rb.RuntimeBody) && rb.Type == b3_dynamicBody) {
					b3Vec3 pos = b3Body_GetPosition(rb.RuntimeBody);
					transform.Translation[0] = pos.x;
					transform.Translation[1] = pos.y;
					transform.Translation[2] = pos.z;

					if (!rb.FixedRotation) {
						b3Quat rot = b3Body_GetRotation(rb.RuntimeBody);
						// Convert quaternion (v.x, v.y, v.z, s) to Euler angles (roll, pitch, yaw)
						float qx = rot.v.x, qy = rot.v.y, qz = rot.v.z, qw = rot.s;

						float sinr_cosp = 2.0f * (qw * qx + qy * qz);
						float cosr_cosp = 1.0f - 2.0f * (qx * qx + qy * qy);
						transform.Rotation[0] = atan2f(sinr_cosp, cosr_cosp);

						float sinp = 2.0f * (qw * qy - qz * qx);
						transform.Rotation[1] = (fabsf(sinp) >= 1.0f) ? copysignf(3.14159265f / 2.0f, sinp) : asinf(sinp);

						float siny_cosp = 2.0f * (qw * qz + qx * qy);
						float cosy_cosp = 1.0f - 2.0f * (qy * qy + qz * qz);
						transform.Rotation[2] = atan2f(siny_cosp, cosy_cosp);
					}

					// Store these values so we can detect script/gizmo modifications next frame
					rb.PreviousTranslation[0] = transform.Translation[0];
					rb.PreviousTranslation[1] = transform.Translation[1];
					rb.PreviousTranslation[2] = transform.Translation[2];
					rb.PreviousRotation[0] = transform.Rotation[0];
					rb.PreviousRotation[1] = transform.Rotation[1];
					rb.PreviousRotation[2] = transform.Rotation[2];
				}
			}

			// Dispatch Contact & Trigger Events
			auto dispatchPair = [&](b3ShapeId sA, b3ShapeId sB, const char* cbName) {
				if (!b3Shape_IsValid(sA) || !b3Shape_IsValid(sB)) return;
				Entity entA = FindEntityByBody(b3Shape_GetBody(sA));
				Entity entB = FindEntityByBody(b3Shape_GetBody(sB));
				if (!entA || !entB || entA == entB) return;
				DispatchPhysicsCallback(entA, cbName, entB);
				if (m_Registry.valid((entt::entity)entA) && m_Registry.valid((entt::entity)entB)) {
					DispatchPhysicsCallback(entB, cbName, entA);
				}
			};

			b3ContactEvents contactEvents = b3World_GetContactEvents(m_PhysicsWorld);
			for (int i = 0; i < contactEvents.beginCount; ++i) {
				dispatchPair(contactEvents.beginEvents[i].shapeIdA, contactEvents.beginEvents[i].shapeIdB, "OnCollisionEnter");
			}
			for (int i = 0; i < contactEvents.endCount; ++i) {
				dispatchPair(contactEvents.endEvents[i].shapeIdA, contactEvents.endEvents[i].shapeIdB, "OnCollisionExit");
			}

			b3SensorEvents sensorEvents = b3World_GetSensorEvents(m_PhysicsWorld);
			for (int i = 0; i < sensorEvents.beginCount; ++i) {
				dispatchPair(sensorEvents.beginEvents[i].sensorShapeId, sensorEvents.beginEvents[i].visitorShapeId, "OnTriggerEnter");
			}
			for (int i = 0; i < sensorEvents.endCount; ++i) {
				dispatchPair(sensorEvents.endEvents[i].sensorShapeId, sensorEvents.endEvents[i].visitorShapeId, "OnTriggerExit");
			}
		}

		// === Audio Update ===
		{
			// Update 3D audio listener from primary camera
			auto camView = m_Registry.view<TransformComponent, CameraComponent>();
			for (auto ce : camView) {
				auto [camTr, camComp] = camView.get<TransformComponent, CameraComponent>(ce);
				if (camComp.Primary) {
					Entity camEnt{ ce, this };
					glm::mat4 world = camEnt.GetWorldTransform();
					glm::vec3 pos = glm::vec3(world[3]);
					glm::vec3 fwd = glm::normalize(-glm::vec3(world[2]));
					glm::vec3 up  = glm::normalize(glm::vec3(world[1]));
					AudioSystem::SetListenerTransform(pos.x, pos.y, pos.z, fwd.x, fwd.y, fwd.z, up.x, up.y, up.z);
					break;
				}
			}

			static std::mt19937 s_Rng(std::random_device{}());

			auto audioView = m_Registry.view<AudioComponent>();
			for (auto e : audioView) {
				auto& ac = audioView.get<AudioComponent>(e);
				uint32_t entityId = (uint32_t)(entt::entity)e;

				if (m_Registry.all_of<TransformComponent>(e)) {
					Entity ent{ e, this };
					glm::mat4 world = ent.GetWorldTransform();
					AudioSystem::SetSoundPosition(entityId, world[3][0], world[3][1], world[3][2]);
				}
				AudioSystem::SetVolume(entityId, ac.Volume);
				AudioSystem::SetPitch(entityId, ac.Pitch);
				AudioSystem::SetSpatialization(entityId, ac.Spatial3D, ac.MinDistance, ac.MaxDistance);

				if (ac.AudioPaths.empty()) continue;

				if (ac.Play) {
					// First frame: start playing
					if (!ac.WasPlaying) {
						ac.CurrentTrackIndex = 0;
						if (ac.Shuffle) {
							std::uniform_int_distribution<int> dist(0, (int)ac.AudioPaths.size() - 1);
							ac.CurrentTrackIndex = dist(s_Rng);
						}
						AudioSystem::PlayTrack(entityId, ac.AudioPaths[ac.CurrentTrackIndex],
						                       ac.Volume, ac.Pitch, ac.Spatial3D, ac.MinDistance, ac.MaxDistance);
						ac.WasPlaying = true;
					}
					// Track finished — advance to next
					else if (AudioSystem::IsTrackFinished(entityId)) {
						if (!ac.Loop && !ac.Shuffle) {
							// Sequential end: stop after last track
							if (ac.CurrentTrackIndex + 1 >= (int)ac.AudioPaths.size()) {
								ac.Play = false;
								ac.WasPlaying = false;
								continue;
							}
						}

						if (ac.Shuffle) {
							std::uniform_int_distribution<int> dist(0, (int)ac.AudioPaths.size() - 1);
							ac.CurrentTrackIndex = dist(s_Rng);
						} else {
							ac.CurrentTrackIndex = (ac.CurrentTrackIndex + 1) % (int)ac.AudioPaths.size();
						}
						AudioSystem::PlayTrack(entityId, ac.AudioPaths[ac.CurrentTrackIndex],
						                       ac.Volume, ac.Pitch, ac.Spatial3D, ac.MinDistance, ac.MaxDistance);
					}
				} else {
					// Play was turned off
					if (ac.WasPlaying) {
						AudioSystem::StopTrack(entityId);
						ac.WasPlaying = false;
						ac.CurrentTrackIndex = -1;
					}
				}
			}
		}

		// === UI Widget Submission ===
		{
			auto uiView = m_Registry.view<UIWidgetComponent>();
			for (auto e : uiView) {
				const auto& w = uiView.get<UIWidgetComponent>(e);
				if (!w.Visible) continue;
				if (w.Type == UIWidgetType::Panel) {
					UISystem::Panel(w.Position[0], w.Position[1], w.Size[0], w.Size[1],
					               w.Color[0], w.Color[1], w.Color[2], w.Color[3]);
				} else if (w.Type == UIWidgetType::ProgressBar) {
					UISystem::ProgressBar(w.Position[0], w.Position[1], w.Size[0], w.Size[1],
					                     w.Value, w.Color[0], w.Color[1], w.Color[2], w.Color[3]);
				} else if (w.Type == UIWidgetType::Crosshair) {
					UISystem::Crosshair(w.Size[0] * 0.1f, 2.0f,
					                   w.Color[0], w.Color[1], w.Color[2], w.Color[3]);
				} else {
					UISystem::Text(w.Text, w.Position[0], w.Position[1], w.FontSize,
					              w.Color[0], w.Color[1], w.Color[2], w.Color[3]);
				}
			}
		}

		// === Particle Simulation ===
		UpdateParticles(deltaTime);
	}

	void Scene::UpdateParticles(float deltaTime) {
		if (deltaTime <= 0.0f) return;
		static std::mt19937 s_ParticleRng(std::random_device{}());
		std::uniform_real_distribution<float> dist(-1.0f, 1.0f);

		auto view = m_Registry.view<TransformComponent, ParticleEmitterComponent>();
		for (auto e : view) {
			auto& pe = view.get<ParticleEmitterComponent>(e);

			for (size_t i = 0; i < pe.Particles.size(); ) {
				Particle& p = pe.Particles[i];
				p.LifeRemaining -= deltaTime;
				if (p.LifeRemaining <= 0.0f) {
					pe.Particles[i] = pe.Particles.back();
					pe.Particles.pop_back();
					continue;
				}
				p.Velocity[1] += pe.Gravity * deltaTime;
				p.Position[0] += p.Velocity[0] * deltaTime;
				p.Position[1] += p.Velocity[1] * deltaTime;
				p.Position[2] += p.Velocity[2] * deltaTime;
				++i;
			}

			int toSpawn = pe.PendingBurst;
			pe.PendingBurst = 0;
			if (pe.Playing && pe.EmitRate > 0.0f) {
				pe.EmitAccumulator += pe.EmitRate * deltaTime;
				int rateSpawn = (int)pe.EmitAccumulator;
				pe.EmitAccumulator -= (float)rateSpawn;
				toSpawn += rateSpawn;
				if (!pe.Loop && toSpawn > 0) {
					pe.Playing = false;
				}
			}

			if (toSpawn > 0 && (int)pe.Particles.size() < pe.MaxParticles) {
				Entity ent{ e, this };
				glm::mat4 world = ent.GetWorldTransform();
				glm::vec3 origin(world[3]);

				int canSpawn = std::min(toSpawn, pe.MaxParticles - (int)pe.Particles.size());
				for (int i = 0; i < canSpawn; ++i) {
					Particle p;
					p.Position[0] = origin.x;
					p.Position[1] = origin.y;
					p.Position[2] = origin.z;
					p.Velocity[0] = pe.Velocity[0] + dist(s_ParticleRng) * pe.VelocitySpread[0];
					p.Velocity[1] = pe.Velocity[1] + dist(s_ParticleRng) * pe.VelocitySpread[1];
					p.Velocity[2] = pe.Velocity[2] + dist(s_ParticleRng) * pe.VelocitySpread[2];
					p.Lifetime = std::max(0.05f, pe.Lifetime);
					p.LifeRemaining = p.Lifetime;
					pe.Particles.push_back(p);
				}
			}
		}
	}

	Entity Scene::FindEntityByBody(b3BodyId bodyId) {
		if (B3_IS_NULL(bodyId)) return {};
		void* ud = b3Body_GetUserData(bodyId);
		if (!ud) return {};
		uint32_t encoded = (uint32_t)(uintptr_t)ud;
		if (encoded == 0) return {};
		entt::entity entId = (entt::entity)(encoded - 1);
		if (!m_Registry.valid(entId)) return {};
		return Entity{ entId, this };
	}

	void Scene::DispatchPhysicsCallback(Entity entity, const char* callbackName, Entity other) {
		if (!entity || !other) return;
		if (entity.HasComponent<NativeScriptComponent>()) {
			auto& nsc = entity.GetComponent<NativeScriptComponent>();
			if (nsc.Instance) {
				if (strcmp(callbackName, "OnCollisionEnter") == 0) nsc.Instance->OnCollisionEnter(other);
				else if (strcmp(callbackName, "OnCollisionExit") == 0) nsc.Instance->OnCollisionExit(other);
				else if (strcmp(callbackName, "OnTriggerEnter") == 0) nsc.Instance->OnTriggerEnter(other);
				else if (strcmp(callbackName, "OnTriggerExit") == 0) nsc.Instance->OnTriggerExit(other);
			}
		}
		if (m_Registry.valid((entt::entity)entity) && entity.HasComponent<LuaScriptComponent>()) {
			LuaScriptEngine::DispatchCollisionEvent(entity, callbackName, other);
		}
	}

	RaycastHit Scene::Raycast(float ox, float oy, float oz, float dx, float dy, float dz, float maxDistance) const {
		RaycastHit hit;
		if (B3_IS_NULL(m_PhysicsWorld) || maxDistance <= 0.0f) return hit;

		float len = std::sqrt(dx * dx + dy * dy + dz * dz);
		if (len < 1e-6f) return hit;

		b3Pos origin = { ox, oy, oz };
		b3Vec3 trans = { (dx / len) * maxDistance, (dy / len) * maxDistance, (dz / len) * maxDistance };
		b3QueryFilter filter = b3DefaultQueryFilter();
		b3RayResult res = b3World_CastRayClosest(m_PhysicsWorld, origin, trans, filter);

		if (res.hit && b3Shape_IsValid(res.shapeId)) {
			hit.Hit = true;
			hit.Distance = res.fraction * maxDistance;
			hit.Point[0] = res.point.x;
			hit.Point[1] = res.point.y;
			hit.Point[2] = res.point.z;
			hit.Normal[0] = res.normal.x;
			hit.Normal[1] = res.normal.y;
			hit.Normal[2] = res.normal.z;

			Entity hitEnt = const_cast<Scene*>(this)->FindEntityByBody(b3Shape_GetBody(res.shapeId));
			if (hitEnt) {
				hit.HitEntity = (entt::entity)hitEnt;
				if (hitEnt.HasComponent<TagComponent>()) {
					hit.HitEntityName = hitEnt.GetComponent<TagComponent>().Tag;
				}
			}
		}
		return hit;
	}

}
