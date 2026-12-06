#pragma once

#include <QWidget>
#include <QListWidget>
#include <QString>

class QFileSystemModel;
class QTreeView;
class QLineEdit;
class QLabel;
class QPushButton;
class QFileSystemWatcher;

class AssetGridWidget : public QListWidget {
    Q_OBJECT
public:
    explicit AssetGridWidget(QWidget* parent = nullptr);

protected:
    QMimeData* mimeData(const QList<QListWidgetItem*>& items) const override;
    QStringList mimeTypes() const override;
};

class ContentBrowserPanel : public QWidget {
    Q_OBJECT
public:
    explicit ContentBrowserPanel(QWidget* parent = nullptr);

    void SetRootPath(const QString& rootPath);
    QString GetRootPath() const { return m_RootPath; }
    QString GetCurrentDirectory() const { return m_CurrentDir; }
    void Refresh();

signals:
    void SceneActivated(const QString& filePath);
    void PrefabActivated(const QString& filePath);

private slots:
    void OnUpClicked();
    void OnAssetsClicked();
    void OnNewFolderClicked();
    void OnNewScriptClicked();
    void OnSearchChanged(const QString& text);
    void OnTreeClicked(const QModelIndex& index);
    void OnItemDoubleClicked(QListWidgetItem* item);
    void ShowContextMenu(const QPoint& pos);

private:
    void NavigateTo(const QString& dirPath);
    void PopulateGrid();
    QIcon CreateAssetIcon(const QString& filePath, bool isDir) const;

    QString m_RootPath;
    QString m_CurrentDir;
    QString m_FilterText;

    QPushButton* m_UpBtn;
    QPushButton* m_AssetsBtn;
    QPushButton* m_NewFolderBtn;
    QPushButton* m_NewScriptBtn;
    QPushButton* m_RefreshBtn;
    QLabel* m_PathLabel;
    QLineEdit* m_SearchEdit;

    QFileSystemModel* m_DirModel;
    QTreeView* m_DirTree;
    AssetGridWidget* m_Grid;
    QFileSystemWatcher* m_Watcher;
};
