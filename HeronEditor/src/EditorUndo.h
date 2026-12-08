#pragma once

#include <QUndoCommand>
#include <QString>
#include <glm/glm.hpp>
#include <functional>
#include <vector>
#include <string>
#include <utility>
#include <Heron/Scene/Scene.h>
#include <Heron/Scene/Entity.h>
#include <Heron/Scene/Components.h>
#include <Heron/Renderer/TerrainGenerator.h>

class TransformUndoCommand : public QUndoCommand
{
public:
    TransformUndoCommand(std::function<Heron::Scene*()> getScene, entt::entity entityId,
                         const std::string& entityTag,
                         const glm::vec3& oldPos, const glm::vec3& oldRot, const glm::vec3& oldScale,
                         const glm::vec3& newPos, const glm::vec3& newRot, const glm::vec3& newScale,
                         std::function<void()> onApplied)
        : QUndoCommand("Transform Entity")
        , m_GetScene(std::move(getScene))
        , m_EntityId(entityId)
        , m_EntityTag(entityTag)
        , m_OldPos(oldPos), m_OldRot(oldRot), m_OldScale(oldScale)
        , m_NewPos(newPos), m_NewRot(newRot), m_NewScale(newScale)
        , m_OnApplied(std::move(onApplied))
    {
    }

    void undo() override { Apply(m_OldPos, m_OldRot, m_OldScale); }
    void redo() override
    {
        if (m_FirstRedo) {
            m_FirstRedo = false;
            return;
        }
        Apply(m_NewPos, m_NewRot, m_NewScale);
    }

private:
    void Apply(const glm::vec3& pos, const glm::vec3& rot, const glm::vec3& scale)
    {
        Heron::Scene* scene = m_GetScene ? m_GetScene() : nullptr;
        if (!scene) return;
        Heron::Entity ent;
        if (scene->GetRegistry().valid(m_EntityId)) {
            Heron::Entity cand{ m_EntityId, scene };
            if (m_EntityTag.empty() || (cand.HasComponent<Heron::TagComponent>() && cand.GetComponent<Heron::TagComponent>().Tag == m_EntityTag)) {
                ent = cand;
            }
        }
        if (!ent && !m_EntityTag.empty()) {
            ent = scene->FindEntityByName(m_EntityTag);
        }
        if (!ent || !ent.HasComponent<Heron::TransformComponent>()) return;

        auto& tc = ent.GetComponent<Heron::TransformComponent>();
        tc.Translation[0] = pos.x; tc.Translation[1] = pos.y; tc.Translation[2] = pos.z;
        tc.Rotation[0] = rot.x;    tc.Rotation[1] = rot.y;    tc.Rotation[2] = rot.z;
        tc.Scale[0] = scale.x;     tc.Scale[1] = scale.y;     tc.Scale[2] = scale.z;

        if (m_OnApplied) m_OnApplied();
    }

    std::function<Heron::Scene*()> m_GetScene;
    entt::entity m_EntityId;
    std::string m_EntityTag;
    glm::vec3 m_OldPos, m_OldRot, m_OldScale;
    glm::vec3 m_NewPos, m_NewRot, m_NewScale;
    std::function<void()> m_OnApplied;
    bool m_FirstRedo = true;
};

class TerrainStrokeUndoCommand : public QUndoCommand
{
public:
    TerrainStrokeUndoCommand(std::function<Heron::Scene*()> getScene, entt::entity entityId,
                             const std::string& entityTag,
                             std::vector<float> oldHeights, std::vector<uint8_t> oldSplat, std::vector<Heron::GrassBlade> oldGrass,
                             std::vector<float> newHeights, std::vector<uint8_t> newSplat, std::vector<Heron::GrassBlade> newGrass,
                             std::function<void()> onApplied)
        : QUndoCommand("Terrain Edit")
        , m_GetScene(std::move(getScene))
        , m_EntityId(entityId)
        , m_EntityTag(entityTag)
        , m_OldHeights(std::move(oldHeights)), m_OldSplat(std::move(oldSplat)), m_OldGrass(std::move(oldGrass))
        , m_NewHeights(std::move(newHeights)), m_NewSplat(std::move(newSplat)), m_NewGrass(std::move(newGrass))
        , m_OnApplied(std::move(onApplied))
    {
    }

    void undo() override { Apply(m_OldHeights, m_OldSplat, m_OldGrass); }
    void redo() override
    {
        if (m_FirstRedo) {
            m_FirstRedo = false;
            return;
        }
        Apply(m_NewHeights, m_NewSplat, m_NewGrass);
    }

private:
    void Apply(const std::vector<float>& heights, const std::vector<uint8_t>& splat, const std::vector<Heron::GrassBlade>& grass)
    {
        Heron::Scene* scene = m_GetScene ? m_GetScene() : nullptr;
        if (!scene) return;
        Heron::Entity ent;
        if (scene->GetRegistry().valid(m_EntityId)) {
            Heron::Entity cand{ m_EntityId, scene };
            if (cand.HasComponent<Heron::TerrainComponent>()) ent = cand;
        }
        if (!ent && !m_EntityTag.empty()) {
            ent = scene->FindEntityByName(m_EntityTag);
        }
        if (!ent || !ent.HasComponent<Heron::TerrainComponent>()) return;

        auto& terrain = ent.GetComponent<Heron::TerrainComponent>();
        terrain.RuntimeHeightData = heights;
        terrain.SplatmapData = splat;
        terrain.GrassInstances = grass;
        terrain.SplatmapDirty = true;
        terrain.GrassDirty = true;
        Heron::TerrainGenerator::UpdateMesh(terrain);
        Heron::TerrainGenerator::BuildGrassMesh(terrain);

        if (m_OnApplied) m_OnApplied();
    }

    std::function<Heron::Scene*()> m_GetScene;
    entt::entity m_EntityId;
    std::string m_EntityTag;
    std::vector<float> m_OldHeights;
    std::vector<uint8_t> m_OldSplat;
    std::vector<Heron::GrassBlade> m_OldGrass;
    std::vector<float> m_NewHeights;
    std::vector<uint8_t> m_NewSplat;
    std::vector<Heron::GrassBlade> m_NewGrass;
    std::function<void()> m_OnApplied;
    bool m_FirstRedo = true;
};

class SceneSnapshotUndoCommand : public QUndoCommand
{
public:
    SceneSnapshotUndoCommand(const QString& label,
                             Heron::Ref<Heron::Scene> beforeScene,
                             Heron::Ref<Heron::Scene> afterScene,
                             std::function<void(Heron::Ref<Heron::Scene>)> applyScene)
        : QUndoCommand(label)
        , m_BeforeScene(std::move(beforeScene))
        , m_AfterScene(std::move(afterScene))
        , m_ApplyScene(std::move(applyScene))
    {
    }

    void undo() override
    {
        if (m_ApplyScene && m_BeforeScene) {
            m_ApplyScene(Heron::Scene::Copy(m_BeforeScene));
        }
    }

    void redo() override
    {
        if (m_FirstRedo) {
            m_FirstRedo = false;
            return;
        }
        if (m_ApplyScene && m_AfterScene) {
            m_ApplyScene(Heron::Scene::Copy(m_AfterScene));
        }
    }

private:
    Heron::Ref<Heron::Scene> m_BeforeScene;
    Heron::Ref<Heron::Scene> m_AfterScene;
    std::function<void(Heron::Ref<Heron::Scene>)> m_ApplyScene;
    bool m_FirstRedo = true;
};
