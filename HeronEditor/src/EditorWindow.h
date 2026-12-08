#pragma once

#include <QMainWindow>
#include <QDockWidget>
#include <QToolBar>
#include "SceneHierarchyPanel.h"
#include "PropertiesPanel.h"
#include "ViewportWidget.h"
#include "TerrainEditorPanel.h"
#include "ContentBrowserPanel.h"

class QTabBar;
class QLabel;
class QUndoStack;
class HeronBridgeServer;

class EditorWindow : public QMainWindow

{
    Q_OBJECT
    friend class HeronBridgeServer;

public:
    EditorWindow(QWidget *parent = nullptr);
    ~EditorWindow();

    void OpenProjectDirectory(const QString& projectDir, const QString& sceneOverride = QString());
    void OpenSceneFile(const QString& filepath);
    bool ExportGameToDirectory(const QString& exportDir, const QString& gameName);

private slots:
    void OnNewProject();
    void OnOpenProject();
    void OnOpenLauncher();
    void OnNewScene();
    void OnOpenScene();
    void OnSaveScene();
    void OnSaveSceneAs();
    void OnExportGame();

    void OnCompile();

    void OnToggleMoveGizmo();
    void OnToggleRotateGizmo();
    void OnToggleScaleGizmo();

private:
    void SetupDocking();
    void CreateHierarchyPanel();
    void CreatePropertiesPanel();
    void CreateTerrainEditorPanel();
    void CreateFileExplorerPanel();
    void CreateMenuBar();
    void CreateToolBar();
    void CreateStatusBar();
    void UpdateWindowTitle();
    void UpdatePlayStateUI(bool playing);

    void LoadGameDLL();
    void UnloadGameDLL();
    void PushTransformUndo(Heron::Entity entity,
                           const glm::vec3& oldPos, const glm::vec3& oldRot, const glm::vec3& oldScale,
                           const glm::vec3& newPos, const glm::vec3& newRot, const glm::vec3& newScale);
    void PushSceneMutationUndo(const QString& label, Heron::Ref<Heron::Scene> beforeSnapshot);
    void ApplySceneSnapshot(Heron::Ref<Heron::Scene> snapshot);

    ViewportWidget* m_Viewport;
    QTabBar* m_ViewTabBar;
    QLabel* m_StateBadge;
    QLabel* m_SelectionStatusLabel;
    SceneHierarchyPanel* m_HierarchyPanel;
    PropertiesPanel* m_PropertiesPanel;
    
    QDockWidget* m_TerrainEditorDock;
    QDockWidget* m_ContentBrowserDock;
    TerrainEditorPanel* m_TerrainEditorPanel;

    QToolBar* m_ToolBar;

    QAction* m_ActionPlay;
    QAction* m_ActionStop;
    QAction* m_ActionMove;
    QAction* m_ActionRotate;
    QAction* m_ActionScale;

    ContentBrowserPanel* m_ContentBrowser = nullptr;

    QString m_CurrentScenePath;
    void* m_GameDLLModule = nullptr;
    QUndoStack* m_UndoStack = nullptr;
    HeronBridgeServer* m_BridgeServer = nullptr;
};
