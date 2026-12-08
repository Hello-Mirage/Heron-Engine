#pragma once

#include <QMainWindow>
#include <QStringList>
#include <QVector>

class QStackedWidget;
class QVBoxLayout;
class QLineEdit;
class QLabel;
class QPushButton;
class QListWidget;

struct HeronProjectEntry
{
    QString name;
    QString path;
    QString templateName = "Custom";
    QString defaultScene;
    QString lastOpened;
    QStringList scenes;
    bool valid = false;
};

class LauncherWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit LauncherWindow(QWidget* parent = nullptr);
    ~LauncherWindow() override = default;

private slots:
    void RefreshProjects();
    void OnOpenExternalProject();
    void OnBrowseCreateLocation();
    void OnCreateProjectClicked();

private:
    void BuildUI();
    QWidget* BuildProjectsPage();
    QWidget* BuildNewProjectPage();
    void RebuildProjectCards();

    QString FindEngineRoot() const;
    QString FindEditorExecutable() const;
    QString FindRuntimeExecutable() const;
    QString RecentProjectsFilePath() const;

    void LoadRecentProjectPaths();
    void SaveRecentProjectPaths() const;
    void RegisterProjectPath(const QString& dirPath);
    void UnregisterProjectPath(const QString& dirPath);
    HeronProjectEntry InspectProject(const QString& dirPath) const;

    void LaunchEditorForProject(const QString& projectDir, const QString& scenePath);
    void LaunchRuntimeForProject(const QString& projectDir, const QString& scenePath);

    bool CreateProjectFromTemplate(const QString& parentDir,
                                   const QString& projectName,
                                   const QString& templateId,
                                   QString& outError);

    QStringList m_RecentPaths;
    QVector<HeronProjectEntry> m_Projects;

    // Navigation & pages
    QStackedWidget* m_Stack = nullptr;
    QPushButton* m_NavProjectsBtn = nullptr;
    QPushButton* m_NavNewBtn = nullptr;
    QLabel* m_EngineStatusLabel = nullptr;

    // Projects page
    QLineEdit* m_SearchEdit = nullptr;
    QWidget* m_CardsContainer = nullptr;
    QVBoxLayout* m_CardsLayout = nullptr;
    QLabel* m_ProjectCountLabel = nullptr;

    // New Project page
    QLineEdit* m_NewNameEdit = nullptr;
    QLineEdit* m_NewLocationEdit = nullptr;
    QListWidget* m_TemplateList = nullptr;
    QLabel* m_TemplateDescLabel = nullptr;
};
