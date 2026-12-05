#pragma once

#include <QMainWindow>
#include <QDockWidget>
#include <QToolBar>
#include "SceneHierarchyPanel.h"
#include "PropertiesPanel.h"
#include "ViewportWidget.h"
#include "TerrainEditorPanel.h"

class QFileSystemModel;
class QTreeView;
class QTabBar;
class QLabel;
class HeronBridgeServer;

class EditorWindow : public QMainWindow

{
    Q_OBJECT
    friend class HeronBridgeServer;

public:
    EditorWindow(QWidget *parent = nullptr);
    ~EditorWindow();

private slots:
    void OnNewProject();
    void OnOpenProject();
    void OnNewScene();
    void OnOpenScene();
    void OnSaveScene();
    void OnSaveSceneAs();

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

    QFileSystemModel* m_FileModel;
    QTreeView* m_FileTree;

    QString m_CurrentScenePath;
    void* m_GameDLLModule = nullptr;
    HeronBridgeServer* m_BridgeServer = nullptr;
};
