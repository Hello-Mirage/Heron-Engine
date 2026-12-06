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

    bool ExportGameToDirectory(const QString& exportDir, const QString& gameName);

private slots:
    void OnNewProject();
    void OnOpenProject();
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
