#pragma once

#include <QDockWidget>
#include <QTreeWidget>
#include <QLineEdit>
#include <QToolButton>
#include <Heron/Scene/Scene.h>
#include <Heron/Scene/Entity.h>

class SceneHierarchyPanel : public QDockWidget
{
    Q_OBJECT

public:
    SceneHierarchyPanel(QWidget* parent = nullptr);
    ~SceneHierarchyPanel() = default;

    void SetContext(Heron::Scene* scene);
    void SetSceneRef(const Heron::Ref<Heron::Scene>& sceneRef);
    Heron::Entity GetSelectedEntity() const { return m_SelectionContext; }

signals:
    void EntitySelected(Heron::Entity entity);
    void SceneMutationCommitted(const QString& label, Heron::Ref<Heron::Scene> beforeSnapshot);

private slots:
    void OnSelectionChanged();
    void ShowContextMenu(const QPoint& pos);
    void ApplyFilter(const QString& text);

public slots:
    void UpdateHierarchy();
    void SelectEntity(Heron::Entity entity);

private:
    QTreeWidget* m_TreeWidget;
    QLineEdit* m_SearchEdit;
    QToolButton* m_AddBtn;
    Heron::Ref<Heron::Scene> m_SceneRef;
    Heron::Scene* m_Context = nullptr;
    Heron::Entity m_SelectionContext;
};
