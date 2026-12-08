#include "EditorWindow.h"
#include "EditorStyle.h"
#include "EditorUndo.h"
#include "HeronBridgeServer.h"
#include "ViewportWidget.h"
#include <QUndoStack>
#include <Heron/Scene/Components.h>
#include <QLabel>
#include <QTreeView>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLineEdit>
#include <QFileSystemModel>
#include <QFileDialog>
#include <QInputDialog>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QStatusBar>
#include <QToolButton>
#include <QKeySequence>
#include <QStandardPaths>
#include <QProcessEnvironment>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDateTime>
#include <QCoreApplication>
#include <Heron/Scene/SceneSerializer.h>
#include <windows.h>
#include <QProcess>
#include <QTabBar>

EditorWindow::EditorWindow(QWidget *parent)
    : QMainWindow(parent)
{
    UpdateWindowTitle();
    resize(1540, 880);

    // Setup Central Widget with Viewport Header Bar
    QWidget* centralContainer = new QWidget(this);
    QVBoxLayout* centralLayout = new QVBoxLayout(centralContainer);
    centralLayout->setContentsMargins(0, 0, 0, 0);
    centralLayout->setSpacing(0);

    QWidget* viewportHeader = new QWidget(centralContainer);
    viewportHeader->setObjectName("ViewportHeader");
    viewportHeader->setFixedHeight(32);
    QHBoxLayout* headerLayout = new QHBoxLayout(viewportHeader);
    headerLayout->setContentsMargins(6, 0, 10, 0);
    headerLayout->setSpacing(8);

    m_ViewTabBar = new QTabBar(viewportHeader);
    m_ViewTabBar->setDrawBase(false);
    m_ViewTabBar->addTab("Scene");
    m_ViewTabBar->addTab("Game");

    m_StateBadge = new QLabel("EDIT", viewportHeader);
    m_StateBadge->setAlignment(Qt::AlignCenter);

    headerLayout->addWidget(m_ViewTabBar);
    headerLayout->addStretch(1);
    headerLayout->addWidget(m_StateBadge);

    m_Viewport = new ViewportWidget(centralContainer);
    
    centralLayout->addWidget(viewportHeader);
    centralLayout->addWidget(m_Viewport, 1);

    setCentralWidget(centralContainer);

    connect(m_ViewTabBar, &QTabBar::currentChanged, this, [this](int index) {
        if (index == 0) {
            m_Viewport->SetViewMode(ViewportWidget::ViewMode::Scene);
        } else {
            m_Viewport->SetViewMode(ViewportWidget::ViewMode::Game);
        }
        m_Viewport->update();
    });

    SetupDocking();
    m_UndoStack = new QUndoStack(this);
    CreateMenuBar();
    CreateToolBar();
    CreateStatusBar();
    UpdatePlayStateUI(false);

    // Link Viewport Scene to Hierarchy
    m_HierarchyPanel->SetSceneRef(m_Viewport->GetSceneRef());
    connect(m_Viewport, &ViewportWidget::EntitySpawned, m_HierarchyPanel, &SceneHierarchyPanel::UpdateHierarchy);
    connect(m_Viewport, &ViewportWidget::SceneChanged, this, [this](Heron::Scene*) {
        if (m_TerrainEditorPanel) m_TerrainEditorPanel->SetEntity({});
        m_HierarchyPanel->SetSceneRef(m_Viewport->GetSceneRef());
    });

    connect(m_Viewport, &ViewportWidget::EntitySelected, m_HierarchyPanel, &SceneHierarchyPanel::SelectEntity);
    connect(m_Viewport, &ViewportWidget::EntitySelected, m_PropertiesPanel, &PropertiesPanel::SetEntity);
    connect(m_Viewport, &ViewportWidget::EntitySelected, this, [this](Heron::Entity entity) {
        if (!m_SelectionStatusLabel) return;
        if (entity && entity.HasComponent<Heron::TagComponent>()) {
            m_SelectionStatusLabel->setText(QString("Selected: %1").arg(QString::fromStdString(entity.GetComponent<Heron::TagComponent>().Tag)));
        } else {
            m_SelectionStatusLabel->setText("No Selection");
        }
    });

    connect(m_Viewport, &ViewportWidget::TransformCommitted, this,
            [this](Heron::Entity entity,
                   glm::vec3 oldPos, glm::vec3 oldRot, glm::vec3 oldScale,
                   glm::vec3 newPos, glm::vec3 newRot, glm::vec3 newScale) {
        PushTransformUndo(entity, oldPos, oldRot, oldScale, newPos, newRot, newScale);
    });

    connect(m_PropertiesPanel, &PropertiesPanel::TransformCommitted, this,
            [this](Heron::Entity entity,
                   glm::vec3 oldPos, glm::vec3 oldRot, glm::vec3 oldScale,
                   glm::vec3 newPos, glm::vec3 newRot, glm::vec3 newScale) {
        PushTransformUndo(entity, oldPos, oldRot, oldScale, newPos, newRot, newScale);
        m_Viewport->update();
    });

    connect(m_Viewport, &ViewportWidget::TerrainStrokeCommitted, this,
            [this](entt::entity entityId, const std::string& entityTag,
                   std::vector<float> oldHeights, std::vector<uint8_t> oldSplat, std::vector<Heron::GrassBlade> oldGrass,
                   std::vector<float> newHeights, std::vector<uint8_t> newSplat, std::vector<Heron::GrassBlade> newGrass) {
        if (!m_UndoStack) return;
        m_UndoStack->push(new TerrainStrokeUndoCommand(
            [this]() { return m_Viewport->GetScene(); },
            entityId, entityTag,
            std::move(oldHeights), std::move(oldSplat), std::move(oldGrass),
            std::move(newHeights), std::move(newSplat), std::move(newGrass),
            [this]() {
                m_PropertiesPanel->UpdateValues();
                m_Viewport->update();
            }
        ));
    });

    connect(m_Viewport, &ViewportWidget::SceneMutationCommitted, this,
            [this](const QString& label, Heron::Ref<Heron::Scene> beforeSnapshot) {
        PushSceneMutationUndo(label, beforeSnapshot);
    });
    connect(m_HierarchyPanel, &SceneHierarchyPanel::SceneMutationCommitted, this,
            [this](const QString& label, Heron::Ref<Heron::Scene> beforeSnapshot) {
        PushSceneMutationUndo(label, beforeSnapshot);
        m_Viewport->update();
    });

    connect(m_Viewport, &ViewportWidget::SceneFileDropped, this, [this](const QString& filepath) {
        if (m_Viewport->GetSceneState() == ViewportWidget::SceneState::Play) {
            m_Viewport->SetSceneState(ViewportWidget::SceneState::Edit);
            UpdatePlayStateUI(false);
        }
        OnNewScene();
        Heron::SceneSerializer serializer(m_Viewport->GetSceneRef());
        serializer.Deserialize(filepath.toStdString());
        m_CurrentScenePath = filepath;
        m_HierarchyPanel->SetSceneRef(m_Viewport->GetSceneRef());
        m_PropertiesPanel->SetEntity({});
        UpdateWindowTitle();
        statusBar()->showMessage(QString("Opened %1").arg(QFileInfo(filepath).fileName()), 4000);
    });

    m_BridgeServer = new HeronBridgeServer(this, this);
    m_BridgeServer->Start(45123);
}

EditorWindow::~EditorWindow()
{
}

void EditorWindow::SetupDocking()
{
    setDockOptions(QMainWindow::AnimatedDocks | QMainWindow::AllowNestedDocks | QMainWindow::AllowTabbedDocks);
    
    CreateHierarchyPanel();
    CreatePropertiesPanel();
    CreateTerrainEditorPanel();
    CreateFileExplorerPanel();

    resizeDocks({ m_HierarchyPanel, m_PropertiesPanel }, { 260, 340 }, Qt::Horizontal);
    resizeDocks({ m_ContentBrowserDock }, { 190 }, Qt::Vertical);
}

void EditorWindow::CreateHierarchyPanel()
{
    m_HierarchyPanel = new SceneHierarchyPanel(this);
    addDockWidget(Qt::LeftDockWidgetArea, m_HierarchyPanel);
}

void EditorWindow::CreatePropertiesPanel()
{
    m_PropertiesPanel = new PropertiesPanel(this);
    addDockWidget(Qt::RightDockWidgetArea, m_PropertiesPanel);

    // Connect selection in hierarchy to properties
    connect(m_HierarchyPanel, &SceneHierarchyPanel::EntitySelected,
            m_PropertiesPanel, &PropertiesPanel::SetEntity);

    connect(m_HierarchyPanel, &SceneHierarchyPanel::EntitySelected,
            m_Viewport, &ViewportWidget::SetSelectedEntity);

    connect(m_HierarchyPanel, &SceneHierarchyPanel::EntitySelected, this, [this](Heron::Entity entity) {
        if (!m_SelectionStatusLabel) return;
        if (entity && entity.HasComponent<Heron::TagComponent>()) {
            m_SelectionStatusLabel->setText(QString("Selected: %1").arg(QString::fromStdString(entity.GetComponent<Heron::TagComponent>().Tag)));
        } else {
            m_SelectionStatusLabel->setText("No Selection");
        }
    });

    connect(m_Viewport, &ViewportWidget::PropertiesChanged,
            m_PropertiesPanel, &PropertiesPanel::UpdateValues);
}

void EditorWindow::CreateTerrainEditorPanel()
{
    m_TerrainEditorDock = new QDockWidget("Terrain Editor", this);
    m_TerrainEditorDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    
    m_TerrainEditorPanel = new TerrainEditorPanel(m_TerrainEditorDock);
    m_TerrainEditorDock->setWidget(m_TerrainEditorPanel);
    
    addDockWidget(Qt::RightDockWidgetArea, m_TerrainEditorDock);
    m_TerrainEditorDock->hide(); // Hidden by default
    
    m_Viewport->SetTerrainEditorPanel(m_TerrainEditorPanel);

    // Connect properties panel signal
    connect(m_PropertiesPanel, &PropertiesPanel::TerrainEditorRequested, this, [this](Heron::Entity entity) {
        m_TerrainEditorPanel->SetEntity(entity);
        m_TerrainEditorDock->show();
        m_TerrainEditorDock->raise();
    });

    // Connect exit button signal
    connect(m_TerrainEditorPanel, &TerrainEditorPanel::ExitRequested, this, [this]() {
        m_TerrainEditorDock->hide();
    });

    connect(m_TerrainEditorPanel, &TerrainEditorPanel::TerrainModified, this, [this]() {
        m_Viewport->update();
    });
}

void EditorWindow::CreateFileExplorerPanel()
{
    m_ContentBrowserDock = new QDockWidget("Content Browser", this);
    m_ContentBrowserDock->setAllowedAreas(Qt::BottomDockWidgetArea | Qt::TopDockWidgetArea);

    m_ContentBrowser = new ContentBrowserPanel(m_ContentBrowserDock);
    m_ContentBrowserDock->setWidget(m_ContentBrowser);

    connect(m_ContentBrowser, &ContentBrowserPanel::SceneActivated, this, [this](const QString& filepath) {
        if (m_Viewport->GetSceneState() == ViewportWidget::SceneState::Play) {
            m_Viewport->SetSceneState(ViewportWidget::SceneState::Edit);
            UpdatePlayStateUI(false);
        }
        OnNewScene();
        Heron::SceneSerializer serializer(m_Viewport->GetSceneRef());
        serializer.Deserialize(filepath.toStdString());
        m_CurrentScenePath = filepath;
        m_HierarchyPanel->SetSceneRef(m_Viewport->GetSceneRef());
        m_PropertiesPanel->SetEntity({});
        UpdateWindowTitle();
        statusBar()->showMessage(QString("Opened %1").arg(QFileInfo(filepath).fileName()), 4000);
    });

    connect(m_ContentBrowser, &ContentBrowserPanel::PrefabActivated, this, [this](const QString& filepath) {
        auto scene = m_Viewport->GetSceneRef();
        if (!scene) return;
        Heron::SceneSerializer serializer(scene);
        Heron::Entity spawned = serializer.InstantiatePrefab(filepath.toStdString());
        if (spawned) {
            m_HierarchyPanel->UpdateHierarchy();
            m_HierarchyPanel->SelectEntity(spawned);
            m_Viewport->SetSelectedEntity(spawned);
            m_PropertiesPanel->SetEntity(spawned);
            m_Viewport->update();
            statusBar()->showMessage(QString("Spawned prefab %1").arg(QFileInfo(filepath).fileName()), 3500);
        }
    });

    addDockWidget(Qt::BottomDockWidgetArea, m_ContentBrowserDock);
}

void EditorWindow::CreateMenuBar()
{
    QMenuBar* menuBar = new QMenuBar(this);
    setMenuBar(menuBar);

    // File Menu
    QMenu* fileMenu = menuBar->addMenu("&File");
    
    QAction* newProjectAction = new QAction("New &Project...", this);
    QAction* openProjectAction = new QAction("&Open Project...", this);
    QAction* openHubAction = new QAction("Open Project &Hub...", this);
    QAction* newSceneAction = new QAction("&New Scene", this);
    newSceneAction->setShortcut(QKeySequence::New);
    QAction* openSceneAction = new QAction("&Open Scene...", this);
    openSceneAction->setShortcut(QKeySequence::Open);
    QAction* saveSceneAction = new QAction("&Save Scene", this);
    saveSceneAction->setShortcut(QKeySequence::Save);
    QAction* saveSceneAsAction = new QAction("Save Scene &As...", this);
    saveSceneAsAction->setShortcut(QKeySequence::SaveAs);
    QAction* exportGameAction = new QAction("&Export Standalone Game...", this);
    QAction* exitAction = new QAction("E&xit", this);
    exitAction->setShortcut(QKeySequence::Quit);
    
    connect(newProjectAction, &QAction::triggered, this, &EditorWindow::OnNewProject);
    connect(openProjectAction, &QAction::triggered, this, &EditorWindow::OnOpenProject);
    connect(openHubAction, &QAction::triggered, this, &EditorWindow::OnOpenLauncher);
    connect(newSceneAction, &QAction::triggered, this, &EditorWindow::OnNewScene);
    connect(openSceneAction, &QAction::triggered, this, &EditorWindow::OnOpenScene);
    connect(saveSceneAction, &QAction::triggered, this, &EditorWindow::OnSaveScene);
    connect(saveSceneAsAction, &QAction::triggered, this, &EditorWindow::OnSaveSceneAs);
    connect(exportGameAction, &QAction::triggered, this, &EditorWindow::OnExportGame);
    connect(exitAction, &QAction::triggered, this, &QWidget::close);

    fileMenu->addAction(newProjectAction);
    fileMenu->addAction(openProjectAction);
    fileMenu->addAction(openHubAction);
    fileMenu->addSeparator();
    fileMenu->addAction(newSceneAction);
    fileMenu->addAction(openSceneAction);
    fileMenu->addSeparator();
    fileMenu->addAction(saveSceneAction);
    fileMenu->addAction(saveSceneAsAction);
    fileMenu->addSeparator();
    fileMenu->addAction(exportGameAction);
    fileMenu->addSeparator();
    fileMenu->addAction(exitAction);

    // Edit Menu
    QMenu* editMenu = menuBar->addMenu("&Edit");
    QAction* undoAction = m_UndoStack->createUndoAction(this, "&Undo");
    undoAction->setShortcut(QKeySequence::Undo);
    QAction* redoAction = m_UndoStack->createRedoAction(this, "&Redo");
    redoAction->setShortcut(QKeySequence::Redo);
    editMenu->addAction(undoAction);
    editMenu->addAction(redoAction);
    editMenu->addSeparator();
    QAction* dupEntityAction = new QAction("D&uplicate Entity", this);
    dupEntityAction->setShortcut(QKeySequence("Ctrl+D"));
    connect(dupEntityAction, &QAction::triggered, m_Viewport, &ViewportWidget::DuplicateSelectedEntity);
    QAction* delEntityAction = new QAction("&Delete Entity", this);
    delEntityAction->setShortcut(QKeySequence::Delete);
    connect(delEntityAction, &QAction::triggered, m_Viewport, &ViewportWidget::DeleteSelectedEntity);
    editMenu->addAction(dupEntityAction);
    editMenu->addAction(delEntityAction);

    // Camera Menu
    QMenu* cameraMenu = menuBar->addMenu("&Camera");
    QAction* focusSelAction = new QAction("&Focus Selected Entity", this);
    focusSelAction->setShortcut(QKeySequence(Qt::Key_F));
    connect(focusSelAction, &QAction::triggered, this, [this]() {
        m_ViewTabBar->setCurrentIndex(0);
        m_Viewport->FocusSelectedEntity();
    });
    cameraMenu->addAction(focusSelAction);
    cameraMenu->addSeparator();

    QAction* perspAction = new QAction("&Perspective Default", this);
    connect(perspAction, &QAction::triggered, this, [this]() {
        m_ViewTabBar->setCurrentIndex(0);
        m_Viewport->SetCameraPreset(Heron::EditorCamera::ViewPreset::Perspective);
    });
    QAction* topAction = new QAction("&Top View", this);
    connect(topAction, &QAction::triggered, this, [this]() {
        m_ViewTabBar->setCurrentIndex(0);
        m_Viewport->SetCameraPreset(Heron::EditorCamera::ViewPreset::Top);
    });
    QAction* frontAction = new QAction("F&ront View", this);
    connect(frontAction, &QAction::triggered, this, [this]() {
        m_ViewTabBar->setCurrentIndex(0);
        m_Viewport->SetCameraPreset(Heron::EditorCamera::ViewPreset::Front);
    });
    QAction* rightAction = new QAction("&Right View", this);
    connect(rightAction, &QAction::triggered, this, [this]() {
        m_ViewTabBar->setCurrentIndex(0);
        m_Viewport->SetCameraPreset(Heron::EditorCamera::ViewPreset::Right);
    });
    cameraMenu->addAction(perspAction);
    cameraMenu->addAction(topAction);
    cameraMenu->addAction(frontAction);
    cameraMenu->addAction(rightAction);
    cameraMenu->addSeparator();

    QAction* alignViewToCamAction = new QAction("Align &Editor View to Game Camera", this);
    connect(alignViewToCamAction, &QAction::triggered, this, [this]() {
        m_ViewTabBar->setCurrentIndex(0);
        m_Viewport->AlignViewToSelectedCamera();
    });
    QAction* alignCamToViewAction = new QAction("Align &Game Camera to Editor View", this);
    alignCamToViewAction->setShortcut(QKeySequence("Ctrl+Shift+F"));
    connect(alignCamToViewAction, &QAction::triggered, m_Viewport, &ViewportWidget::AlignSelectedCameraToView);
    cameraMenu->addAction(alignViewToCamAction);
    cameraMenu->addAction(alignCamToViewAction);

    // View Menu
    QMenu* viewMenu = menuBar->addMenu("&View");
    if (m_HierarchyPanel) viewMenu->addAction(m_HierarchyPanel->toggleViewAction());
    if (m_PropertiesPanel) viewMenu->addAction(m_PropertiesPanel->toggleViewAction());
    if (m_ContentBrowserDock) viewMenu->addAction(m_ContentBrowserDock->toggleViewAction());
    if (m_TerrainEditorDock) viewMenu->addAction(m_TerrainEditorDock->toggleViewAction());
    viewMenu->addSeparator();

    QAction* fullscreenAction = new QAction("Toggle &Fullscreen", this);
    fullscreenAction->setShortcut(QKeySequence(Qt::Key_F11));
    connect(fullscreenAction, &QAction::triggered, this, [this]() {
        if (isFullScreen()) showNormal();
        else showFullScreen();
    });
    viewMenu->addAction(fullscreenAction);
    
    // Help Menu
    QMenu* helpMenu = menuBar->addMenu("&Help");
    QAction* aboutAction = new QAction("&About Heron Engine", this);
    connect(aboutAction, &QAction::triggered, this, [this]() {
        QMessageBox::about(this, "About Heron Engine",
            "<h3>Heron Engine</h3>"
            "<p>3D Game Engine &amp; Scene Editor built with C++20, Vulkan/OpenGL, Box3D, EnTT, and Qt 6.</p>");
    });
    helpMenu->addAction(aboutAction);
}

void EditorWindow::CreateToolBar()
{
    m_ToolBar = addToolBar("Main Toolbar");
    m_ToolBar->setMovable(false);
    m_ToolBar->setFloatable(false);
    m_ToolBar->setIconSize(QSize(16, 16));
    m_ToolBar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    
    QAction* saveAction = new QAction(EditorStyle::Icons::Save(), "Save", this);
    saveAction->setToolTip("Save Scene (Ctrl+S)");

    QAction* compileAction = new QAction(EditorStyle::Icons::Compile(), "Compile", this);
    compileAction->setShortcut(QKeySequence("Ctrl+B"));
    compileAction->setToolTip("Compile Game Scripts (Ctrl+B)");

    m_ActionPlay = new QAction(EditorStyle::Icons::Play(), "Play", this);
    m_ActionPlay->setCheckable(true);
    m_ActionPlay->setShortcut(QKeySequence(Qt::Key_F5));
    m_ActionPlay->setToolTip("Play Scene (F5)");

    m_ActionStop = new QAction(EditorStyle::Icons::Stop(), "Stop", this);
    m_ActionStop->setShortcut(QKeySequence("Shift+F5"));
    m_ActionStop->setToolTip("Stop Playback (Shift+F5)");
    
    m_ToolBar->addAction(saveAction);
    m_ToolBar->addAction(compileAction);
    m_ToolBar->addSeparator();

    QAction* tbUndo = m_UndoStack->createUndoAction(this, "Undo");
    tbUndo->setToolTip("Undo (Ctrl+Z)");
    QAction* tbRedo = m_UndoStack->createRedoAction(this, "Redo");
    tbRedo->setToolTip("Redo (Ctrl+Y)");
    m_ToolBar->addAction(tbUndo);
    m_ToolBar->addAction(tbRedo);
    m_ToolBar->addSeparator();

    m_ActionMove = new QAction(EditorStyle::Icons::Move(), "Move", this);
    m_ActionMove->setCheckable(true);
    m_ActionMove->setChecked(true);
    m_ActionMove->setToolTip("Translate Gizmo (W)");
    m_ActionRotate = new QAction(EditorStyle::Icons::Rotate(), "Rotate", this);
    m_ActionRotate->setCheckable(true);
    m_ActionRotate->setToolTip("Rotate Gizmo (E)");
    m_ActionScale = new QAction(EditorStyle::Icons::Scale(), "Scale", this);
    m_ActionScale->setCheckable(true);
    m_ActionScale->setToolTip("Scale Gizmo (R)");

    m_ToolBar->addAction(m_ActionMove);
    m_ToolBar->addAction(m_ActionRotate);
    m_ToolBar->addAction(m_ActionScale);

    QWidget* leftSpacer = new QWidget(this);
    leftSpacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_ToolBar->addWidget(leftSpacer);

    m_ToolBar->addAction(m_ActionPlay);
    if (QWidget* playBtn = m_ToolBar->widgetForAction(m_ActionPlay)) {
        playBtn->setProperty("role", "play");
    }
    m_ToolBar->addAction(m_ActionStop);

    QWidget* rightSpacer = new QWidget(this);
    rightSpacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_ToolBar->addWidget(rightSpacer);

    connect(saveAction, &QAction::triggered, this, &EditorWindow::OnSaveScene);
    connect(compileAction, &QAction::triggered, this, &EditorWindow::OnCompile);

    connect(m_ActionPlay, &QAction::triggered, this, [this]() {
        m_Viewport->SetSceneState(ViewportWidget::SceneState::Play);
        UpdatePlayStateUI(true);
    });

    connect(m_ActionStop, &QAction::triggered, this, [this]() {
        m_Viewport->SetSceneState(ViewportWidget::SceneState::Edit);
        UpdatePlayStateUI(false);
    });

    connect(m_ActionMove, &QAction::triggered, this, &EditorWindow::OnToggleMoveGizmo);
    connect(m_ActionRotate, &QAction::triggered, this, &EditorWindow::OnToggleRotateGizmo);
    connect(m_ActionScale, &QAction::triggered, this, &EditorWindow::OnToggleScaleGizmo);

    connect(m_Viewport, &ViewportWidget::GizmoModeChanged, this, [this](ViewportWidget::GizmoMode mode) {
        m_ActionMove->setChecked(mode == ViewportWidget::GizmoMode::Translate);
        m_ActionRotate->setChecked(mode == ViewportWidget::GizmoMode::Rotate);
        m_ActionScale->setChecked(mode == ViewportWidget::GizmoMode::Scale);
    });
}

void EditorWindow::CreateStatusBar()
{
    QStatusBar* sb = statusBar();
    sb->showMessage("Ready");

    m_SelectionStatusLabel = new QLabel("No Selection", this);
    m_SelectionStatusLabel->setStyleSheet("color: #9CA3AF; padding-right: 8px;");
    sb->addPermanentWidget(m_SelectionStatusLabel);
}

void EditorWindow::UpdateWindowTitle()
{
    if (m_CurrentScenePath.isEmpty()) {
        setWindowTitle("Heron Engine - Untitled Scene");
    } else {
        QFileInfo fi(m_CurrentScenePath);
        setWindowTitle(QString("Heron Engine - %1").arg(fi.fileName()));
    }
}

void EditorWindow::UpdatePlayStateUI(bool playing)
{
    m_ActionPlay->setChecked(playing);
    m_ActionPlay->setEnabled(!playing);
    m_ActionStop->setEnabled(playing);

    if (playing) {
        m_StateBadge->setText("PLAYING");
        m_StateBadge->setStyleSheet(
            "QLabel { color: #34D399; background-color: #064E3B; border: 1px solid #10B981; "
            "border-radius: 4px; padding: 2px 10px; font-size: 10px; font-weight: 700; letter-spacing: 0.8px; }"
        );
        statusBar()->showMessage("Simulation running");
    } else {
        m_StateBadge->setText("EDIT");
        m_StateBadge->setStyleSheet(
            "QLabel { color: #9CA3AF; background-color: #20242D; border: 1px solid #2E3440; "
            "border-radius: 4px; padding: 2px 10px; font-size: 10px; font-weight: 700; letter-spacing: 0.8px; }"
        );
        statusBar()->showMessage("Edit mode");
    }
}

void EditorWindow::OnToggleMoveGizmo()
{
    if (m_ActionMove->isChecked()) {
        m_Viewport->SetGizmoMode(ViewportWidget::GizmoMode::Translate);
        m_ActionRotate->setChecked(false);
        m_ActionScale->setChecked(false);
    } else {
        m_Viewport->SetGizmoMode(ViewportWidget::GizmoMode::None);
    }
}

void EditorWindow::OnToggleRotateGizmo()
{
    if (m_ActionRotate->isChecked()) {
        m_Viewport->SetGizmoMode(ViewportWidget::GizmoMode::Rotate);
        m_ActionMove->setChecked(false);
        m_ActionScale->setChecked(false);
    } else {
        m_Viewport->SetGizmoMode(ViewportWidget::GizmoMode::None);
    }
}

void EditorWindow::OnToggleScaleGizmo()
{
    if (m_ActionScale->isChecked()) {
        m_Viewport->SetGizmoMode(ViewportWidget::GizmoMode::Scale);
        m_ActionMove->setChecked(false);
        m_ActionRotate->setChecked(false);
    } else {
        m_Viewport->SetGizmoMode(ViewportWidget::GizmoMode::None);
    }
}

void EditorWindow::OnNewProject()
{
    // Step 1: Select parent directory
    QString parentDir = QFileDialog::getExistingDirectory(this, "Select Directory to Create New Project", QDir::homePath());
    if (parentDir.isEmpty())
        return;

    // Step 2: Ask for project name
    bool ok;
    QString projectName = QInputDialog::getText(this, "New Project", "Project Name:", QLineEdit::Normal, "MyNewGame", &ok);
    
    if (!ok || projectName.isEmpty())
        return;

    // Step 3: Create directories
    QDir dir(parentDir);
    if (!dir.mkdir(projectName)) {
        QMessageBox::critical(this, "Error", "Failed to create project folder!");
        return;
    }

    dir.cd(projectName);
    dir.mkdir("assets");
    QDir assetsDir(dir.filePath("assets"));
    assetsDir.mkdir("scenes");
    assetsDir.mkdir("scripts");
    assetsDir.mkdir("textures");
    assetsDir.mkdir("prefabs");
    dir.mkdir("essentials");

    QString projectPath = dir.absolutePath();
    QDir::setCurrent(projectPath);
    if (m_ContentBrowser) m_ContentBrowser->SetRootPath(projectPath);

    // Automatically create essentials/main.heron
    OnNewScene();
    m_CurrentScenePath = projectPath + "/essentials/main.heron";
    OnSaveScene();

    // Write project.heronproj metadata
    QJsonObject meta;
    meta["name"] = projectName;
    meta["engine"] = "Heron Engine";
    meta["version"] = "1.0";
    meta["defaultScene"] = "essentials/main.heron";
    meta["template"] = "Blank";
    meta["lastOpened"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    QFile projFile(dir.filePath("project.heronproj"));
    if (projFile.open(QIODevice::WriteOnly)) {
        projFile.write(QJsonDocument(meta).toJson(QJsonDocument::Indented));
    }
}

void EditorWindow::OnOpenProject()
{
    QString projectDir = QFileDialog::getExistingDirectory(this, "Open Project Folder", QDir::homePath());
    if (projectDir.isEmpty())
        return;
    OpenProjectDirectory(projectDir);
}

void EditorWindow::OpenProjectDirectory(const QString& projectDir, const QString& sceneOverride)
{
    if (projectDir.isEmpty() || !QDir(projectDir).exists()) return;

    QString absDir = QDir(projectDir).absolutePath();
    if (QDir(absDir).exists("assets")) {
        QDir::setCurrent(absDir);
    }
    if (m_ContentBrowser) m_ContentBrowser->SetRootPath(absDir);

    QString sceneToOpen = sceneOverride;
    QString projFilePath = QDir(absDir).filePath("project.heronproj");
    if (QFile::exists(projFilePath)) {
        QFile f(projFilePath);
        if (f.open(QIODevice::ReadOnly)) {
            QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
            f.close();
            if (doc.isObject()) {
                QJsonObject obj = doc.object();
                if (sceneToOpen.isEmpty()) {
                    sceneToOpen = obj.value("defaultScene").toString();
                }
                obj["lastOpened"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
                if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                    f.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
                }
            }
        }
    }

    if (sceneToOpen.isEmpty()) {
        if (QFile::exists(QDir(absDir).filePath("essentials/main.heron"))) {
            sceneToOpen = QDir(absDir).filePath("essentials/main.heron");
        } else if (QFile::exists(QDir(absDir).filePath("assets/scenes/main.heron"))) {
            sceneToOpen = QDir(absDir).filePath("assets/scenes/main.heron");
        } else {
            QDir scenesDir(QDir(absDir).filePath("assets/scenes"));
            QStringList scenes = scenesDir.entryList(QStringList{ "*.heron" }, QDir::Files);
            if (!scenes.isEmpty()) {
                sceneToOpen = scenesDir.filePath(scenes.first());
            }
        }
    } else if (QFileInfo(sceneToOpen).isRelative()) {
        sceneToOpen = QDir(absDir).filePath(sceneToOpen);
    }

    if (!sceneToOpen.isEmpty() && QFile::exists(sceneToOpen)) {
        OpenSceneFile(sceneToOpen);
    }
}

void EditorWindow::OpenSceneFile(const QString& filepath)
{
    if (filepath.isEmpty() || !QFile::exists(filepath)) return;
    if (m_Viewport->GetSceneState() == ViewportWidget::SceneState::Play) {
        m_Viewport->SetSceneState(ViewportWidget::SceneState::Edit);
        UpdatePlayStateUI(false);
    }
    OnNewScene();
    Heron::SceneSerializer serializer(m_Viewport->GetSceneRef());
    serializer.Deserialize(filepath.toStdString());
    m_CurrentScenePath = filepath;
    m_HierarchyPanel->SetSceneRef(m_Viewport->GetSceneRef());
    m_PropertiesPanel->SetEntity({});
    UpdateWindowTitle();
    statusBar()->showMessage(QString("Opened %1").arg(QFileInfo(filepath).fileName()), 4000);
}

void EditorWindow::OnOpenLauncher()
{
    QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        QDir(appDir).filePath("HeronLauncher.exe"),
        QDir(appDir).filePath("../HeronLauncher/HeronLauncher.exe")
    };
    for (const QString& exe : candidates) {
        if (QFile::exists(exe)) {
            QProcess::startDetached(exe, {}, QFileInfo(exe).absolutePath());
            return;
        }
    }
    QMessageBox::information(this, "Project Hub", "HeronLauncher.exe was not found next to HeronEditor.exe.");
}

void EditorWindow::OnNewScene()
{
    if (m_Viewport->GetSceneState() == ViewportWidget::SceneState::Play) {
        m_Viewport->SetSceneState(ViewportWidget::SceneState::Edit);
        UpdatePlayStateUI(false);
    }
    if (m_UndoStack) m_UndoStack->clear();
        
    auto newScene = Heron::CreateRef<Heron::Scene>();
    m_Viewport->SetScene(newScene);
    m_HierarchyPanel->SetSceneRef(newScene);
    m_PropertiesPanel->SetEntity({});
    m_CurrentScenePath = QString();
    UpdateWindowTitle();
}

void EditorWindow::PushTransformUndo(Heron::Entity entity,
                                     const glm::vec3& oldPos, const glm::vec3& oldRot, const glm::vec3& oldScale,
                                     const glm::vec3& newPos, const glm::vec3& newRot, const glm::vec3& newScale)
{
    if (!m_UndoStack || !entity) return;
    std::string tag = entity.HasComponent<Heron::TagComponent>()
        ? entity.GetComponent<Heron::TagComponent>().Tag : "";
    m_UndoStack->push(new TransformUndoCommand(
        [this]() { return m_Viewport->GetScene(); },
        (entt::entity)entity, tag,
        oldPos, oldRot, oldScale,
        newPos, newRot, newScale,
        [this]() {
            m_PropertiesPanel->UpdateValues();
            m_Viewport->update();
        }
    ));
}

void EditorWindow::PushSceneMutationUndo(const QString& label, Heron::Ref<Heron::Scene> beforeSnapshot)
{
    if (!m_UndoStack || !beforeSnapshot || !m_Viewport->GetSceneRef()) return;
    auto afterSnapshot = Heron::Scene::Copy(m_Viewport->GetSceneRef());
    m_UndoStack->push(new SceneSnapshotUndoCommand(
        label, std::move(beforeSnapshot), std::move(afterSnapshot),
        [this](Heron::Ref<Heron::Scene> snap) { ApplySceneSnapshot(std::move(snap)); }
    ));
}

void EditorWindow::ApplySceneSnapshot(Heron::Ref<Heron::Scene> snapshot)
{
    if (!snapshot) return;
    m_Viewport->CancelActiveDrags();
    m_Viewport->SetScene(snapshot);
    m_HierarchyPanel->SetSceneRef(snapshot);
    m_PropertiesPanel->SetEntity({});
    if (m_SelectionStatusLabel) m_SelectionStatusLabel->setText("No Selection");
    m_Viewport->update();
}

void EditorWindow::OnOpenScene()
{
    QString filepath = QFileDialog::getOpenFileName(this, "Open Scene", QDir::currentPath(), "Heron Scene (*.heron)");
    if (!filepath.isEmpty()) {
        if (m_Viewport->GetSceneState() == ViewportWidget::SceneState::Play) {
            m_Viewport->SetSceneState(ViewportWidget::SceneState::Edit);
            UpdatePlayStateUI(false);
        }
            
        OnNewScene(); // clear current scene
        Heron::SceneSerializer serializer(m_Viewport->GetSceneRef());
        serializer.Deserialize(filepath.toStdString());
        m_CurrentScenePath = filepath;
        m_HierarchyPanel->SetSceneRef(m_Viewport->GetSceneRef());
        m_PropertiesPanel->SetEntity({});
        UpdateWindowTitle();
        statusBar()->showMessage(QString("Opened %1").arg(QFileInfo(filepath).fileName()), 4000);
    }
}

void EditorWindow::OnSaveScene()
{
    if (m_CurrentScenePath.isEmpty()) {
        OnSaveSceneAs();
    } else {
        Heron::SceneSerializer serializer(m_Viewport->GetSceneRef());
        serializer.Serialize(m_CurrentScenePath.toStdString());
        UpdateWindowTitle();
        statusBar()->showMessage(QString("Saved %1").arg(QFileInfo(m_CurrentScenePath).fileName()), 4000);
    }
}

void EditorWindow::OnSaveSceneAs()
{
    QString filepath = QFileDialog::getSaveFileName(this, "Save Scene As", QDir::currentPath(), "Heron Scene (*.heron)");
    if (!filepath.isEmpty()) {
        m_CurrentScenePath = filepath;
        Heron::SceneSerializer serializer(m_Viewport->GetSceneRef());
        serializer.Serialize(m_CurrentScenePath.toStdString());
        UpdateWindowTitle();
        statusBar()->showMessage(QString("Saved %1").arg(QFileInfo(m_CurrentScenePath).fileName()), 4000);
    }
}

void EditorWindow::OnCompile()
{
    HRN_CORE_INFO("Compiling GameProject...");
    statusBar()->showMessage("Compiling GameProject...");
    
    // Stop playback if playing
    if (m_Viewport->GetSceneState() == ViewportWidget::SceneState::Play) {
        m_Viewport->SetSceneState(ViewportWidget::SceneState::Edit);
        UpdatePlayStateUI(false);
    }
    
    UnloadGameDLL();

    QString buildDir = QDir(QDir::currentPath()).exists("build-mingw") ? "build-mingw" : "build";
    QString cmakeExe = QStandardPaths::findExecutable("cmake");
    if (cmakeExe.isEmpty()) {
        const QString vsCmake = "C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe";
        if (QFile::exists(vsCmake)) cmakeExe = vsCmake;
    }

    if (cmakeExe.isEmpty()) {
        HRN_CORE_ERROR("CMake executable not found!");
        statusBar()->showMessage("Compile failed: cmake not found", 5000);
        return;
    }

    QProcess process;
    process.setWorkingDirectory(QDir::currentPath());
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    QString extraPaths = "D:/Qt/Tools/mingw1510_64/bin;C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja";
    env.insert("PATH", extraPaths + ";" + env.value("PATH"));
    process.setProcessEnvironment(env);

    process.start(cmakeExe, QStringList() << "--build" << buildDir << "--target" << "GameProject");
    process.waitForFinished(-1);
    
    if (process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0) {
        HRN_CORE_INFO("Compilation successful. Reloading DLL...");
        LoadGameDLL();
        statusBar()->showMessage("GameProject compiled and reloaded", 4000);
        
        if (!m_CurrentScenePath.isEmpty()) {
            OnSaveScene();
            Heron::SceneSerializer serializer(m_Viewport->GetSceneRef());
            serializer.Deserialize(m_CurrentScenePath.toStdString());
            m_HierarchyPanel->SetSceneRef(m_Viewport->GetSceneRef());
        }
    } else {
        HRN_CORE_ERROR("Compilation failed!");
        HRN_CORE_ERROR("{0}", process.readAllStandardError().toStdString());
        statusBar()->showMessage("Compilation failed (see log)", 5000);
    }
}

void EditorWindow::LoadGameDLL()
{
    QStringList candidates = {
        QDir::currentPath() + "/build-mingw/GameProject/GameProject.dll",
        QDir::currentPath() + "/build/GameProject/GameProject.dll",
        QDir::currentPath() + "/build/bin/Debug/GameProject.dll",
        QDir::currentPath() + "/build/bin/Release/GameProject.dll"
    };

    QString dllPath;
    for (const QString& candidate : candidates) {
        if (QFile::exists(candidate)) {
            dllPath = candidate;
            break;
        }
    }
    
    if (dllPath.isEmpty()) {
        HRN_CORE_WARN("GameProject.dll not found in build directories.");
        return;
    }

    QFileInfo fi(dllPath);
    QString copyPath = fi.absolutePath() + "/GameProject_temp.dll";
    
    QFile::remove(copyPath);
    if (QFile::copy(dllPath, copyPath)) {
        m_GameDLLModule = (void*)LoadLibraryA(copyPath.toStdString().c_str());
        if (m_GameDLLModule) {
            HRN_CORE_INFO("Loaded Game DLL from {0}", copyPath.toStdString());
            
            // Execute InitializeGame hook
            typedef void(*InitGameFn)();
            InitGameFn initFn = (InitGameFn)GetProcAddress((HMODULE)m_GameDLLModule, "InitializeGame");
            if (initFn) {
                initFn();
            } else {
                HRN_CORE_WARN("InitializeGame not found in Game DLL");
            }
        } else {
            HRN_CORE_ERROR("Failed to load Game DLL");
        }
    } else {
        HRN_CORE_ERROR("Failed to copy Game DLL");
    }
}

void EditorWindow::UnloadGameDLL()
{
    if (m_GameDLLModule) {
        FreeLibrary((HMODULE)m_GameDLLModule);
        m_GameDLLModule = nullptr;
        HRN_CORE_INFO("Unloaded Game DLL");
    }
}

static void CopyDirectoryRecursive(const QString& srcPath, const QString& dstPath)
{
    QDir src(srcPath);
    if (!src.exists()) return;
    QDir().mkpath(dstPath);
    for (const QFileInfo& fi : src.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
        QString target = QDir(dstPath).filePath(fi.fileName());
        if (fi.isDir()) {
            CopyDirectoryRecursive(fi.absoluteFilePath(), target);
        } else {
            QFile::remove(target);
            QFile::copy(fi.absoluteFilePath(), target);
        }
    }
}

bool EditorWindow::ExportGameToDirectory(const QString& exportDir, const QString& gameName)
{
    if (exportDir.isEmpty() || gameName.isEmpty()) return false;
    QDir outDir(exportDir);
    if (!outDir.exists() && !QDir().mkpath(exportDir)) return false;

    QString appDir = QCoreApplication::applicationDirPath();
    QString runtimeExe;
    const QStringList rtCandidates = {
        QDir(appDir).filePath("../HeronRuntime/HeronRuntime.exe"),
        QDir(appDir).filePath("HeronRuntime.exe")
    };
    for (const QString& c : rtCandidates) {
        if (QFile::exists(c)) {
            runtimeExe = QFileInfo(c).absoluteFilePath();
            break;
        }
    }
    if (runtimeExe.isEmpty()) {
        HRN_CORE_ERROR("HeronRuntime.exe not found for export.");
        return false;
    }

    QString exeOut = outDir.filePath(gameName + ".exe");
    QFile::remove(exeOut);
    if (!QFile::copy(runtimeExe, exeOut)) return false;

    // Copy runtime DLLs & Qt plugin directories from the editor bin dir
    QDir binDir(appDir);
    for (const QFileInfo& fi : binDir.entryInfoList(QStringList{ "*.dll" }, QDir::Files)) {
        if (fi.fileName().startsWith("GameProject_temp", Qt::CaseInsensitive)) continue;
        QString dest = outDir.filePath(fi.fileName());
        QFile::remove(dest);
        QFile::copy(fi.absoluteFilePath(), dest);
    }
    const QStringList pluginDirs = { "platforms", "styles", "imageformats", "iconengines", "tls", "generic", "networkinformation", "translations" };
    for (const QString& pDir : pluginDirs) {
        if (binDir.exists(pDir)) {
            CopyDirectoryRecursive(binDir.filePath(pDir), outDir.filePath(pDir));
        }
    }

    // Copy GameProject.dll if built separately
    const QStringList gameDllCandidates = {
        QDir(appDir).filePath("../GameProject/GameProject.dll"),
        QDir(appDir).filePath("GameProject.dll")
    };
    for (const QString& gd : gameDllCandidates) {
        if (QFile::exists(gd)) {
            QString dest = outDir.filePath("GameProject.dll");
            QFile::remove(dest);
            QFile::copy(gd, dest);
            break;
        }
    }

    // Copy assets folder if present in project root or parent
    QDir probe(m_ContentBrowser ? m_ContentBrowser->GetRootPath() : QDir::currentPath());
    if (probe.exists("assets")) {
        CopyDirectoryRecursive(probe.filePath("assets"), outDir.filePath("assets"));
    }

    // Serialize active scene as main.heron and write heron_game.cfg
    auto sceneToExport = m_Viewport->GetSceneRef();
    if (sceneToExport) {
        Heron::SceneSerializer serializer(sceneToExport);
        serializer.Serialize(outDir.filePath("main.heron").toStdString());
    }

    QFile cfgFile(outDir.filePath("heron_game.cfg"));
    if (cfgFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream cfgOut(&cfgFile);
        cfgOut << "title=" << gameName << "\n"
               << "scene=main.heron\n"
               << "width=1280\n"
               << "height=720\n";
    }

    statusBar()->showMessage(QString("Exported standalone game to %1").arg(exportDir), 5000);
    return true;
}

void EditorWindow::OnExportGame()
{
    QString baseDir = QFileDialog::getExistingDirectory(this, "Select Export Destination Folder", QDir::currentPath());
    if (baseDir.isEmpty()) return;

    bool ok = false;
    QString gameName = QInputDialog::getText(this, "Export Standalone Game", "Game Name:", QLineEdit::Normal, "MyHeronGame", &ok).trimmed();
    if (!ok || gameName.isEmpty()) return;

    QString targetDir = QDir(baseDir).filePath(gameName);
    if (ExportGameToDirectory(targetDir, gameName)) {
        QMessageBox::information(this, "Export Complete", QString("Standalone game exported to:\n%1\n\nRun %2.exe to play.").arg(targetDir, gameName));
    } else {
        QMessageBox::warning(this, "Export Failed", "Failed to export standalone game. Ensure HeronRuntime is built.");
    }
}
