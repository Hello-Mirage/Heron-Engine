#pragma once

#include <QDockWidget>
#include <glm/glm.hpp>
#include <Heron/Scene/Scene.h>
#include <Heron/Scene/Entity.h>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QGroupBox>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <QCheckBox>
#include <QLabel>

class PropertiesPanel : public QDockWidget
{
    Q_OBJECT
public:
    PropertiesPanel(QWidget* parent = nullptr);
    ~PropertiesPanel() = default;

    void SetEntity(Heron::Entity entity);
    void UpdateValues();

signals:
    void PropertiesChanged();
    void TransformCommitted(Heron::Entity entity,
                            glm::vec3 oldPos, glm::vec3 oldRot, glm::vec3 oldScale,
                            glm::vec3 newPos, glm::vec3 newRot, glm::vec3 newScale);

private slots:
    void OnTagChanged(const QString& text);
    void OnTransformChanged();
    void OnTransformEditFinished();
    void OnFixedRotationChanged();
    void OnRigidBodySettingsChanged();
    void OnAddRigidBodyComponent();
    void OnAddBoxColliderComponent();
    void OnAddSphereColliderComponent();
    void OnAddCapsuleColliderComponent();
    void OnSphereColliderChanged();
    void OnCapsuleColliderChanged();
    void OnAddScriptComponent();
    void OnAddCameraComponent();
    void OnCameraChanged();
    void OnMeshColorClicked();
    void OnMeshTextureClicked();
    void OnMeshTypeChanged(int index);
    void OnMeshModelClicked();
    void OnMeshMaterialChanged();
    void OnMeshEmissiveColorClicked();
    void OnAddLightComponent();
    void OnLightColorClicked();
    void OnLightIntensityChanged();
private:
    void DrawComponents();

    Heron::Entity m_SelectionContext;
    glm::vec3 m_CachedPos{ 0.0f };
    glm::vec3 m_CachedRot{ 0.0f };
    glm::vec3 m_CachedScale{ 1.0f };
    QWidget* m_Container;
    QVBoxLayout* m_MainLayout;

    // Tag
    QGroupBox* m_TagGroup;
    QLineEdit* m_TagEdit;

    // Transform
    QGroupBox* m_TransformGroup;
    QLineEdit* m_PosX; QLineEdit* m_PosY; QLineEdit* m_PosZ;
    QLineEdit* m_RotX; QLineEdit* m_RotY; QLineEdit* m_RotZ;
    QLineEdit* m_ScaleX; QLineEdit* m_ScaleY; QLineEdit* m_ScaleZ;

    // RigidBody
    QGroupBox* m_RigidBodyGroup;
    QCheckBox* m_FixedRotationCB;
    QLineEdit* m_LinearDampingEdit;
    QLineEdit* m_AngularDampingEdit;
    QLineEdit* m_GravityScaleEdit;

    // Collider
    QGroupBox* m_BoxColliderGroup;
    QLineEdit* m_SizeX; QLineEdit* m_SizeY; QLineEdit* m_SizeZ;
    QCheckBox* m_BoxIsTriggerCB;
    QLineEdit* m_BoxFriction;
    QLineEdit* m_BoxRestitution;

    // Sphere Collider
    QGroupBox* m_SphereColliderGroup;
    QLineEdit* m_SphereRadius;
    QCheckBox* m_SphereIsTriggerCB;
    QLineEdit* m_SphereFriction;
    QLineEdit* m_SphereRestitution;

    // Capsule Collider
    QGroupBox* m_CapsuleColliderGroup;
    QLineEdit* m_CapsuleRadius;
    QLineEdit* m_CapsuleHeight;
    QCheckBox* m_CapsuleIsTriggerCB;
    QLineEdit* m_CapsuleFriction;
    QLineEdit* m_CapsuleRestitution;

    // Camera
    QGroupBox* m_CameraGroup;
    QCheckBox* m_CameraPrimary;
    QLineEdit* m_CameraFOV; QLineEdit* m_CameraNear; QLineEdit* m_CameraFar;

    // Mesh
    QGroupBox* m_MeshGroup;
    QComboBox* m_MeshTypeCombo;
    QPushButton* m_MeshColorBtn;
    QPushButton* m_MeshTextureBtn;
    QLabel* m_MeshTextureLabel;
    QPushButton* m_MeshModelBtn;
    QLabel* m_MeshModelLabel;
    QLineEdit* m_MeshMetallicEdit;
    QLineEdit* m_MeshRoughnessEdit;
    QPushButton* m_MeshEmissiveColorBtn;
    QLineEdit* m_MeshEmissiveIntensityEdit;
    QCheckBox* m_MeshCastShadowsCB;
    QCheckBox* m_MeshDoubleSidedCB;

    QLabel* m_EmptyStateLabel;
    QPushButton* m_AddComponentBtn;
    QAction* m_ActAddRigidBody;
    QAction* m_ActAddBoxCollider;
    QAction* m_ActAddSphereCollider;
    QAction* m_ActAddCapsuleCollider;
    QAction* m_ActAddScript;
    QAction* m_ActAddLuaScript;
    QAction* m_ActAddCamera;
    QAction* m_ActAddLight;
    QAction* m_ActAddSkybox;
    QAction* m_ActAddAudio;
    QAction* m_ActAddTerrain;
    QAction* m_ActAddUIWidget;
    QAction* m_ActAddEnvironment;
    QAction* m_ActAddParticleEmitter;

    // Script
    QGroupBox* m_ScriptGroup;
    QComboBox* m_ScriptCombo;

    // Light
    QGroupBox* m_LightGroup;
    QComboBox* m_LightTypeCombo;
    QPushButton* m_LightColorBtn;
    QLineEdit* m_LightIntensity;
    QLineEdit* m_LightRange;
    QCheckBox* m_LightCastShadowsCB;

    // Skybox
    QGroupBox* m_SkyboxGroup;
    QPushButton* m_SkyboxBtnRight;
    QPushButton* m_SkyboxBtnLeft;
    QPushButton* m_SkyboxBtnTop;
    QPushButton* m_SkyboxBtnBottom;
    QPushButton* m_SkyboxBtnFront;
    QPushButton* m_SkyboxBtnBack;


private slots:
    void OnAddSkyboxComponent();
    void OnSkyboxTextureClicked(int faceIndex);
    void OnAddAudioComponent();
    void OnAudioAddTrack();
    void OnAudioRemoveTrack(int index);
    void OnAudioPlayChanged(int state);
    void OnAudioShuffleChanged(int state);
    void OnAudioLoopChanged(int state);
    void OnAudioSettingsChanged();
    void OnAudioPreviewPlay();
    void OnAudioPreviewStop();

    void OnAddLuaScriptComponent();
    void OnLuaSelectScriptClicked();
    void OnLuaNewScriptClicked();
    void OnLuaEnabledChanged(int state);

    void OnAddTerrainComponent();
    void OnTerrainHeightmapClicked();
    void OnTerrainTextureClicked();
    void OnTerrainValuesChanged();

    void OnAddUIWidgetComponent();
    void OnUIWidgetChanged();
    void OnUIWidgetColorClicked();

    void OnAddEnvironmentComponent();
    void OnEnvironmentChanged();
    void OnEnvironmentAmbientColorClicked();
    void OnEnvironmentFogColorClicked();

    void OnAddParticleEmitterComponent();
    void OnParticleEmitterChanged();
    void OnParticleStartColorClicked();
    void OnParticleEndColorClicked();
    void OnParticleBurstClicked();

private:
    // Terrain members
    QGroupBox* m_TerrainGroup;
    QPushButton* m_TerrainHeightmapBtn;
    QLabel* m_TerrainHeightmapLabel;
    QPushButton* m_TerrainTextureBtn;
    QLabel* m_TerrainTextureLabel;
    QLineEdit* m_TerrainSize;
    QLineEdit* m_TerrainHeightScale;
    QLineEdit* m_TerrainResolution;
    QLineEdit* m_TerrainTextureTiling;
    QPushButton* m_OpenTerrainEditorBtn;

private:
    // Audio members
    QGroupBox*   m_AudioGroup;
    QPushButton* m_AudioAddTrackBtn;
    QPushButton* m_AudioPreviewPlayBtn;
    QPushButton* m_AudioPreviewStopBtn;
    QCheckBox*   m_AudioPlayCB;
    QCheckBox*   m_AudioShuffleCB;
    QCheckBox*   m_AudioLoopCB;
    QCheckBox*   m_AudioSpatialCB;
    QLineEdit*   m_AudioVolume;
    QLineEdit*   m_AudioPitch;
    QLineEdit*   m_AudioMinDist;
    QLineEdit*   m_AudioMaxDist;
    QWidget*     m_AudioTrackListWidget;
    QVBoxLayout* m_AudioTrackListLayout;

    // Lua Script members
    QGroupBox*   m_LuaScriptGroup;
    QCheckBox*   m_LuaEnabledCB;
    QLabel*      m_LuaScriptPathLabel;
    QPushButton* m_LuaSelectBtn;
    QPushButton* m_LuaNewBtn;

    // UI Widget members
    QGroupBox*   m_UIWidgetGroup;
    QComboBox*   m_UIWidgetTypeCombo;
    QCheckBox*   m_UIWidgetVisibleCB;
    QLineEdit*   m_UIWidgetTextEdit;
    QLineEdit*   m_UIWidgetPosX;
    QLineEdit*   m_UIWidgetPosY;
    QLineEdit*   m_UIWidgetWidth;
    QLineEdit*   m_UIWidgetHeight;
    QLineEdit*   m_UIWidgetFontSize;
    QLineEdit*   m_UIWidgetValue;
    QPushButton* m_UIWidgetColorBtn;

    // Environment members
    QGroupBox*   m_EnvironmentGroup;
    QPushButton* m_EnvAmbientColorBtn;
    QLineEdit*   m_EnvAmbientIntensity;
    QCheckBox*   m_EnvFogEnabledCB;
    QPushButton* m_EnvFogColorBtn;
    QLineEdit*   m_EnvFogDensity;
    QLineEdit*   m_EnvExposure;

    // Particle Emitter members
    QGroupBox*   m_ParticleGroup;
    QCheckBox*   m_PartPlayingCB;
    QCheckBox*   m_PartLoopCB;
    QCheckBox*   m_PartAdditiveCB;
    QLineEdit*   m_PartRate;
    QLineEdit*   m_PartMax;
    QLineEdit*   m_PartLifetime;
    QLineEdit*   m_PartStartSize;
    QLineEdit*   m_PartEndSize;
    QLineEdit*   m_PartGravity;
    QLineEdit*   m_PartVelX; QLineEdit* m_PartVelY; QLineEdit* m_PartVelZ;
    QLineEdit*   m_PartSpreadX; QLineEdit* m_PartSpreadY; QLineEdit* m_PartSpreadZ;
    QPushButton* m_PartStartColorBtn;
    QPushButton* m_PartEndColorBtn;
    QPushButton* m_PartBurstBtn;

signals:
    void TerrainEditorRequested(Heron::Entity entity);
};


