#pragma once

#include <QUndoCommand>
#include <glm/glm.hpp>
#include <functional>
#include <Heron/Scene/Scene.h>
#include <Heron/Scene/Entity.h>
#include <Heron/Scene/Components.h>

class TransformUndoCommand : public QUndoCommand
{
public:
    TransformUndoCommand(Heron::Scene* scene, entt::entity entityId,
                         const glm::vec3& oldPos, const glm::vec3& oldRot, const glm::vec3& oldScale,
                         const glm::vec3& newPos, const glm::vec3& newRot, const glm::vec3& newScale,
                         std::function<void()> onApplied)
        : QUndoCommand("Transform Entity")
        , m_Scene(scene)
        , m_EntityId(entityId)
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
        if (!m_Scene || !m_Scene->GetRegistry().valid(m_EntityId)) return;
        Heron::Entity ent{ m_EntityId, m_Scene };
        if (!ent.HasComponent<Heron::TransformComponent>()) return;

        auto& tc = ent.GetComponent<Heron::TransformComponent>();
        tc.Translation[0] = pos.x; tc.Translation[1] = pos.y; tc.Translation[2] = pos.z;
        tc.Rotation[0] = rot.x;    tc.Rotation[1] = rot.y;    tc.Rotation[2] = rot.z;
        tc.Scale[0] = scale.x;     tc.Scale[1] = scale.y;     tc.Scale[2] = scale.z;

        if (m_OnApplied) m_OnApplied();
    }

    Heron::Scene* m_Scene;
    entt::entity m_EntityId;
    glm::vec3 m_OldPos, m_OldRot, m_OldScale;
    glm::vec3 m_NewPos, m_NewRot, m_NewScale;
    std::function<void()> m_OnApplied;
    bool m_FirstRedo = true;
};
