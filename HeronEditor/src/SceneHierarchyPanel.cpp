#include "SceneHierarchyPanel.h"
#include "EditorStyle.h"
#include <Heron/Scene/Components.h>
#include <Heron/Scene/SceneSerializer.h>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMenu>
#include <QAction>
#include <QDropEvent>
#include <QFileDialog>
#include <QDir>

class HierarchyTreeWidget : public QTreeWidget {
public:
    std::function<void(entt::entity, entt::entity)> OnEntityDropped;

    HierarchyTreeWidget(QWidget* parent = nullptr) : QTreeWidget(parent) {}

protected:
    void dropEvent(QDropEvent* event) override {
        QTreeWidgetItem* draggedItem = currentItem();
        QTreeWidgetItem* targetItem = itemAt(event->pos());

        if (draggedItem && targetItem && draggedItem != targetItem) {
            entt::entity dragged = (entt::entity)draggedItem->data(0, Qt::UserRole).toUInt();
            entt::entity target = (entt::entity)targetItem->data(0, Qt::UserRole).toUInt();
            if (OnEntityDropped) OnEntityDropped(dragged, target);
        } else if (draggedItem && !targetItem) {
            entt::entity dragged = (entt::entity)draggedItem->data(0, Qt::UserRole).toUInt();
            if (OnEntityDropped) OnEntityDropped(dragged, entt::null);
        }
        event->accept();
    }
};

SceneHierarchyPanel::SceneHierarchyPanel(QWidget* parent)
    : QDockWidget("Scene Hierarchy", parent)
{
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    HierarchyTreeWidget* treeWidget = new HierarchyTreeWidget(this);
    treeWidget->setHeaderHidden(true);
    treeWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    treeWidget->setDragEnabled(true);
    treeWidget->setAcceptDrops(true);
    treeWidget->setDropIndicatorShown(true);
    treeWidget->setDragDropMode(QAbstractItemView::InternalMove);
    
    treeWidget->OnEntityDropped = [this](entt::entity dragged, entt::entity target) {
        if (!m_Context) return;
        
        Heron::Entity draggedEnt{ dragged, m_Context };
        Heron::Entity targetEnt;
        if (target != entt::null) targetEnt = Heron::Entity{ target, m_Context };

        // Ensure not dropping parent onto its own child (cycle prevention)
        bool cycle = false;
        Heron::Entity check = targetEnt;
        while (check) {
            if (check == draggedEnt) { cycle = true; break; }
            if (check.HasComponent<Heron::RelationshipComponent>()) {
                auto p = check.GetComponent<Heron::RelationshipComponent>().Parent;
                if (p != entt::null) check = Heron::Entity{ p, m_Context };
                else break;
            } else { break; }
        }

        if (!cycle) {
            auto& draggedRel = draggedEnt.GetComponent<Heron::RelationshipComponent>();
            
            // Remove from old parent
            if (draggedRel.Parent != entt::null) {
                Heron::Entity oldParent{ draggedRel.Parent, m_Context };
                auto& oldParentRel = oldParent.GetComponent<Heron::RelationshipComponent>();
                oldParentRel.Children.erase(std::remove(oldParentRel.Children.begin(), oldParentRel.Children.end(), dragged), oldParentRel.Children.end());
            }

            // Set new parent
            draggedRel.Parent = target;
            if (target != entt::null) {
                auto& targetRel = targetEnt.GetComponent<Heron::RelationshipComponent>();
                targetRel.Children.push_back(dragged);
            }

            UpdateHierarchy();
        }
    };

    m_TreeWidget = treeWidget;
    m_TreeWidget->setIndentation(16);
    m_TreeWidget->setUniformRowHeights(true);

    QWidget* container = new QWidget(this);
    QVBoxLayout* layout = new QVBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    QWidget* topBar = new QWidget(container);
    topBar->setStyleSheet("background-color: #1A1D24; border-bottom: 1px solid #262B36;");
    QHBoxLayout* topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(6, 6, 6, 6);
    topLayout->setSpacing(4);

    m_SearchEdit = new QLineEdit(topBar);
    m_SearchEdit->setPlaceholderText("Filter entities...");
    m_SearchEdit->setClearButtonEnabled(true);

    m_AddBtn = new QToolButton(topBar);
    m_AddBtn->setIcon(EditorStyle::Icons::Add());
    m_AddBtn->setToolTip("Create Entity");
    m_AddBtn->setPopupMode(QToolButton::InstantPopup);
    m_AddBtn->setFixedSize(26, 26);

    QMenu* createMenu = new QMenu(m_AddBtn);
    auto commitCreate = [this](const QString& label, auto fn) {
        if (!m_Context) return;
        Heron::Ref<Heron::Scene> before = m_SceneRef ? Heron::Scene::Copy(m_SceneRef) : nullptr;
        fn();
        UpdateHierarchy();
        if (before) emit SceneMutationCommitted(label, before);
    };
    connect(createMenu->addAction("Empty Entity"), &QAction::triggered, this, [this, commitCreate]() {
        commitCreate("Create Empty Entity", [this]() { m_Context->CreateEntity("Empty Entity"); });
    });
    connect(createMenu->addAction("Cube"), &QAction::triggered, this, [this, commitCreate]() {
        commitCreate("Create Cube", [this]() {
            auto ent = m_Context->CreateEntity("Cube");
            ent.AddComponent<Heron::MeshComponent>().Type = Heron::PrimitiveType::Cube;
        });
    });
    connect(createMenu->addAction("Plane"), &QAction::triggered, this, [this, commitCreate]() {
        commitCreate("Create Plane", [this]() {
            auto ent = m_Context->CreateEntity("Plane");
            ent.AddComponent<Heron::MeshComponent>().Type = Heron::PrimitiveType::Plane;
        });
    });
    connect(createMenu->addAction("Sphere"), &QAction::triggered, this, [this, commitCreate]() {
        commitCreate("Create Sphere", [this]() {
            auto ent = m_Context->CreateEntity("Sphere");
            ent.AddComponent<Heron::MeshComponent>().Type = Heron::PrimitiveType::Sphere;
        });
    });
    connect(createMenu->addAction("Camera"), &QAction::triggered, this, [this, commitCreate]() {
        commitCreate("Create Camera", [this]() {
            auto ent = m_Context->CreateEntity("Camera");
            ent.AddComponent<Heron::CameraComponent>();
        });
    });
    connect(createMenu->addAction("Directional Sun"), &QAction::triggered, this, [this, commitCreate]() {
        commitCreate("Create Directional Sun", [this]() {
            auto ent = m_Context->CreateEntity("Directional Sun");
            auto& tr = ent.GetComponent<Heron::TransformComponent>();
            tr.Rotation[0] = glm::radians(-45.0f);
            tr.Rotation[1] = glm::radians(35.0f);
            auto& lc = ent.AddComponent<Heron::LightComponent>();
            lc.Type = Heron::LightType::Directional;
            lc.CastShadows = true;
        });
    });
    connect(createMenu->addAction("Point Light"), &QAction::triggered, this, [this, commitCreate]() {
        commitCreate("Create Point Light", [this]() {
            auto ent = m_Context->CreateEntity("Point Light");
            auto& lc = ent.AddComponent<Heron::LightComponent>();
            lc.Type = Heron::LightType::Point;
        });
    });
    connect(createMenu->addAction("Environment & Fog"), &QAction::triggered, this, [this, commitCreate]() {
        commitCreate("Create Environment", [this]() {
            auto ent = m_Context->CreateEntity("Environment");
            auto& env = ent.AddComponent<Heron::EnvironmentComponent>();
            env.FogEnabled = true;
        });
    });
    connect(createMenu->addAction("Terrain"), &QAction::triggered, this, [this, commitCreate]() {
        commitCreate("Create Terrain", [this]() {
            auto ent = m_Context->CreateEntity("Terrain");
            auto& tc = ent.GetComponent<Heron::TransformComponent>();
            tc.Translation[0] = -50.0f;
            tc.Translation[2] = -50.0f;
            auto& terrain = ent.AddComponent<Heron::TerrainComponent>();
            terrain.TextureTiling = 12.0f;
        });
    });
    connect(createMenu->addAction("Audio Source"), &QAction::triggered, this, [this, commitCreate]() {
        commitCreate("Create Audio Source", [this]() {
            auto ent = m_Context->CreateEntity("AudioSource");
            ent.AddComponent<Heron::AudioComponent>();
        });
    });
    connect(createMenu->addAction("UI Widget"), &QAction::triggered, this, [this, commitCreate]() {
        commitCreate("Create UI Widget", [this]() {
            auto ent = m_Context->CreateEntity("UI Widget");
            ent.AddComponent<Heron::UIWidgetComponent>();
        });
    });
    connect(createMenu->addAction("Particle Emitter"), &QAction::triggered, this, [this, commitCreate]() {
        commitCreate("Create Particle Emitter", [this]() {
            auto ent = m_Context->CreateEntity("Particles");
            ent.AddComponent<Heron::ParticleEmitterComponent>();
        });
    });
    m_AddBtn->setMenu(createMenu);

    topLayout->addWidget(m_SearchEdit, 1);
    topLayout->addWidget(m_AddBtn);

    layout->addWidget(topBar);
    layout->addWidget(m_TreeWidget, 1);
    setWidget(container);

    connect(m_SearchEdit, &QLineEdit::textChanged, this, &SceneHierarchyPanel::ApplyFilter);
    connect(m_TreeWidget, &QTreeWidget::itemSelectionChanged, this, &SceneHierarchyPanel::OnSelectionChanged);
    connect(m_TreeWidget, &QTreeWidget::customContextMenuRequested, this, &SceneHierarchyPanel::ShowContextMenu);
}

void SceneHierarchyPanel::SetSceneRef(const Heron::Ref<Heron::Scene>& sceneRef)
{
    Heron::Ref<Heron::Scene> previousSceneRef = m_SceneRef;
    m_SceneRef = sceneRef;
    SetContext(sceneRef.get());
    (void)previousSceneRef;
}

void SceneHierarchyPanel::SetContext(Heron::Scene* scene)
{
    std::string previousSelectionTag = "";
    if (m_SelectionContext && m_Context && m_SelectionContext.GetScene() == m_Context
        && m_Context->GetRegistry().valid((entt::entity)m_SelectionContext)
        && m_SelectionContext.HasComponent<Heron::TagComponent>()) {
        previousSelectionTag = m_SelectionContext.GetComponent<Heron::TagComponent>().Tag;
    }

    m_Context = scene;
    m_SelectionContext = {};
    
    UpdateHierarchy();

    if (!previousSelectionTag.empty() && m_Context) {
        auto view = m_Context->GetRegistry().view<Heron::TagComponent>();
        for (auto entityID : view) {
            if (view.get<Heron::TagComponent>(entityID).Tag == previousSelectionTag) {
                m_SelectionContext = Heron::Entity{ entityID, m_Context };
                break;
            }
        }
    }

    emit EntitySelected(m_SelectionContext);
    
    // Select it in the UI tree as well
    if (m_SelectionContext) {
        QList<QTreeWidgetItem*> items = m_TreeWidget->findItems(QString::fromStdString(previousSelectionTag), Qt::MatchExactly, 0);
        if (!items.isEmpty()) {
            m_TreeWidget->blockSignals(true);
            m_TreeWidget->clearSelection();
            items.first()->setSelected(true);
            m_TreeWidget->blockSignals(false);
        }
    }
}

void SceneHierarchyPanel::UpdateHierarchy()
{
    m_TreeWidget->clear();
    if (!m_Context) return;

    auto& registry = m_Context->GetRegistry();
    auto view = registry.view<Heron::TagComponent, Heron::RelationshipComponent>();

    std::function<void(entt::entity, QTreeWidgetItem*)> addChildren = [&](entt::entity parentID, QTreeWidgetItem* parentItem) {
        auto& rc = registry.get<Heron::RelationshipComponent>(parentID);
        for (auto childID : rc.Children) {
            Heron::Entity child{ childID, m_Context };
            auto& tag = child.GetComponent<Heron::TagComponent>().Tag;
            
            QTreeWidgetItem* item;
            if (parentItem) item = new QTreeWidgetItem(parentItem);
            else item = new QTreeWidgetItem(m_TreeWidget);
            
            item->setText(0, QString::fromStdString(tag));
            item->setData(0, Qt::UserRole, QVariant((unsigned int)childID));
            
            addChildren(childID, item);
        }
    };

    // Find all root entities (no parent) and add them
    for (auto entityID : view) {
        auto& rc = view.get<Heron::RelationshipComponent>(entityID);
        if (rc.Parent == entt::null) {
            Heron::Entity entity{ entityID, m_Context };
            auto& tag = entity.GetComponent<Heron::TagComponent>().Tag;
            
            QTreeWidgetItem* item = new QTreeWidgetItem(m_TreeWidget);
            item->setText(0, QString::fromStdString(tag));
            item->setData(0, Qt::UserRole, QVariant((unsigned int)entityID));
            
            addChildren(entityID, item);
        }
    }
    
    m_TreeWidget->expandAll();
    if (m_SearchEdit && !m_SearchEdit->text().isEmpty()) {
        ApplyFilter(m_SearchEdit->text());
    }
}

void SceneHierarchyPanel::ApplyFilter(const QString& text)
{
    QString filter = text.trimmed();
    std::function<bool(QTreeWidgetItem*)> filterItem = [&](QTreeWidgetItem* item) -> bool {
        bool selfMatches = filter.isEmpty() || item->text(0).contains(filter, Qt::CaseInsensitive);
        bool childMatches = false;
        for (int i = 0; i < item->childCount(); ++i) {
            if (filterItem(item->child(i))) {
                childMatches = true;
            }
        }
        bool visible = selfMatches || childMatches;
        item->setHidden(!visible);
        if (visible && !filter.isEmpty()) {
            item->setExpanded(true);
        }
        return visible;
    };

    for (int i = 0; i < m_TreeWidget->topLevelItemCount(); ++i) {
        filterItem(m_TreeWidget->topLevelItem(i));
    }
}

void SceneHierarchyPanel::OnSelectionChanged()
{
    auto selectedItems = m_TreeWidget->selectedItems();
    if (selectedItems.isEmpty()) {
        m_SelectionContext = {};
        emit EntitySelected(m_SelectionContext);
        return;
    }

    entt::entity entityID = (entt::entity)selectedItems.first()->data(0, Qt::UserRole).toUInt();
    m_SelectionContext = Heron::Entity{ entityID, m_Context };
    emit EntitySelected(m_SelectionContext);
}

void SceneHierarchyPanel::SelectEntity(Heron::Entity entity)
{
    m_SelectionContext = entity;
    m_TreeWidget->blockSignals(true);
    m_TreeWidget->clearSelection();

    if (entity) {
        uint32_t targetId = (uint32_t)(entt::entity)entity;
        QTreeWidgetItemIterator it(m_TreeWidget);
        while (*it) {
            if ((*it)->data(0, Qt::UserRole).toUInt() == targetId) {
                (*it)->setSelected(true);
                m_TreeWidget->scrollToItem(*it);
                break;
            }
            ++it;
        }
    }

    m_TreeWidget->blockSignals(false);
}

void SceneHierarchyPanel::ShowContextMenu(const QPoint& pos)
{
    if (!m_Context) return;

    QTreeWidgetItem* item = m_TreeWidget->itemAt(pos);
    QMenu* menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);

    auto commitMenuAction = [this](const QString& label, auto fn) {
        if (!m_Context) return;
        Heron::Ref<Heron::Scene> before = m_SceneRef ? Heron::Scene::Copy(m_SceneRef) : nullptr;
        fn();
        UpdateHierarchy();
        if (before) emit SceneMutationCommitted(label, before);
    };

    QAction* createEmptyAction = menu->addAction("Create Empty Entity");
    connect(createEmptyAction, &QAction::triggered, this, [this, commitMenuAction]() {
        commitMenuAction("Create Empty Entity", [this]() { m_Context->CreateEntity("Empty Entity"); });
    });

    QAction* createTerrainAction = menu->addAction("Create Terrain");
    connect(createTerrainAction, &QAction::triggered, this, [this, commitMenuAction]() {
        commitMenuAction("Create Terrain", [this]() {
            auto ent = m_Context->CreateEntity("Terrain");
            auto& tc = ent.GetComponent<Heron::TransformComponent>();
            tc.Translation[0] = -50.0f;
            tc.Translation[2] = -50.0f;
            auto& terrain = ent.AddComponent<Heron::TerrainComponent>();
            terrain.TextureTiling = 12.0f;
        });
    });

    QAction* createAudioAction = menu->addAction("Create Audio Source");
    connect(createAudioAction, &QAction::triggered, this, [this, commitMenuAction]() {
        commitMenuAction("Create Audio Source", [this]() {
            auto ent = m_Context->CreateEntity("AudioSource");
            ent.AddComponent<Heron::AudioComponent>();
        });
    });

    QAction* createUIWidgetAction = menu->addAction("Create UI Widget");
    connect(createUIWidgetAction, &QAction::triggered, this, [this, commitMenuAction]() {
        commitMenuAction("Create UI Widget", [this]() {
            auto ent = m_Context->CreateEntity("UI Widget");
            ent.AddComponent<Heron::UIWidgetComponent>();
        });
    });

    QAction* createParticlesAction = menu->addAction("Create Particle Emitter");
    connect(createParticlesAction, &QAction::triggered, this, [this, commitMenuAction]() {
        commitMenuAction("Create Particle Emitter", [this]() {
            auto ent = m_Context->CreateEntity("Particles");
            ent.AddComponent<Heron::ParticleEmitterComponent>();
        });
    });

    if (item) {
        menu->addSeparator();

        QAction* attachAudioAction = menu->addAction("Attach Audio Source");
        connect(attachAudioAction, &QAction::triggered, this, [this, item]() {
            entt::entity entityID = (entt::entity)item->data(0, Qt::UserRole).toUInt();
            Heron::Entity entity{ entityID, m_Context };
            if (!entity.HasComponent<Heron::AudioComponent>()) {
                entity.AddComponent<Heron::AudioComponent>();
            }
            m_SelectionContext = entity;
            emit EntitySelected(m_SelectionContext);
        });

        QAction* attachLuaAction = menu->addAction("Attach Lua Script");
        connect(attachLuaAction, &QAction::triggered, this, [this, item]() {
            entt::entity entityID = (entt::entity)item->data(0, Qt::UserRole).toUInt();
            Heron::Entity entity{ entityID, m_Context };
            if (!entity.HasComponent<Heron::LuaScriptComponent>()) {
                entity.AddComponent<Heron::LuaScriptComponent>();
            }
            m_SelectionContext = entity;
            emit EntitySelected(m_SelectionContext);
        });

        QAction* savePrefabAction = menu->addAction("Save as Prefab...");
        connect(savePrefabAction, &QAction::triggered, this, [this, item]() {
            entt::entity entityID = (entt::entity)item->data(0, Qt::UserRole).toUInt();
            Heron::Entity entity{ entityID, m_Context };
            if (!entity) return;

            QDir::current().mkpath("assets/prefabs");
            QString defaultName = entity.HasComponent<Heron::TagComponent>()
                ? QString::fromStdString(entity.GetComponent<Heron::TagComponent>().Tag)
                : "Prefab";
            QString defaultPath = QDir::current().filePath("assets/prefabs/" + defaultName + ".heronprefab");
            QString filePath = QFileDialog::getSaveFileName(this, "Save Prefab", defaultPath, "Heron Prefabs (*.heronprefab)");
            if (!filePath.isEmpty()) {
                Heron::SceneSerializer serializer(m_Context);
                serializer.SerializePrefab(entity, filePath.toStdString());
            }
        });

        menu->addSeparator();
        QAction* deleteAction = menu->addAction("Delete Entity");
        connect(deleteAction, &QAction::triggered, this, [this, item]() {
            entt::entity entityID = (entt::entity)item->data(0, Qt::UserRole).toUInt();
            Heron::Entity entity{ entityID, m_Context };
            Heron::Ref<Heron::Scene> before = m_SceneRef ? Heron::Scene::Copy(m_SceneRef) : nullptr;

            m_Context->DestroyEntity(entity);

            if (m_SelectionContext == entity) {
                m_SelectionContext = {};
                emit EntitySelected(m_SelectionContext);
            }

            UpdateHierarchy();
            if (before) emit SceneMutationCommitted("Delete Entity", before);
        });

        QAction* duplicateAction = menu->addAction("Duplicate Entity");
        connect(duplicateAction, &QAction::triggered, this, [this, item]() {
            entt::entity entityID = (entt::entity)item->data(0, Qt::UserRole).toUInt();
            Heron::Entity entity{ entityID, m_Context };
            Heron::Ref<Heron::Scene> before = m_SceneRef ? Heron::Scene::Copy(m_SceneRef) : nullptr;

            m_Context->DuplicateEntity(entity);
            UpdateHierarchy();
            if (before) emit SceneMutationCommitted("Duplicate Entity", before);
        });
    }

    menu->popup(m_TreeWidget->viewport()->mapToGlobal(pos));
}
