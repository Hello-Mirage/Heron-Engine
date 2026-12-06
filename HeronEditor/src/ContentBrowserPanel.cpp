#include "ContentBrowserPanel.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QTreeView>
#include <QFileSystemModel>
#include <QFileSystemWatcher>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>
#include <QMenu>
#include <QInputDialog>
#include <QMessageBox>
#include <QDesktopServices>
#include <QMimeData>
#include <QUrl>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QTextStream>
#include <QPainter>
#include <QPixmap>
#include <QPixmapCache>
#include <QProcess>
#include <QCoreApplication>

AssetGridWidget::AssetGridWidget(QWidget* parent)
    : QListWidget(parent)
{
    setViewMode(QListView::IconMode);
    setResizeMode(QListView::Adjust);
    setMovement(QListView::Static);
    setWrapping(true);
    setWordWrap(true);
    setIconSize(QSize(44, 44));
    setGridSize(QSize(92, 88));
    setSpacing(6);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setDragEnabled(true);
    setDragDropMode(QAbstractItemView::DragOnly);
    setDefaultDropAction(Qt::CopyAction);
    setContextMenuPolicy(Qt::CustomContextMenu);
    setStyleSheet(
        "QListWidget { background: #14171D; border: none; padding: 6px; }"
        "QListWidget::item { color: #E5E7EB; border-radius: 6px; padding: 4px; }"
        "QListWidget::item:hover { background: #1F242E; }"
        "QListWidget::item:selected { background: #264F78; color: #FFFFFF; }"
    );
}

QStringList AssetGridWidget::mimeTypes() const
{
    return { "text/uri-list" };
}

QMimeData* AssetGridWidget::mimeData(const QList<QListWidgetItem*>& items) const
{
    QMimeData* data = new QMimeData();
    QList<QUrl> urls;
    for (QListWidgetItem* item : items) {
        QString path = item->data(Qt::UserRole).toString();
        if (!path.isEmpty()) {
            urls.append(QUrl::fromLocalFile(path));
        }
    }
    data->setUrls(urls);
    return data;
}

ContentBrowserPanel::ContentBrowserPanel(QWidget* parent)
    : QWidget(parent)
{
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // Top toolbar
    QWidget* toolbar = new QWidget(this);
    toolbar->setFixedHeight(34);
    toolbar->setStyleSheet("background: #1A1D24; border-bottom: 1px solid #2A2F3A;");
    QHBoxLayout* tbLayout = new QHBoxLayout(toolbar);
    tbLayout->setContentsMargins(6, 3, 6, 3);
    tbLayout->setSpacing(6);

    m_UpBtn = new QPushButton("Up", toolbar);
    m_UpBtn->setFixedWidth(40);
    m_AssetsBtn = new QPushButton("Assets", toolbar);
    m_PathLabel = new QLabel("/", toolbar);
    m_PathLabel->setStyleSheet("color: #9CA3AF; padding: 0 6px;");

    m_SearchEdit = new QLineEdit(toolbar);
    m_SearchEdit->setPlaceholderText("Filter assets...");
    m_SearchEdit->setMaximumWidth(220);
    m_SearchEdit->setClearButtonEnabled(true);

    m_NewScriptBtn = new QPushButton("+ Lua Script", toolbar);
    m_NewFolderBtn = new QPushButton("+ Folder", toolbar);
    m_RefreshBtn = new QPushButton("Refresh", toolbar);

    tbLayout->addWidget(m_UpBtn);
    tbLayout->addWidget(m_AssetsBtn);
    tbLayout->addWidget(m_PathLabel, 1);
    tbLayout->addWidget(m_SearchEdit);
    tbLayout->addWidget(m_NewScriptBtn);
    tbLayout->addWidget(m_NewFolderBtn);
    tbLayout->addWidget(m_RefreshBtn);
    mainLayout->addWidget(toolbar);

    // Splitter: Folder Tree + Asset Grid
    QSplitter* splitter = new QSplitter(Qt::Horizontal, this);

    m_DirModel = new QFileSystemModel(this);
    m_DirModel->setFilter(QDir::Dirs | QDir::NoDotAndDotDot);

    m_DirTree = new QTreeView(splitter);
    m_DirTree->setModel(m_DirModel);
    m_DirTree->hideColumn(1);
    m_DirTree->hideColumn(2);
    m_DirTree->hideColumn(3);
    m_DirTree->setHeaderHidden(true);
    m_DirTree->setIndentation(14);
    m_DirTree->setUniformRowHeights(true);
    m_DirTree->setMinimumWidth(160);
    m_DirTree->setMaximumWidth(320);

    m_Grid = new AssetGridWidget(splitter);

    splitter->addWidget(m_DirTree);
    splitter->addWidget(m_Grid);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({ 210, 800 });
    mainLayout->addWidget(splitter, 1);

    m_Watcher = new QFileSystemWatcher(this);
    connect(m_Watcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString&) {
        PopulateGrid();
    });

    connect(m_UpBtn, &QPushButton::clicked, this, &ContentBrowserPanel::OnUpClicked);
    connect(m_AssetsBtn, &QPushButton::clicked, this, &ContentBrowserPanel::OnAssetsClicked);
    connect(m_NewFolderBtn, &QPushButton::clicked, this, &ContentBrowserPanel::OnNewFolderClicked);
    connect(m_NewScriptBtn, &QPushButton::clicked, this, &ContentBrowserPanel::OnNewScriptClicked);
    connect(m_RefreshBtn, &QPushButton::clicked, this, &ContentBrowserPanel::Refresh);
    connect(m_SearchEdit, &QLineEdit::textChanged, this, &ContentBrowserPanel::OnSearchChanged);
    connect(m_DirTree, &QTreeView::clicked, this, &ContentBrowserPanel::OnTreeClicked);
    connect(m_Grid, &QListWidget::itemDoubleClicked, this, &ContentBrowserPanel::OnItemDoubleClicked);
    connect(m_Grid, &QListWidget::customContextMenuRequested, this, &ContentBrowserPanel::ShowContextMenu);

    QString initialRoot = QDir::currentPath();
    auto findAssetsRoot = [](const QString& startPath) -> QString {
        QDir probe(startPath);
        for (int i = 0; i < 4; ++i) {
            if (QDir(probe.filePath("assets")).exists()) {
                return probe.absolutePath();
            }
            if (!probe.cdUp()) break;
        }
        return {};
    };
    QString found = findAssetsRoot(initialRoot);
    if (found.isEmpty()) found = findAssetsRoot(QCoreApplication::applicationDirPath());
    SetRootPath(found.isEmpty() ? initialRoot : found);
}

void ContentBrowserPanel::SetRootPath(const QString& rootPath)
{
    QDir rootDir(rootPath);
    if (!rootDir.exists()) return;

    m_RootPath = rootDir.absolutePath();
    m_DirModel->setRootPath(m_RootPath);
    m_DirTree->setRootIndex(m_DirModel->index(m_RootPath));

    QString assetsSub = rootDir.filePath("assets");
    if (QDir(assetsSub).exists()) {
        NavigateTo(assetsSub);
    } else {
        NavigateTo(m_RootPath);
    }
}

void ContentBrowserPanel::NavigateTo(const QString& dirPath)
{
    QDir dir(dirPath);
    if (!dir.exists()) return;

    if (!m_CurrentDir.isEmpty()) {
        m_Watcher->removePath(m_CurrentDir);
    }
    m_CurrentDir = dir.absolutePath();
    m_Watcher->addPath(m_CurrentDir);

    QDir rootDir(m_RootPath);
    QString rel = rootDir.relativeFilePath(m_CurrentDir);
    if (rel == "." || rel.isEmpty()) rel = rootDir.dirName();
    else rel = rootDir.dirName() + "/" + rel;
    m_PathLabel->setText(rel);

    m_UpBtn->setEnabled(m_CurrentDir != m_RootPath);

    QModelIndex idx = m_DirModel->index(m_CurrentDir);
    if (idx.isValid()) {
        m_DirTree->setCurrentIndex(idx);
        m_DirTree->expand(idx);
    }

    PopulateGrid();
}

void ContentBrowserPanel::Refresh()
{
    PopulateGrid();
}

QIcon ContentBrowserPanel::CreateAssetIcon(const QString& filePath, bool isDir) const
{
    QFileInfo fi(filePath);
    QString ext = fi.suffix().toLower();

    if (!isDir && (ext == "png" || ext == "jpg" || ext == "jpeg" || ext == "bmp")) {
        QPixmap thumb;
        if (thumb.load(filePath)) {
            QPixmap canvas(44, 44);
            canvas.fill(Qt::transparent);
            QPainter p(&canvas);
            p.setRenderHint(QPainter::Antialiasing);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            QPixmap scaled = thumb.scaled(40, 40, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            p.fillRect(2, 2, 40, 40, QColor(28, 32, 40));
            p.drawPixmap((44 - scaled.width()) / 2, (44 - scaled.height()) / 2, scaled);
            p.setPen(QColor(75, 85, 99));
            p.drawRect(2, 2, 39, 39);
            return QIcon(canvas);
        }
    }

    QPixmap pm(44, 44);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);

    if (isDir) {
        p.setBrush(QColor(217, 155, 38));
        p.setPen(QPen(QColor(245, 196, 81), 1.2));
        p.drawRoundedRect(4, 9, 16, 8, 2, 2);
        p.drawRoundedRect(4, 13, 36, 24, 4, 4);
        return QIcon(pm);
    }

    QColor bg(44, 52, 66);
    QColor accent(148, 163, 184);
    QString badge = ext.left(4).toUpper();
    if (badge.isEmpty()) badge = "FILE";

    if (ext == "heron") {
        bg = QColor(30, 58, 95); accent = QColor(96, 165, 250); badge = "SCN";
    } else if (ext == "heronprefab") {
        bg = QColor(24, 72, 68); accent = QColor(45, 212, 191); badge = "PFB";
    } else if (ext == "lua") {
        bg = QColor(49, 46, 129); accent = QColor(129, 140, 248); badge = "LUA";
    } else if (ext == "obj") {
        bg = QColor(76, 45, 94); accent = QColor(192, 132, 252); badge = "OBJ";
    } else if (ext == "mp3" || ext == "wav" || ext == "ogg" || ext == "flac") {
        bg = QColor(88, 43, 35); accent = QColor(251, 146, 60); badge = "AUD";
    }

    p.setBrush(bg);
    p.setPen(QPen(accent, 1.5));
    p.drawRoundedRect(6, 4, 32, 36, 5, 5);

    p.setBrush(accent);
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(9, 25, 26, 12, 3, 3);

    p.setPen(QColor(17, 24, 39));
    QFont f = p.font();
    f.setPixelSize(9);
    f.setBold(true);
    p.setFont(f);
    p.drawText(QRect(9, 25, 26, 12), Qt::AlignCenter, badge);

    return QIcon(pm);
}

void ContentBrowserPanel::PopulateGrid()
{
    m_Grid->clear();
    if (m_CurrentDir.isEmpty()) return;

    QDir dir(m_CurrentDir);
    QFileInfoList entries = dir.entryInfoList(
        QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot,
        QDir::DirsFirst | QDir::Name | QDir::IgnoreCase
    );

    const QString needle = m_FilterText.trimmed();
    for (const QFileInfo& fi : entries) {
        if (!needle.isEmpty() && !fi.fileName().contains(needle, Qt::CaseInsensitive)) {
            continue;
        }
        auto* item = new QListWidgetItem(CreateAssetIcon(fi.absoluteFilePath(), fi.isDir()), fi.fileName());
        item->setData(Qt::UserRole, fi.absoluteFilePath());
        item->setData(Qt::UserRole + 1, fi.isDir());
        item->setToolTip(fi.absoluteFilePath());
        item->setTextAlignment(Qt::AlignHCenter | Qt::AlignTop);
        m_Grid->addItem(item);
    }
}

void ContentBrowserPanel::OnUpClicked()
{
    if (m_CurrentDir == m_RootPath) return;
    QDir dir(m_CurrentDir);
    if (dir.cdUp()) {
        QString next = dir.absolutePath();
        if (next.length() < m_RootPath.length()) next = m_RootPath;
        NavigateTo(next);
    }
}

void ContentBrowserPanel::OnAssetsClicked()
{
    QString assetsDir = QDir(m_RootPath).filePath("assets");
    if (QDir(assetsDir).exists()) {
        NavigateTo(assetsDir);
    } else {
        NavigateTo(m_RootPath);
    }
}

void ContentBrowserPanel::OnNewFolderClicked()
{
    bool ok = false;
    QString name = QInputDialog::getText(this, "New Folder", "Folder name:", QLineEdit::Normal, "NewFolder", &ok);
    name = name.trimmed();
    if (!ok || name.isEmpty()) return;

    QDir dir(m_CurrentDir);
    if (dir.mkdir(name)) {
        PopulateGrid();
    }
}

void ContentBrowserPanel::OnNewScriptClicked()
{
    bool ok = false;
    QString name = QInputDialog::getText(this, "New Lua Script", "Script filename:", QLineEdit::Normal, "NewScript.lua", &ok);
    name = name.trimmed();
    if (!ok || name.isEmpty()) return;
    if (!name.endsWith(".lua", Qt::CaseInsensitive)) name += ".lua";

    QString fullPath = QDir(m_CurrentDir).filePath(name);
    if (QFile::exists(fullPath)) {
        QMessageBox::warning(this, "Exists", "A file with that name already exists.");
        return;
    }

    QFile f(fullPath);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&f);
        out << "-- Heron Engine Lua Script\n"
            << "function OnCreate()\n"
            << "end\n\n"
            << "function OnUpdate(dt)\n"
            << "end\n";
    }
    PopulateGrid();
}

void ContentBrowserPanel::OnSearchChanged(const QString& text)
{
    m_FilterText = text;
    PopulateGrid();
}

void ContentBrowserPanel::OnTreeClicked(const QModelIndex& index)
{
    QString path = m_DirModel->filePath(index);
    if (!path.isEmpty() && QDir(path).exists()) {
        NavigateTo(path);
    }
}

void ContentBrowserPanel::OnItemDoubleClicked(QListWidgetItem* item)
{
    if (!item) return;
    QString path = item->data(Qt::UserRole).toString();
    bool isDir = item->data(Qt::UserRole + 1).toBool();

    if (isDir) {
        NavigateTo(path);
        return;
    }

    QString ext = QFileInfo(path).suffix().toLower();
    if (ext == "heron") {
        emit SceneActivated(path);
    } else if (ext == "heronprefab") {
        emit PrefabActivated(path);
    } else {
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    }
}

void ContentBrowserPanel::ShowContextMenu(const QPoint& pos)
{
    QListWidgetItem* item = m_Grid->itemAt(pos);
    QMenu menu(this);

    if (item) {
        QString path = item->data(Qt::UserRole).toString();
        bool isDir = item->data(Qt::UserRole + 1).toBool();
        QString ext = QFileInfo(path).suffix().toLower();

        if (isDir) {
            connect(menu.addAction("Open Folder"), &QAction::triggered, this, [this, path]() {
                NavigateTo(path);
            });
        } else if (ext == "heronprefab") {
            connect(menu.addAction("Instantiate Prefab in Scene"), &QAction::triggered, this, [this, path]() {
                emit PrefabActivated(path);
            });
        } else if (ext == "heron") {
            connect(menu.addAction("Open Scene"), &QAction::triggered, this, [this, path]() {
                emit SceneActivated(path);
            });
        } else {
            connect(menu.addAction("Open External Editor"), &QAction::triggered, this, [path]() {
                QDesktopServices::openUrl(QUrl::fromLocalFile(path));
            });
        }

        menu.addSeparator();
        connect(menu.addAction("Rename..."), &QAction::triggered, this, [this, path]() {
            QFileInfo fi(path);
            bool ok = false;
            QString newName = QInputDialog::getText(this, "Rename", "New name:", QLineEdit::Normal, fi.fileName(), &ok);
            newName = newName.trimmed();
            if (ok && !newName.isEmpty() && newName != fi.fileName()) {
                QString dest = fi.dir().filePath(newName);
                QFile::rename(path, dest);
                PopulateGrid();
            }
        });
        connect(menu.addAction("Delete"), &QAction::triggered, this, [this, path, isDir]() {
            QFileInfo fi(path);
            if (QMessageBox::question(this, "Delete Asset", QString("Delete '%1'?").arg(fi.fileName())) == QMessageBox::Yes) {
                if (isDir) QDir(path).removeRecursively();
                else QFile::remove(path);
                PopulateGrid();
            }
        });
        menu.addSeparator();
    }

    connect(menu.addAction("New Lua Script..."), &QAction::triggered, this, &ContentBrowserPanel::OnNewScriptClicked);
    connect(menu.addAction("New Folder..."), &QAction::triggered, this, &ContentBrowserPanel::OnNewFolderClicked);
    connect(menu.addAction("Show in Explorer"), &QAction::triggered, this, [this]() {
        QDesktopServices::openUrl(QUrl::fromLocalFile(m_CurrentDir));
    });

    menu.exec(m_Grid->mapToGlobal(pos));
}
