#pragma once

#include <QDockWidget>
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

private slots:
    void OnTagChanged(const QString& text);
    void OnTransformChanged();
    void OnFixedRotationChanged();
    void OnAddRigidBodyComponent();
    void OnAddBoxColliderComponent();
    void OnAddScriptComponent();
    void OnAddCameraComponent();
    void OnCameraChanged();
    void OnMeshColorClicked();
    void OnMeshTextureClicked();
    void OnMeshTypeChanged(int index);
    void OnMeshModelClicked();
    void OnAddLightComponent();
    void OnLightColorClicked();
    void OnLightIntensityChanged();
private:
    void DrawComponents();

    Heron::Entity m_SelectionContext;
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

    // Collider
    QGroupBox* m_BoxColliderGroup;
    QLineEdit* m_SizeX; QLineEdit* m_SizeY; QLineEdit* m_SizeZ;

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

    QLabel* m_EmptyStateLabel;
    QPushButton* m_AddComponentBtn;
    QAction* m_ActAddRigidBody;
    QAction* m_ActAddBoxCollider;
    QAction* m_ActAddScript;
    QAction* m_ActAddLuaScript;
    QAction* m_ActAddCamera;
    QAction* m_ActAddLight;
    QAction* m_ActAddSkybox;
    QAction* m_ActAddAudio;
    QAction* m_ActAddTerrain;

    // Script
    QGroupBox* m_ScriptGroup;
    QComboBox* m_ScriptCombo;

    // Light
    QGroupBox* m_LightGroup;
    QPushButton* m_LightColorBtn;
    QLineEdit* m_LightIntensity;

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

signals:
    void TerrainEditorRequested(Heron::Entity entity);
};


