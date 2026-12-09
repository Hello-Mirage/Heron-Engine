#pragma once

#include <QOpenGLWidget>
#include <QTimer>
#include <QElapsedTimer>
#include <QSet>
#include <Heron/Heron.h>
#include <Heron/Renderer/EditorCamera.h>
#include <Heron/Platform/Vulkan/VulkanSwapchain.h>
#include <unordered_map>
#include <memory>

class QLabel;

class TerrainEditorPanel;

class ViewportWidget : public QOpenGLWidget
{
    Q_OBJECT

public:
    ViewportWidget(QWidget* parent = nullptr);
    ~ViewportWidget();

    void SetTerrainEditorPanel(TerrainEditorPanel* panel) { m_TerrainEditorPanel = panel; }

    enum class SceneState { Edit, Play };
    void SetSceneState(SceneState state);
    SceneState GetSceneState() const { return m_SceneState; }

    enum class ViewMode { Scene, Game };
    void SetViewMode(ViewMode mode) { m_ViewMode = mode; }
    ViewMode GetViewMode() const { return m_ViewMode; }


    Heron::Scene* GetScene() { return m_ActiveScene.get(); }
    Heron::Ref<Heron::Scene> GetSceneRef() { return m_ActiveScene; }
    void SetScene(Heron::Ref<Heron::Scene> scene);

    enum class GizmoMode { None, Translate, Rotate, Scale };
    void SetGizmoMode(GizmoMode mode) { m_GizmoMode = mode; }
    GizmoMode GetGizmoMode() const { return m_GizmoMode; }

    void FocusSelectedEntity();
    void SetCameraPreset(Heron::EditorCamera::ViewPreset preset);
    void AlignViewToSelectedCamera();
    void AlignSelectedCameraToView();
    void DeleteSelectedEntity();
    void DuplicateSelectedEntity();
    void CancelActiveDrags();

signals:
    void EntitySpawned();
    void EntitySelected(Heron::Entity entity);
    void SceneChanged(Heron::Scene* newScene);
    void PropertiesChanged();
    void TransformCommitted(Heron::Entity entity,
                            glm::vec3 oldPos, glm::vec3 oldRot, glm::vec3 oldScale,
                            glm::vec3 newPos, glm::vec3 newRot, glm::vec3 newScale);
    void TerrainStrokeCommitted(entt::entity entityId, const std::string& entityTag,
                                std::vector<float> oldHeights, std::vector<uint8_t> oldSplat, std::vector<Heron::GrassBlade> oldGrass,
                                std::vector<float> newHeights, std::vector<uint8_t> newSplat, std::vector<Heron::GrassBlade> newGrass);
    void SceneMutationCommitted(const QString& label, Heron::Ref<Heron::Scene> beforeSnapshot);
    void SceneFileDropped(const QString& filePath);
    void GizmoModeChanged(GizmoMode mode);

public slots:
    void SetSelectedEntity(Heron::Entity entity) { m_SelectedEntity = entity; }

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;

    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private slots:
    void updateGameLoop();

    void spawnCube();
    void spawnPlane();
    void spawnCylinder();

private:
    void CreateMeshShader();
    void CreateTerrainShader();
    void CreateGrassShader();
    void CreateSkyboxShader();
    void CreateShadowResources();
    void CreateParticleResources();
    void RenderShadowPass(const glm::mat4& lightSpaceMatrix);
    void RenderParticles(const glm::mat4& viewProj, const glm::vec3& camRight, const glm::vec3& camUp,
                         const glm::vec3& camPos, bool fogEnabled, const glm::vec3& fogColor, float fogDensity);
    Heron::Ref<Heron::VertexArray> ResolveMeshVAO(const Heron::MeshComponent& mesh);
    void GeneratePrimitiveMeshes();
    bool ApplyTerrainBrush(int mouseX, int mouseY);
    void RenderEntities();
    void DrawColliderWireframe();
    void DrawGizmo();
    void ShowContextMenu(const QPoint& pos);

    // Math Helpers
    void ScreenToWorldRay(int mouseX, int mouseY, glm::vec3& outOrigin, glm::vec3& outDir);
    float GetGizmoScale(const glm::vec3& objPos) const;
    int HitTestGizmo(int mouseX, int mouseY, glm::vec3& outStartPoint);
    bool RayAABBIntersection(const glm::vec3& origin, const glm::vec3& dir, const glm::vec3& boxMin, const glm::vec3& boxMax, float& outT);
    Heron::Entity PickEntityAt(int mouseX, int mouseY);
    float RayLineDistance(const glm::vec3& rayOrigin, const glm::vec3& rayDir, const glm::vec3& lineOrigin, const glm::vec3& lineDir, float& tLine);
    bool RayPlaneIntersection(const glm::vec3& rayOrigin, const glm::vec3& rayDir, const glm::vec3& planeOrigin, const glm::vec3& planeNormal, float& t);
    float SnapToIncrement(float value, float increment);

    QTimer m_Timer;
    QElapsedTimer m_FrameTimer;
    QPointF m_LastMousePosition;
    bool m_RightClickDragged = false;
    bool m_RightMouseDown = false;
    QSet<int> m_PressedKeys;
    SceneState m_SceneState = SceneState::Edit;
    ViewMode m_ViewMode = ViewMode::Scene;
    GizmoMode m_GizmoMode = GizmoMode::Translate;

    // Terrain brush undo state
    bool m_TerrainBrushing = false;
    entt::entity m_BrushEntityId = entt::null;
    std::string m_BrushEntityTag;
    std::vector<float> m_BrushStartHeights;
    std::vector<uint8_t> m_BrushStartSplat;
    std::vector<Heron::GrassBlade> m_BrushStartGrass;
    
    // Gizmo state
    int m_ActiveGizmoAxis = -1; // -1: None, 0: X, 1: Y, 2: Z, 3: Uniform Scale
    int m_HoveredGizmoAxis = -1;
    bool m_GizmoDragging = false;
    glm::vec3 m_DragStartPoint;
    glm::vec3 m_DragStartEntityPos;
    glm::vec3 m_DragStartEntityRot;
    glm::vec3 m_DragStartEntityScale;

    // Engine Objects
    Heron::Ref<Heron::Scene> m_ActiveScene;
    Heron::Ref<Heron::Scene> m_EditorScene;
    Heron::EditorCamera m_Camera;
    Heron::Entity m_SelectedEntity;
    TerrainEditorPanel* m_TerrainEditorPanel = nullptr;

    // Vulkan Swapchain
    std::shared_ptr<Heron::VulkanSwapchain> m_VulkanSwapchain;
    VkSurfaceKHR m_VulkanSurface = VK_NULL_HANDLE;

    // OpenGL Context
    void* m_hDC = nullptr;
    void* m_hGLRC = nullptr;

    // Mouse Tracking
    QPoint m_LastMousePos;

    // Grid rendering
    Heron::Ref<Heron::Shader> m_GridShader;
    Heron::Ref<Heron::VertexArray> m_GridVAO;

    // Gizmo rendering
    Heron::Ref<Heron::Shader> m_GizmoShader;
    Heron::Ref<Heron::VertexArray> m_GizmoLineVAO;
    Heron::Ref<Heron::VertexArray> m_GizmoCircleVAO;
    Heron::Ref<Heron::VertexArray> m_GizmoConeVAO;
    Heron::Ref<Heron::VertexArray> m_GizmoCubeVAO;
    Heron::Ref<Heron::VertexArray> m_ColliderBoxVAO;

    // Mesh rendering
    Heron::Ref<Heron::Shader> m_MeshShader;
    Heron::Ref<Heron::Shader> m_TerrainShader;
    Heron::Ref<Heron::Shader> m_GrassShader;
    Heron::Ref<Heron::Shader> m_ShadowShader;
    Heron::Ref<Heron::Shader> m_ParticleShader;
    Heron::Ref<Heron::VertexArray> m_ParticleQuadVAO;
    uint32_t m_ShadowFBO = 0;
    uint32_t m_ShadowDepthTex = 0;
    glm::mat4 m_LastLightSpaceMatrix = glm::mat4(1.0f);
    bool m_ShadowPassActive = false;
    float m_ElapsedTime = 0.0f;
    std::unordered_map<int, Heron::Ref<Heron::VertexArray>> m_PrimitiveMeshes;
    std::unordered_map<std::string, Heron::Ref<Heron::VertexArray>> m_CustomMeshes;
    std::unordered_map<std::string, Heron::Ref<class Heron::Texture2D>> m_MeshTextureCache;
    Heron::Ref<class Heron::Texture2D> m_WhiteTexture;

    Heron::Ref<Heron::VertexArray> LoadCustomMesh(const std::string& path);

    // Skybox rendering
    Heron::Ref<Heron::Shader> m_SkyboxShader;
    Heron::Ref<Heron::VertexArray> m_SkyboxVAO;

    QLabel* m_ScoreLabel = nullptr;

    int m_SpawnCounter = 0;
    bool m_Initialized = false;
};
