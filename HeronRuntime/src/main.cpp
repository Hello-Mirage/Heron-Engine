#include <QApplication>
#include <QMainWindow>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QMessageBox>
#include <QShortcut>
#include <QKeySequence>
#include <windows.h>

#include <Heron/Core/Log.h>
#include <Heron/Audio/AudioSystem.h>
#include <Heron/Scene/Scene.h>
#include <Heron/Scene/SceneSerializer.h>
#include "ViewportWidget.h"

struct RuntimeConfig {
    QString Title = "Heron Game";
    QString ScenePath;
    int Width = 1280;
    int Height = 720;
};

static RuntimeConfig LoadConfig(const QString& appDir, int argc, char* argv[])
{
    RuntimeConfig cfg;
    QString cfgPath = QDir(appDir).filePath("heron_game.cfg");
    if (QFile::exists(cfgPath)) {
        QFile f(cfgPath);
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream in(&f);
            while (!in.atEnd()) {
                QString line = in.readLine().trimmed();
                if (line.isEmpty() || line.startsWith('#')) continue;
                int eq = line.indexOf('=');
                if (eq <= 0) continue;
                QString key = line.left(eq).trimmed().toLower();
                QString val = line.mid(eq + 1).trimmed();
                if (key == "title") cfg.Title = val;
                else if (key == "scene") cfg.ScenePath = val;
                else if (key == "width") cfg.Width = std::max(320, val.toInt());
                else if (key == "height") cfg.Height = std::max(240, val.toInt());
            }
        }
    }

    for (int i = 1; i + 1 < argc; ++i) {
        if (QString::fromLocal8Bit(argv[i]) == "--scene") {
            cfg.ScenePath = QString::fromLocal8Bit(argv[i + 1]);
        }
    }

    if (cfg.ScenePath.isEmpty()) {
        const QStringList candidates = {
            QDir(appDir).filePath("main.heron"),
            QDir(appDir).filePath("essentials/main.heron"),
            QDir(appDir).filePath("assets/scenes/main.heron"),
            "main.heron",
            "essentials/main.heron"
        };
        for (const QString& c : candidates) {
            if (QFile::exists(c)) {
                cfg.ScenePath = c;
                break;
            }
        }
    } else if (!QFileInfo(cfg.ScenePath).isAbsolute()) {
        QString localCandidate = QDir(appDir).filePath(cfg.ScenePath);
        if (QFile::exists(localCandidate)) cfg.ScenePath = localCandidate;
    }

    return cfg;
}

int main(int argc, char* argv[])
{
    Heron::Log::Init();
    QApplication app(argc, argv);

    QString appDir = QCoreApplication::applicationDirPath();
    if (QDir(appDir).exists("assets") || QFile::exists(QDir(appDir).filePath("main.heron")) || QFile::exists(QDir(appDir).filePath("heron_game.cfg"))) {
        QDir::setCurrent(appDir);
    } else if (!QDir::current().exists("assets")) {
        QDir dir(appDir);
        for (int i = 0; i < 6; ++i) {
            if (dir.exists("assets")) {
                QDir::setCurrent(dir.absolutePath());
                break;
            }
            if (!dir.cdUp()) break;
        }
    }

    RuntimeConfig cfg = LoadConfig(appDir, argc, argv);

    HMODULE gameDll = nullptr;
    QString dllPath = QDir(appDir).filePath("GameProject.dll");
    if (QFile::exists(dllPath)) {
        gameDll = LoadLibraryA(dllPath.toStdString().c_str());
        if (gameDll) {
            typedef void(*InitGameFn)();
            auto initFn = (InitGameFn)GetProcAddress(gameDll, "InitializeGame");
            if (initFn) initFn();
        }
    }

    Heron::AudioSystem::Init();

    QMainWindow window;
    window.setWindowTitle(cfg.Title);
    window.resize(cfg.Width, cfg.Height);

    ViewportWidget* viewport = new ViewportWidget(&window);
    window.setCentralWidget(viewport);

    auto scene = Heron::CreateRef<Heron::Scene>();
    if (!cfg.ScenePath.isEmpty() && QFile::exists(cfg.ScenePath)) {
        Heron::SceneSerializer serializer(scene);
        serializer.Deserialize(cfg.ScenePath.toStdString());
    }

    viewport->SetScene(scene);
    viewport->SetViewMode(ViewportWidget::ViewMode::Game);
    viewport->SetGizmoMode(ViewportWidget::GizmoMode::None);
    viewport->SetSceneState(ViewportWidget::SceneState::Play);

    window.show();
    QShortcut* fsShortcut = new QShortcut(QKeySequence(Qt::Key_F11), &window);
    QObject::connect(fsShortcut, &QShortcut::activated, &window, [&window]() {
        if (window.isFullScreen()) window.showNormal();
        else window.showFullScreen();
    });
    int ret = app.exec();

    viewport->SetSceneState(ViewportWidget::SceneState::Edit);
    Heron::AudioSystem::Shutdown();
    if (gameDll) FreeLibrary(gameDll);
    return ret;
}
