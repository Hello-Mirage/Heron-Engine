#include "LauncherWindow.h"

#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>

static bool CopyDirRecursive(const QString& srcPath, const QString& dstPath)
{
    QDir srcDir(srcPath);
    if (!srcDir.exists()) return false;
    QDir().mkpath(dstPath);
    for (const QFileInfo& info : srcDir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
        QString dstItem = QDir(dstPath).filePath(info.fileName());
        if (info.isDir()) {
            if (!CopyDirRecursive(info.absoluteFilePath(), dstItem)) return false;
        } else {
            QFile::remove(dstItem);
            if (!QFile::copy(info.absoluteFilePath(), dstItem)) return false;
        }
    }
    return true;
}

static QString BuildBlankSceneYaml(const QString& sceneName)
{
    return QString(
        "Scene: %1\n"
        "Entities:\n"
        "  - Entity: 1\n"
        "    TagComponent:\n"
        "      Tag: DirectionalSun\n"
        "    TransformComponent:\n"
        "      Translation: [0, 12, 0]\n"
        "      Rotation: [-0.785398, 0.523599, 0]\n"
        "      Scale: [1, 1, 1]\n"
        "    LightComponent:\n"
        "      Type: 0\n"
        "      Color: [1, 0.96, 0.88]\n"
        "      Intensity: 1.4\n"
        "      Range: 50\n"
        "      CastShadows: true\n"
        "  - Entity: 2\n"
        "    TagComponent:\n"
        "      Tag: MainCamera\n"
        "    TransformComponent:\n"
        "      Translation: [0, 4, 12]\n"
        "      Rotation: [-0.24, 0, 0]\n"
        "      Scale: [1, 1, 1]\n"
        "    CameraComponent:\n"
        "      Primary: true\n"
        "      FOV: 55\n"
        "      NearClip: 0.1\n"
        "      FarClip: 1000\n"
        "  - Entity: 3\n"
        "    TagComponent:\n"
        "      Tag: GroundPlane\n"
        "    TransformComponent:\n"
        "      Translation: [0, 0, 0]\n"
        "      Rotation: [0, 0, 0]\n"
        "      Scale: [30, 1, 30]\n"
        "    MeshComponent:\n"
        "      Type: 3\n"
        "      Color: [0.32, 0.36, 0.42, 1]\n"
        "    BoxCollider3DComponent:\n"
        "      HalfSize: [0.5, 0.05, 0.5]\n"
        "      IsTrigger: false\n"
        "      Friction: 0.6\n"
        "      Restitution: 0\n"
    ).arg(sceneName);
}

static QString BuildTerrainSceneYaml(const QString& sceneName)
{
    return QString(
        "Scene: %1\n"
        "Entities:\n"
        "  - Entity: 1\n"
        "    TagComponent:\n"
        "      Tag: WorldTerrain\n"
        "    TransformComponent:\n"
        "      Translation: [-60, 0, -60]\n"
        "      Rotation: [0, 0, 0]\n"
        "      Scale: [1, 1, 1]\n"
        "    TerrainComponent:\n"
        "      Size: 120\n"
        "      HeightScale: 16\n"
        "      Resolution: 96\n"
        "      TextureTiling: 16\n"
        "  - Entity: 2\n"
        "    TagComponent:\n"
        "      Tag: DirectionalSun\n"
        "    TransformComponent:\n"
        "      Translation: [0, 25, 0]\n"
        "      Rotation: [-0.72, 0.62, 0]\n"
        "      Scale: [1, 1, 1]\n"
        "    LightComponent:\n"
        "      Type: 0\n"
        "      Color: [1, 0.96, 0.88]\n"
        "      Intensity: 1.5\n"
        "      Range: 80\n"
        "      CastShadows: true\n"
        "  - Entity: 3\n"
        "    TagComponent:\n"
        "      Tag: Atmosphere\n"
        "    TransformComponent:\n"
        "      Translation: [0, 0, 0]\n"
        "      Rotation: [0, 0, 0]\n"
        "      Scale: [1, 1, 1]\n"
        "    EnvironmentComponent:\n"
        "      AmbientColor: [0.55, 0.72, 0.92]\n"
        "      AmbientIntensity: 0.42\n"
        "      FogEnabled: true\n"
        "      FogColor: [0.65, 0.78, 0.92]\n"
        "      FogDensity: 0.008\n"
        "      Exposure: 1.05\n"
        "  - Entity: 4\n"
        "    TagComponent:\n"
        "      Tag: MainCamera\n"
        "    TransformComponent:\n"
        "      Translation: [0, 14, 28]\n"
        "      Rotation: [-0.34, 0, 0]\n"
        "      Scale: [1, 1, 1]\n"
        "    CameraComponent:\n"
        "      Primary: true\n"
        "      FOV: 58\n"
        "      NearClip: 0.1\n"
        "      FarClip: 1000\n"
    ).arg(sceneName);
}

static QString BuildPhysicsSceneYaml(const QString& sceneName)
{
    return QString(
        "Scene: %1\n"
        "Entities:\n"
        "  - Entity: 1\n"
        "    TagComponent:\n"
        "      Tag: DirectionalSun\n"
        "    TransformComponent:\n"
        "      Translation: [0, 15, 0]\n"
        "      Rotation: [-0.82, 0.52, 0]\n"
        "      Scale: [1, 1, 1]\n"
        "    LightComponent:\n"
        "      Type: 0\n"
        "      Color: [1, 0.97, 0.92]\n"
        "      Intensity: 1.45\n"
        "      Range: 60\n"
        "      CastShadows: true\n"
        "  - Entity: 2\n"
        "    TagComponent:\n"
        "      Tag: MainCamera\n"
        "    TransformComponent:\n"
        "      Translation: [0, 6.5, 16]\n"
        "      Rotation: [-0.32, 0, 0]\n"
        "      Scale: [1, 1, 1]\n"
        "    CameraComponent:\n"
        "      Primary: true\n"
        "      FOV: 55\n"
        "      NearClip: 0.1\n"
        "      FarClip: 1000\n"
        "  - Entity: 3\n"
        "    TagComponent:\n"
        "      Tag: ArenaFloor\n"
        "    TransformComponent:\n"
        "      Translation: [0, 0, 0]\n"
        "      Rotation: [0, 0, 0]\n"
        "      Scale: [28, 0.6, 28]\n"
        "    MeshComponent:\n"
        "      Type: 1\n"
        "      Color: [0.24, 0.28, 0.34, 1]\n"
        "    BoxCollider3DComponent:\n"
        "      HalfSize: [0.5, 0.5, 0.5]\n"
        "      IsTrigger: false\n"
        "      Friction: 0.7\n"
        "      Restitution: 0.1\n"
        "  - Entity: 4\n"
        "    TagComponent:\n"
        "      Tag: Crate_A\n"
        "    TransformComponent:\n"
        "      Translation: [-1.2, 4.5, 0]\n"
        "      Rotation: [0, 0.2, 0]\n"
        "      Scale: [1.4, 1.4, 1.4]\n"
        "    MeshComponent:\n"
        "      Type: 1\n"
        "      Color: [0.88, 0.45, 0.22, 1]\n"
        "    RigidBody3DComponent:\n"
        "      Type: 2\n"
        "      FixedRotation: false\n"
        "    BoxCollider3DComponent:\n"
        "      HalfSize: [0.5, 0.5, 0.5]\n"
        "      IsTrigger: false\n"
        "      Friction: 0.6\n"
        "      Restitution: 0.25\n"
        "  - Entity: 5\n"
        "    TagComponent:\n"
        "      Tag: BouncingSphere\n"
        "    TransformComponent:\n"
        "      Translation: [1.5, 7.5, 0.2]\n"
        "      Rotation: [0, 0, 0]\n"
        "      Scale: [1.3, 1.3, 1.3]\n"
        "    MeshComponent:\n"
        "      Type: 2\n"
        "      Color: [0.20, 0.78, 0.92, 1]\n"
        "    RigidBody3DComponent:\n"
        "      Type: 2\n"
        "      FixedRotation: false\n"
        "    SphereCollider3DComponent:\n"
        "      Radius: 0.5\n"
        "      IsTrigger: false\n"
        "      Friction: 0.3\n"
        "      Restitution: 0.65\n"
    ).arg(sceneName);
}

LauncherWindow::LauncherWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle("Heron Engine - Project Hub");
    resize(1080, 680);
    setMinimumSize(860, 560);

    BuildUI();
    LoadRecentProjectPaths();

    // Auto-register the engine root workspace if it has scenes/project file
    QString engineRoot = FindEngineRoot();
    if (!engineRoot.isEmpty()) {
        RegisterProjectPath(engineRoot);
    }

    RefreshProjects();
}

void LauncherWindow::BuildUI()
{
    QWidget* root = new QWidget(this);
    QHBoxLayout* rootLayout = new QHBoxLayout(root);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // Left Sidebar
    QWidget* sidebar = new QWidget(root);
    sidebar->setFixedWidth(230);
    sidebar->setStyleSheet("background-color: #12151C; border-right: 1px solid #232834;");
    QVBoxLayout* sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(16, 20, 16, 16);
    sideLayout->setSpacing(8);

    QLabel* brand = new QLabel("HERON ENGINE", sidebar);
    brand->setStyleSheet("color: #38BDF8; font-size: 16px; font-weight: 800; letter-spacing: 1.5px;");
    QLabel* subBrand = new QLabel("Project Hub & Launcher", sidebar);
    subBrand->setStyleSheet("color: #9CA3AF; font-size: 11px; margin-bottom: 12px;");
    sideLayout->addWidget(brand);
    sideLayout->addWidget(subBrand);

    auto makeNavBtn = [sidebar](const QString& text) {
        QPushButton* btn = new QPushButton(text, sidebar);
        btn->setCheckable(true);
        btn->setFixedHeight(38);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(
            "QPushButton { text-align: left; padding: 0 14px; border-radius: 6px; "
            "color: #D1D5DB; background: transparent; border: none; font-size: 13px; font-weight: 600; }"
            "QPushButton:hover { background: #1E2430; color: #FFFFFF; }"
            "QPushButton:checked { background: #1D4ED8; color: #FFFFFF; }"
        );
        return btn;
    };

    m_NavProjectsBtn = makeNavBtn("Projects");
    m_NavNewBtn = makeNavBtn("New Project");
    m_NavProjectsBtn->setChecked(true);

    QPushButton* openDiskBtn = new QPushButton("Open From Disk...", sidebar);
    openDiskBtn->setFixedHeight(36);
    openDiskBtn->setCursor(Qt::PointingHandCursor);
    openDiskBtn->setStyleSheet(
        "QPushButton { text-align: left; padding: 0 14px; border-radius: 6px; "
        "color: #93C5FD; background: #172030; border: 1px solid #26354D; font-size: 12px; font-weight: 600; }"
        "QPushButton:hover { background: #1E2D42; }"
    );

    sideLayout->addWidget(m_NavProjectsBtn);
    sideLayout->addWidget(m_NavNewBtn);
    sideLayout->addSpacing(8);
    sideLayout->addWidget(openDiskBtn);
    sideLayout->addStretch(1);

    m_EngineStatusLabel = new QLabel(sidebar);
    m_EngineStatusLabel->setWordWrap(true);
    m_EngineStatusLabel->setStyleSheet("color: #6B7280; font-size: 11px;");
    QString editorExe = FindEditorExecutable();
    QString runtimeExe = FindRuntimeExecutable();
    m_EngineStatusLabel->setText(
        QString("Editor: %1\nRuntime: %2")
            .arg(editorExe.isEmpty() ? "Not found" : "Ready")
            .arg(runtimeExe.isEmpty() ? "Not found" : "Ready")
    );
    sideLayout->addWidget(m_EngineStatusLabel);

    // Main Content Stack
    m_Stack = new QStackedWidget(root);
    m_Stack->setStyleSheet("background-color: #161A22;");
    m_Stack->addWidget(BuildProjectsPage());
    m_Stack->addWidget(BuildNewProjectPage());

    rootLayout->addWidget(sidebar);
    rootLayout->addWidget(m_Stack, 1);
    setCentralWidget(root);

    connect(m_NavProjectsBtn, &QPushButton::clicked, this, [this]() {
        m_NavProjectsBtn->setChecked(true);
        m_NavNewBtn->setChecked(false);
        m_Stack->setCurrentIndex(0);
    });
    connect(m_NavNewBtn, &QPushButton::clicked, this, [this]() {
        m_NavProjectsBtn->setChecked(false);
        m_NavNewBtn->setChecked(true);
        m_Stack->setCurrentIndex(1);
    });
    connect(openDiskBtn, &QPushButton::clicked, this, &LauncherWindow::OnOpenExternalProject);
}

QWidget* LauncherWindow::BuildProjectsPage()
{
    QWidget* page = new QWidget(this);
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 22, 24, 20);
    layout->setSpacing(14);

    // Header
    QHBoxLayout* headerRow = new QHBoxLayout();
    QLabel* title = new QLabel("Projects", page);
    title->setStyleSheet("color: #F3F4F6; font-size: 22px; font-weight: 700;");
    m_ProjectCountLabel = new QLabel("0 projects", page);
    m_ProjectCountLabel->setStyleSheet("color: #9CA3AF; font-size: 12px; padding-left: 8px;");

    QPushButton* newBtn = new QPushButton("+ New Project", page);
    newBtn->setFixedHeight(34);
    newBtn->setCursor(Qt::PointingHandCursor);
    newBtn->setStyleSheet(
        "QPushButton { background: #10B981; color: #052E16; border: none; border-radius: 6px; "
        "padding: 0 14px; font-weight: 700; font-size: 12px; }"
        "QPushButton:hover { background: #34D399; }"
    );

    QPushButton* refreshBtn = new QPushButton("Refresh", page);
    refreshBtn->setFixedHeight(34);
    refreshBtn->setCursor(Qt::PointingHandCursor);
    refreshBtn->setStyleSheet(
        "QPushButton { background: #232834; color: #E5E7EB; border: 1px solid #323949; border-radius: 6px; "
        "padding: 0 12px; font-size: 12px; }"
        "QPushButton:hover { background: #2D3444; }"
    );

    headerRow->addWidget(title);
    headerRow->addWidget(m_ProjectCountLabel);
    headerRow->addStretch(1);
    headerRow->addWidget(refreshBtn);
    headerRow->addWidget(newBtn);
    layout->addLayout(headerRow);

    // Search
    m_SearchEdit = new QLineEdit(page);
    m_SearchEdit->setPlaceholderText("Filter projects by name, template, or path...");
    m_SearchEdit->setClearButtonEnabled(true);
    m_SearchEdit->setFixedHeight(36);
    m_SearchEdit->setStyleSheet(
        "QLineEdit { background: #1D222D; color: #F3F4F6; border: 1px solid #2D3444; "
        "border-radius: 6px; padding: 0 12px; font-size: 13px; }"
        "QLineEdit:focus { border-color: #38BDF8; }"
    );
    layout->addWidget(m_SearchEdit);

    // Cards Scroll Area
    QScrollArea* scroll = new QScrollArea(page);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet("QScrollArea { background: transparent; }");

    m_CardsContainer = new QWidget(scroll);
    m_CardsContainer->setStyleSheet("background: transparent;");
    m_CardsLayout = new QVBoxLayout(m_CardsContainer);
    m_CardsLayout->setContentsMargins(0, 2, 6, 8);
    m_CardsLayout->setSpacing(10);
    m_CardsLayout->addStretch(1);

    scroll->setWidget(m_CardsContainer);
    layout->addWidget(scroll, 1);

    connect(newBtn, &QPushButton::clicked, this, [this]() { m_NavNewBtn->click(); });
    connect(refreshBtn, &QPushButton::clicked, this, &LauncherWindow::RefreshProjects);
    connect(m_SearchEdit, &QLineEdit::textChanged, this, [this]() { RebuildProjectCards(); });

    return page;
}

QWidget* LauncherWindow::BuildNewProjectPage()
{
    QWidget* page = new QWidget(this);
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 22, 24, 20);
    layout->setSpacing(14);

    QLabel* title = new QLabel("Create New Project", page);
    title->setStyleSheet("color: #F3F4F6; font-size: 22px; font-weight: 700;");
    layout->addWidget(title);

    QLabel* sub = new QLabel("Choose a starter template to scaffold scenes, scripts, and assets.", page);
    sub->setStyleSheet("color: #9CA3AF; font-size: 13px;");
    layout->addWidget(sub);

    // Template List
    m_TemplateList = new QListWidget(page);
    m_TemplateList->setFixedHeight(190);
    m_TemplateList->setStyleSheet(
        "QListWidget { background: #1B202A; border: 1px solid #2D3444; border-radius: 8px; padding: 6px; }"
        "QListWidget::item { color: #E5E7EB; padding: 10px 12px; border-radius: 6px; font-size: 13px; font-weight: 600; }"
        "QListWidget::item:hover { background: #232A38; }"
        "QListWidget::item:selected { background: #1D4ED8; color: #FFFFFF; }"
    );

    auto addTpl = [this](const QString& label, const QString& id, const QString& desc) {
        QListWidgetItem* item = new QListWidgetItem(label, m_TemplateList);
        item->setData(Qt::UserRole, id);
        item->setData(Qt::UserRole + 1, desc);
    };

    addTpl("Blank 3D Scene", "blank",
           "Clean starter project with Directional Sun, Shadows, Camera, and Ground Plane.");
    addTpl("3D Terrain World", "terrain",
           "Open landscape starter with TerrainComponent heightmap mesh, atmospheric fog, and sun shadows.");
    addTpl("Physics Sandbox", "physics",
           "3D Box3D rigidbody arena with crates, bouncing sphere, and ground colliders ready to customize.");
    addTpl("Off-Road Rally Showcase", "rally",
           "Full drivable rally game starter with terrain, chase camera modes, checkpoints, boosts, audio, and HUD.");
    addTpl("First-Person Arena Shooter (Heron Strike)", "fps",
           "Wave-based FPS with blaster viewmodel, rail burst, autonomous chasing/shooting bots, health/shield/ammo pickups, and saved bests.");
    addTpl("Forest Ops FPS (3D Assets + Terrain)", "forest_fps",
           "Forested valley FPS with terrain & grass, Melaleuca trees, AK-74M + FPS arms, X Bot character, and autonomous Capsule Enemies.");
    addTpl("3D Action Platformer", "platformer",
           "3rd-person orbit camera, double-jump hero, oscillating platforms, collectible gems, checkpoints, and time-trial save.");
    m_TemplateList->setCurrentRow(0);
    layout->addWidget(m_TemplateList);

    m_TemplateDescLabel = new QLabel(m_TemplateList->currentItem()->data(Qt::UserRole + 1).toString(), page);
    m_TemplateDescLabel->setWordWrap(true);
    m_TemplateDescLabel->setStyleSheet(
        "background: #1B202A; border: 1px solid #262C3A; border-radius: 6px; padding: 10px 12px; color: #93C5FD; font-size: 12px;"
    );
    layout->addWidget(m_TemplateDescLabel);

    // Name & Location inputs
    QLabel* nameLbl = new QLabel("Project Name", page);
    nameLbl->setStyleSheet("color: #D1D5DB; font-size: 12px; font-weight: 600;");
    m_NewNameEdit = new QLineEdit("MyHeronGame", page);
    m_NewNameEdit->setFixedHeight(36);
    m_NewNameEdit->setStyleSheet(
        "QLineEdit { background: #1D222D; color: #F3F4F6; border: 1px solid #2D3444; border-radius: 6px; padding: 0 12px; }"
    );

    QLabel* locLbl = new QLabel("Location", page);
    locLbl->setStyleSheet("color: #D1D5DB; font-size: 12px; font-weight: 600;");
    QHBoxLayout* locRow = new QHBoxLayout();
    QString defaultBase = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (defaultBase.isEmpty()) defaultBase = QDir::homePath();
    m_NewLocationEdit = new QLineEdit(QDir(defaultBase).filePath("HeronProjects"), page);
    m_NewLocationEdit->setFixedHeight(36);
    m_NewLocationEdit->setStyleSheet(
        "QLineEdit { background: #1D222D; color: #F3F4F6; border: 1px solid #2D3444; border-radius: 6px; padding: 0 12px; }"
    );
    QPushButton* browseBtn = new QPushButton("Browse...", page);
    browseBtn->setFixedHeight(36);
    browseBtn->setCursor(Qt::PointingHandCursor);
    locRow->addWidget(m_NewLocationEdit, 1);
    locRow->addWidget(browseBtn);

    layout->addWidget(nameLbl);
    layout->addWidget(m_NewNameEdit);
    layout->addWidget(locLbl);
    layout->addLayout(locRow);
    layout->addStretch(1);

    // Action row
    QHBoxLayout* actionRow = new QHBoxLayout();
    actionRow->addStretch(1);
    QPushButton* cancelBtn = new QPushButton("Back to Projects", page);
    cancelBtn->setFixedHeight(38);
    QPushButton* createBtn = new QPushButton("Create & Open in Editor", page);
    createBtn->setFixedHeight(38);
    createBtn->setCursor(Qt::PointingHandCursor);
    createBtn->setStyleSheet(
        "QPushButton { background: #10B981; color: #052E16; border: none; border-radius: 6px; "
        "padding: 0 18px; font-weight: 700; font-size: 13px; }"
        "QPushButton:hover { background: #34D399; }"
    );
    actionRow->addWidget(cancelBtn);
    actionRow->addWidget(createBtn);
    layout->addLayout(actionRow);

    connect(m_TemplateList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* cur, QListWidgetItem*) {
        if (cur && m_TemplateDescLabel) {
            m_TemplateDescLabel->setText(cur->data(Qt::UserRole + 1).toString());
        }
    });
    connect(browseBtn, &QPushButton::clicked, this, &LauncherWindow::OnBrowseCreateLocation);
    connect(cancelBtn, &QPushButton::clicked, this, [this]() { m_NavProjectsBtn->click(); });
    connect(createBtn, &QPushButton::clicked, this, &LauncherWindow::OnCreateProjectClicked);

    return page;
}

QString LauncherWindow::FindEngineRoot() const
{
    QDir dir(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 6; ++i) {
        if (dir.exists("assets") && (dir.exists("HeronEditor") || dir.exists("project.heronproj"))) {
            return dir.absolutePath();
        }
        if (!dir.cdUp()) break;
    }
    if (QDir::current().exists("assets") && QDir::current().exists("HeronEditor")) {
        return QDir::currentPath();
    }
    return {};
}

QString LauncherWindow::FindEditorExecutable() const
{
    QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        QDir(appDir).filePath("HeronEditor.exe"),
        QDir(appDir).filePath("../HeronEditor/HeronEditor.exe")
    };
    for (const QString& c : candidates) {
        if (QFile::exists(c)) return QFileInfo(c).absoluteFilePath();
    }
    return {};
}

QString LauncherWindow::FindRuntimeExecutable() const
{
    QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        QDir(appDir).filePath("HeronRuntime.exe"),
        QDir(appDir).filePath("../HeronRuntime/HeronRuntime.exe")
    };
    for (const QString& c : candidates) {
        if (QFile::exists(c)) return QFileInfo(c).absoluteFilePath();
    }
    return {};
}

QString LauncherWindow::RecentProjectsFilePath() const
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (base.isEmpty()) base = QDir::homePath();
    QDir dir(base);
    dir.mkpath(".");
    return dir.filePath("recent_projects.json");
}

void LauncherWindow::LoadRecentProjectPaths()
{
    m_RecentPaths.clear();
    QFile f(RecentProjectsFilePath());
    if (!f.open(QIODevice::ReadOnly)) return;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return;
    QJsonArray arr = doc.object().value("projects").toArray();
    for (const QJsonValue& v : arr) {
        QString p = QDir::cleanPath(v.toString());
        if (!p.isEmpty() && !m_RecentPaths.contains(p)) {
            m_RecentPaths.append(p);
        }
    }
}

void LauncherWindow::SaveRecentProjectPaths() const
{
    QJsonArray arr;
    for (const QString& p : m_RecentPaths) arr.append(p);
    QJsonObject obj;
    obj["projects"] = arr;
    QFile f(RecentProjectsFilePath());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
    }
}

void LauncherWindow::RegisterProjectPath(const QString& dirPath)
{
    QString clean = QDir::cleanPath(QDir(dirPath).absolutePath());
    m_RecentPaths.removeAll(clean);
    m_RecentPaths.prepend(clean);
    SaveRecentProjectPaths();
}

void LauncherWindow::UnregisterProjectPath(const QString& dirPath)
{
    QString clean = QDir::cleanPath(QDir(dirPath).absolutePath());
    m_RecentPaths.removeAll(clean);
    SaveRecentProjectPaths();
    RefreshProjects();
}

HeronProjectEntry LauncherWindow::InspectProject(const QString& dirPath) const
{
    HeronProjectEntry entry;
    QDir dir(dirPath);
    if (!dir.exists()) return entry;

    entry.path = QDir::cleanPath(dir.absolutePath());
    entry.name = dir.dirName();

    // Collect scenes in essentials/ and assets/scenes/
    auto scanFolder = [&dir, &entry](const QString& rel) {
        QDir sub(dir.filePath(rel));
        if (!sub.exists()) return;
        for (const QString& f : sub.entryList(QStringList{ "*.heron" }, QDir::Files, QDir::Name)) {
            entry.scenes.append(rel + "/" + f);
        }
    };
    scanFolder("essentials");
    scanFolder("assets/scenes");

    QString projFile = dir.filePath("project.heronproj");
    if (QFile::exists(projFile)) {
        QFile f(projFile);
        if (f.open(QIODevice::ReadOnly)) {
            QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
            if (doc.isObject()) {
                QJsonObject obj = doc.object();
                if (!obj.value("name").toString().isEmpty()) entry.name = obj.value("name").toString();
                if (!obj.value("template").toString().isEmpty()) entry.templateName = obj.value("template").toString();
                entry.defaultScene = obj.value("defaultScene").toString();
                entry.lastOpened = obj.value("lastOpened").toString();
            }
        }
    }

    if (entry.defaultScene.isEmpty() && !entry.scenes.isEmpty()) {
        entry.defaultScene = entry.scenes.first();
    }
    if (entry.lastOpened.isEmpty()) {
        entry.lastOpened = QFileInfo(entry.path).lastModified().toString("yyyy-MM-dd HH:mm");
    }

    entry.valid = dir.exists("assets") || !entry.scenes.isEmpty() || QFile::exists(projFile);
    return entry;
}

void LauncherWindow::RefreshProjects()
{
    m_Projects.clear();
    for (const QString& path : m_RecentPaths) {
        HeronProjectEntry e = InspectProject(path);
        if (e.valid) m_Projects.append(e);
    }
    RebuildProjectCards();
}

void LauncherWindow::RebuildProjectCards()
{
    while (m_CardsLayout->count() > 1) {
        QLayoutItem* item = m_CardsLayout->takeAt(0);
        if (item->widget()) item->widget()->deleteLater();
        delete item;
    }

    QString filter = m_SearchEdit ? m_SearchEdit->text().trimmed().toLower() : QString();
    int visibleCount = 0;

    for (const HeronProjectEntry& proj : m_Projects) {
        if (!filter.isEmpty()) {
            bool match = proj.name.toLower().contains(filter) ||
                         proj.path.toLower().contains(filter) ||
                         proj.templateName.toLower().contains(filter);
            if (!match) continue;
        }
        ++visibleCount;

        QFrame* card = new QFrame(m_CardsContainer);
        card->setStyleSheet(
            "QFrame { background: #1D222C; border: 1px solid #2B3240; border-radius: 8px; }"
            "QFrame:hover { border-color: #3B82F6; }"
        );
        QHBoxLayout* cardLayout = new QHBoxLayout(card);
        cardLayout->setContentsMargins(16, 14, 16, 14);
        cardLayout->setSpacing(14);

        // Info column
        QVBoxLayout* infoCol = new QVBoxLayout();
        infoCol->setSpacing(4);

        QHBoxLayout* titleRow = new QHBoxLayout();
        QLabel* nameLbl = new QLabel(proj.name, card);
        nameLbl->setStyleSheet("color: #F9FAFB; font-size: 15px; font-weight: 700; border: none;");
        QLabel* tplBadge = new QLabel(proj.templateName, card);
        tplBadge->setStyleSheet(
            "color: #38BDF8; background: #0C2538; border: 1px solid #164E63; "
            "border-radius: 4px; padding: 1px 8px; font-size: 11px; font-weight: 600;"
        );
        titleRow->addWidget(nameLbl);
        titleRow->addWidget(tplBadge);
        titleRow->addStretch(1);

        QLabel* pathLbl = new QLabel(proj.path, card);
        pathLbl->setStyleSheet("color: #9CA3AF; font-size: 12px; border: none;");
        QLabel* metaLbl = new QLabel(
            QString("%1 scene(s)  |  Last opened: %2").arg(proj.scenes.size()).arg(proj.lastOpened), card
        );
        metaLbl->setStyleSheet("color: #6B7280; font-size: 11px; border: none;");

        infoCol->addLayout(titleRow);
        infoCol->addWidget(pathLbl);
        infoCol->addWidget(metaLbl);

        // Scene selector + actions
        QVBoxLayout* rightCol = new QVBoxLayout();
        rightCol->setSpacing(8);

        QComboBox* sceneCombo = new QComboBox(card);
        sceneCombo->setMinimumWidth(220);
        sceneCombo->setFixedHeight(30);
        sceneCombo->setStyleSheet(
            "QComboBox { background: #141820; color: #E5E7EB; border: 1px solid #2E3545; border-radius: 5px; padding: 0 8px; }"
        );
        if (proj.scenes.isEmpty()) {
            sceneCombo->addItem("(New Empty Scene)", QString());
        } else {
            for (const QString& sc : proj.scenes) {
                sceneCombo->addItem(sc, sc);
            }
            int idx = sceneCombo->findData(proj.defaultScene);
            if (idx >= 0) sceneCombo->setCurrentIndex(idx);
        }

        QHBoxLayout* btnRow = new QHBoxLayout();
        btnRow->setSpacing(6);

        QPushButton* playBtn = new QPushButton("Play", card);
        playBtn->setFixedHeight(32);
        playBtn->setCursor(Qt::PointingHandCursor);
        playBtn->setEnabled(!proj.scenes.isEmpty() && !FindRuntimeExecutable().isEmpty());
        playBtn->setStyleSheet(
            "QPushButton { background: #1F2937; color: #34D399; border: 1px solid #065F46; border-radius: 5px; "
            "padding: 0 12px; font-weight: 700; font-size: 12px; }"
            "QPushButton:hover { background: #064E3B; }"
            "QPushButton:disabled { color: #4B5563; border-color: #2B3240; }"
        );

        QPushButton* openBtn = new QPushButton("Open Editor", card);
        openBtn->setFixedHeight(32);
        openBtn->setCursor(Qt::PointingHandCursor);
        openBtn->setStyleSheet(
            "QPushButton { background: #2563EB; color: #FFFFFF; border: none; border-radius: 5px; "
            "padding: 0 14px; font-weight: 700; font-size: 12px; }"
            "QPushButton:hover { background: #3B82F6; }"
        );

        QPushButton* folderBtn = new QPushButton("Folder", card);
        folderBtn->setFixedHeight(32);
        folderBtn->setCursor(Qt::PointingHandCursor);
        folderBtn->setStyleSheet(
            "QPushButton { background: #232834; color: #D1D5DB; border: 1px solid #323949; border-radius: 5px; padding: 0 10px; font-size: 12px; }"
            "QPushButton:hover { background: #2D3444; }"
        );

        QPushButton* removeBtn = new QPushButton("Remove", card);
        removeBtn->setFixedHeight(32);
        removeBtn->setCursor(Qt::PointingHandCursor);
        removeBtn->setStyleSheet(
            "QPushButton { background: #232834; color: #F87171; border: 1px solid #323949; border-radius: 5px; padding: 0 10px; font-size: 12px; }"
            "QPushButton:hover { background: #3F1D1D; }"
        );

        btnRow->addWidget(playBtn);
        btnRow->addWidget(openBtn);
        btnRow->addWidget(folderBtn);
        btnRow->addWidget(removeBtn);

        rightCol->addWidget(sceneCombo);
        rightCol->addLayout(btnRow);

        cardLayout->addLayout(infoCol, 1);
        cardLayout->addLayout(rightCol);

        m_CardsLayout->insertWidget(m_CardsLayout->count() - 1, card);

        QString projPath = proj.path;
        connect(openBtn, &QPushButton::clicked, this, [this, projPath, sceneCombo]() {
            LaunchEditorForProject(projPath, sceneCombo->currentData().toString());
        });
        connect(playBtn, &QPushButton::clicked, this, [this, projPath, sceneCombo]() {
            LaunchRuntimeForProject(projPath, sceneCombo->currentData().toString());
        });
        connect(folderBtn, &QPushButton::clicked, this, [projPath]() {
            QDesktopServices::openUrl(QUrl::fromLocalFile(projPath));
        });
        connect(removeBtn, &QPushButton::clicked, this, [this, projPath]() {
            UnregisterProjectPath(projPath);
        });
    }

    if (visibleCount == 0) {
        QLabel* emptyLbl = new QLabel("No projects found. Click '+ New Project' or 'Open From Disk...' to get started.", m_CardsContainer);
        emptyLbl->setStyleSheet("color: #6B7280; padding: 28px; font-size: 13px;");
        emptyLbl->setAlignment(Qt::AlignCenter);
        m_CardsLayout->insertWidget(0, emptyLbl);
    }

    if (m_ProjectCountLabel) {
        m_ProjectCountLabel->setText(QString("%1 project%2").arg(visibleCount).arg(visibleCount == 1 ? "" : "s"));
    }
}

void LauncherWindow::OnOpenExternalProject()
{
    QString dir = QFileDialog::getExistingDirectory(this, "Select Heron Project Folder", QDir::homePath());
    if (dir.isEmpty()) return;

    HeronProjectEntry entry = InspectProject(dir);
    if (!entry.valid) {
        auto ans = QMessageBox::question(
            this,
            "Initialize Project",
            "This folder does not contain a Heron project yet. Initialize it as a Heron project?"
        );
        if (ans != QMessageBox::Yes) return;

        QDir d(dir);
        d.mkpath("assets/scenes");
        d.mkpath("essentials");
        QFile sceneFile(d.filePath("essentials/main.heron"));
        if (!sceneFile.exists() && sceneFile.open(QIODevice::WriteOnly)) {
            sceneFile.write(BuildBlankSceneYaml(d.dirName()).toUtf8());
        }
        QJsonObject meta;
        meta["name"] = d.dirName();
        meta["engine"] = "Heron Engine";
        meta["version"] = "1.0";
        meta["defaultScene"] = "essentials/main.heron";
        meta["template"] = "Custom";
        meta["lastOpened"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
        QFile pf(d.filePath("project.heronproj"));
        if (pf.open(QIODevice::WriteOnly)) {
            pf.write(QJsonDocument(meta).toJson(QJsonDocument::Indented));
        }
    }

    RegisterProjectPath(dir);
    RefreshProjects();
    m_NavProjectsBtn->click();
}

void LauncherWindow::OnBrowseCreateLocation()
{
    QString dir = QFileDialog::getExistingDirectory(this, "Choose Projects Parent Folder", m_NewLocationEdit->text());
    if (!dir.isEmpty()) {
        m_NewLocationEdit->setText(dir);
    }
}

bool LauncherWindow::CreateProjectFromTemplate(const QString& parentDir,
                                               const QString& projectName,
                                               const QString& templateId,
                                               QString& outError)
{
    QDir parent(parentDir);
    if (!parent.exists() && !parent.mkpath(".")) {
        outError = "Could not create parent directory.";
        return false;
    }
    if (parent.exists(projectName)) {
        outError = "A folder with that project name already exists.";
        return false;
    }
    if (!parent.mkdir(projectName)) {
        outError = "Failed to create project directory.";
        return false;
    }

    QDir projDir(parent.filePath(projectName));
    projDir.mkpath("assets/scenes");
    projDir.mkpath("assets/scripts");
    projDir.mkpath("assets/textures");
    projDir.mkpath("assets/audio");
    projDir.mkpath("assets/prefabs");
    projDir.mkpath("essentials");

    QString defaultSceneRel = "assets/scenes/Main.heron";
    QString templateTitle = "Blank";

    if (templateId == "rally") {
        templateTitle = "Off-Road Rally";
        defaultSceneRel = "assets/scenes/RallyGame.heron";
        QString engineRoot = FindEngineRoot();
        QDir engineAssets(QDir(engineRoot).filePath("assets"));
        if (engineRoot.isEmpty() || !engineAssets.exists("scenes/RallyGame.heron")) {
            outError = "Engine Rally showcase assets not found to clone.";
            return false;
        }
        QFile::copy(engineAssets.filePath("scenes/RallyGame.heron"), projDir.filePath("assets/scenes/RallyGame.heron"));
        CopyDirRecursive(engineAssets.filePath("scripts"), projDir.filePath("assets/scripts"));
        CopyDirRecursive(engineAssets.filePath("textures"), projDir.filePath("assets/textures"));
        CopyDirRecursive(engineAssets.filePath("audio"), projDir.filePath("assets/audio"));
    } else if (templateId == "fps") {
        templateTitle = "Heron Strike FPS";
        defaultSceneRel = "assets/scenes/FPSGame.heron";
        QString engineRoot = FindEngineRoot();
        QDir engineAssets(QDir(engineRoot).filePath("assets"));
        if (engineRoot.isEmpty() || !engineAssets.exists("scenes/FPSGame.heron")) {
            outError = "Engine FPS Game assets not found to clone.";
            return false;
        }
        QFile::copy(engineAssets.filePath("scenes/FPSGame.heron"), projDir.filePath("assets/scenes/FPSGame.heron"));
        QFile::copy(engineAssets.filePath("scripts/fps_player.lua"), projDir.filePath("assets/scripts/fps_player.lua"));
        QFile::copy(engineAssets.filePath("scripts/fps_enemy.lua"), projDir.filePath("assets/scripts/fps_enemy.lua"));
        for (const QString& wav : { "blaster.wav", "rail.wav", "checkpoint.wav", "enemy_shot.wav", "damage.wav", "gem.wav", "wave_clear.wav" }) {
            QFile::copy(engineAssets.filePath("audio/" + wav), projDir.filePath("assets/audio/" + wav));
        }
    } else if (templateId == "forest_fps") {
        templateTitle = "Forest Ops FPS";
        defaultSceneRel = "assets/scenes/ForestFPS.heron";
        QString engineRoot = FindEngineRoot();
        QDir engineAssets(QDir(engineRoot).filePath("assets"));
        if (engineRoot.isEmpty() || !engineAssets.exists("scenes/ForestFPS.heron")) {
            outError = "Engine ForestFPS assets not found to clone.";
            return false;
        }
        QFile::copy(engineAssets.filePath("scenes/ForestFPS.heron"), projDir.filePath("assets/scenes/ForestFPS.heron"));
        CopyDirRecursive(engineAssets.filePath("models"), projDir.filePath("assets/models"));
        CopyDirRecursive(engineAssets.filePath("textures"), projDir.filePath("assets/textures"));
        CopyDirRecursive(engineAssets.filePath("audio"), projDir.filePath("assets/audio"));
        QFile::copy(engineAssets.filePath("scripts/fps_forest_player.lua"), projDir.filePath("assets/scripts/fps_forest_player.lua"));
        QFile::copy(engineAssets.filePath("scripts/fps_forest_enemy.lua"), projDir.filePath("assets/scripts/fps_forest_enemy.lua"));
    } else if (templateId == "platformer") {
        templateTitle = "3D Platformer";
        defaultSceneRel = "assets/scenes/PlatformerGame.heron";
        QString engineRoot = FindEngineRoot();
        QDir engineAssets(QDir(engineRoot).filePath("assets"));
        if (engineRoot.isEmpty() || !engineAssets.exists("scenes/PlatformerGame.heron")) {
            outError = "Engine Platformer assets not found to clone.";
            return false;
        }
        QFile::copy(engineAssets.filePath("scenes/PlatformerGame.heron"), projDir.filePath("assets/scenes/PlatformerGame.heron"));
        QFile::copy(engineAssets.filePath("scripts/platformer_controller.lua"), projDir.filePath("assets/scripts/platformer_controller.lua"));
        QFile::copy(engineAssets.filePath("scripts/moving_platform.lua"), projDir.filePath("assets/scripts/moving_platform.lua"));
        QFile::copy(engineAssets.filePath("audio/gem.wav"), projDir.filePath("assets/audio/gem.wav"));
        QFile::copy(engineAssets.filePath("audio/checkpoint.wav"), projDir.filePath("assets/audio/checkpoint.wav"));
    } else if (templateId == "terrain") {
        templateTitle = "3D Terrain";
        QFile f(projDir.filePath(defaultSceneRel));
        if (f.open(QIODevice::WriteOnly)) f.write(BuildTerrainSceneYaml(projectName).toUtf8());
    } else if (templateId == "physics") {
        templateTitle = "Physics Sandbox";
        QFile f(projDir.filePath(defaultSceneRel));
        if (f.open(QIODevice::WriteOnly)) f.write(BuildPhysicsSceneYaml(projectName).toUtf8());
    } else {
        templateTitle = "Blank";
        QFile f(projDir.filePath(defaultSceneRel));
        if (f.open(QIODevice::WriteOnly)) f.write(BuildBlankSceneYaml(projectName).toUtf8());
    }

    QJsonObject meta;
    meta["name"] = projectName;
    meta["engine"] = "Heron Engine";
    meta["version"] = "1.0";
    meta["defaultScene"] = defaultSceneRel;
    meta["template"] = templateTitle;
    meta["lastOpened"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

    QFile pf(projDir.filePath("project.heronproj"));
    if (pf.open(QIODevice::WriteOnly)) {
        pf.write(QJsonDocument(meta).toJson(QJsonDocument::Indented));
    }

    return true;
}

void LauncherWindow::OnCreateProjectClicked()
{
    QString name = m_NewNameEdit->text().trimmed();
    QString loc = m_NewLocationEdit->text().trimmed();
    if (name.isEmpty() || loc.isEmpty()) {
        QMessageBox::warning(this, "Invalid Input", "Please enter both a Project Name and Location.");
        return;
    }

    QString tplId = "blank";
    if (m_TemplateList && m_TemplateList->currentItem()) {
        tplId = m_TemplateList->currentItem()->data(Qt::UserRole).toString();
    }

    QString err;
    if (!CreateProjectFromTemplate(loc, name, tplId, err)) {
        QMessageBox::critical(this, "Create Project Failed", err);
        return;
    }

    QString createdDir = QDir(loc).filePath(name);
    RegisterProjectPath(createdDir);
    RefreshProjects();
    m_NavProjectsBtn->click();

    HeronProjectEntry entry = InspectProject(createdDir);
    LaunchEditorForProject(createdDir, entry.defaultScene);
}

void LauncherWindow::LaunchEditorForProject(const QString& projectDir, const QString& scenePath)
{
    QString editorExe = FindEditorExecutable();
    if (editorExe.isEmpty()) {
        QMessageBox::critical(this, "Launch Failed", "Could not locate HeronEditor.exe.");
        return;
    }

    // Update defaultScene / lastOpened in project.heronproj
    QString projFilePath = QDir(projectDir).filePath("project.heronproj");
    if (QFile::exists(projFilePath)) {
        QFile f(projFilePath);
        if (f.open(QIODevice::ReadOnly)) {
            QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
            f.close();
            if (doc.isObject()) {
                QJsonObject obj = doc.object();
                if (!scenePath.isEmpty()) obj["defaultScene"] = scenePath;
                obj["lastOpened"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
                if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                    f.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
                }
            }
        }
    }

    RegisterProjectPath(projectDir);
    RefreshProjects();

    QStringList args = { "--project", projectDir };
    if (!scenePath.isEmpty()) {
        args << "--scene" << scenePath;
    }
    if (!QProcess::startDetached(editorExe, args, projectDir)) {
        QMessageBox::critical(this, "Launch Failed", "Failed to start HeronEditor.exe.");
    }
}

void LauncherWindow::LaunchRuntimeForProject(const QString& projectDir, const QString& scenePath)
{
    QString runtimeExe = FindRuntimeExecutable();
    if (runtimeExe.isEmpty()) {
        QMessageBox::critical(this, "Launch Failed", "Could not locate HeronRuntime.exe.");
        return;
    }

    QStringList args;
    if (!scenePath.isEmpty()) {
        args << "--scene" << scenePath;
    }
    if (!QProcess::startDetached(runtimeExe, args, projectDir)) {
        QMessageBox::critical(this, "Launch Failed", "Failed to start HeronRuntime.exe.");
    }
}
