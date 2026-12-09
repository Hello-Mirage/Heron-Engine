#include "PropertiesPanel.h"
#include <Heron/Scene/Components.h>
#include <Heron/Scripting/ScriptRegistry.h>
#include <Heron/Audio/AudioSystem.h>
#include <QLabel>
#include <QDoubleValidator>
#include <QColorDialog>
#include <QFileDialog>
#include <Heron/Renderer/Texture.h>
#include <QScrollArea>
#include <QIntValidator>
#include <QMenu>
#include <QAction>
#include <QHBoxLayout>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QInputDialog>

static QWidget* CreateVec3Row(QLineEdit* x, QLineEdit* y, QLineEdit* z, QWidget* parent = nullptr)
{
    QWidget* row = new QWidget(parent);
    QHBoxLayout* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    auto addAxis = [&](const char* axis, const char* bgColor, QLineEdit* edit) {
        QLabel* badge = new QLabel(axis, row);
        badge->setFixedSize(16, 22);
        badge->setAlignment(Qt::AlignCenter);
        badge->setStyleSheet(QString(
            "background-color: %1; color: #FFFFFF; font-weight: 700; font-size: 10px; "
            "border-top-left-radius: 3px; border-bottom-left-radius: 3px;"
        ).arg(bgColor));
        edit->setMinimumWidth(42);
        layout->addWidget(badge);
        layout->addWidget(edit, 1);
    };

    addAxis("X", "#B91C1C", x);
    addAxis("Y", "#15803D", y);
    addAxis("Z", "#1D4ED8", z);
    return row;
}

static void StyleColorButton(QPushButton* btn, const QColor& c)
{
    int luma = (int)(0.299 * c.red() + 0.587 * c.green() + 0.114 * c.blue());
    QString textColor = (luma > 140) ? "#111827" : "#F9FAFB";
    btn->setText(c.name().toUpper());
    btn->setStyleSheet(QString(
        "QPushButton { background-color: %1; color: %2; border: 1px solid #3E4656; "
        "font-weight: 600; font-family: Consolas, monospace; }"
    ).arg(c.name(), textColor));
}

PropertiesPanel::PropertiesPanel(QWidget* parent)
    : QDockWidget("Properties", parent)
{
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    QScrollArea* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);

    m_Container = new QWidget();
    m_MainLayout = new QVBoxLayout(m_Container);
    m_MainLayout->setAlignment(Qt::AlignTop);
    m_MainLayout->setContentsMargins(8, 8, 8, 12);
    m_MainLayout->setSpacing(6);

    QDoubleValidator* validator = new QDoubleValidator(this);

    m_EmptyStateLabel = new QLabel("Select an entity in the Scene Hierarchy\nto inspect and edit its components.");
    m_EmptyStateLabel->setAlignment(Qt::AlignCenter);
    m_EmptyStateLabel->setWordWrap(true);
    m_EmptyStateLabel->setStyleSheet("color: #6B7280; padding: 36px 16px; font-size: 12px;");
    m_MainLayout->addWidget(m_EmptyStateLabel);

    // --- Tag Group ---
    m_TagGroup = new QGroupBox("Entity");
    QFormLayout* tagLayout = new QFormLayout(m_TagGroup);
    tagLayout->setContentsMargins(8, 10, 8, 8);
    tagLayout->setSpacing(6);
    m_TagEdit = new QLineEdit();
    connect(m_TagEdit, &QLineEdit::textEdited, this, &PropertiesPanel::OnTagChanged);
    tagLayout->addRow("Name", m_TagEdit);
    m_MainLayout->addWidget(m_TagGroup);

    // --- Transform Group ---
    m_TransformGroup = new QGroupBox("Transform");
    QFormLayout* transLayout = new QFormLayout(m_TransformGroup);
    transLayout->setContentsMargins(8, 10, 8, 8);
    transLayout->setSpacing(6);
    
    m_PosX = new QLineEdit(); m_PosX->setValidator(validator);
    m_PosY = new QLineEdit(); m_PosY->setValidator(validator);
    m_PosZ = new QLineEdit(); m_PosZ->setValidator(validator);
    m_RotX = new QLineEdit(); m_RotX->setValidator(validator);
    m_RotY = new QLineEdit(); m_RotY->setValidator(validator);
    m_RotZ = new QLineEdit(); m_RotZ->setValidator(validator);
    m_ScaleX = new QLineEdit(); m_ScaleX->setValidator(validator);
    m_ScaleY = new QLineEdit(); m_ScaleY->setValidator(validator);
    m_ScaleZ = new QLineEdit(); m_ScaleZ->setValidator(validator);

    auto connectTransform = [this](QLineEdit* edit) {
        connect(edit, &QLineEdit::textEdited, this, &PropertiesPanel::OnTransformChanged);
        connect(edit, &QLineEdit::editingFinished, this, &PropertiesPanel::OnTransformEditFinished);
    };
    connectTransform(m_PosX); connectTransform(m_PosY); connectTransform(m_PosZ);
    connectTransform(m_RotX); connectTransform(m_RotY); connectTransform(m_RotZ);
    connectTransform(m_ScaleX); connectTransform(m_ScaleY); connectTransform(m_ScaleZ);

    transLayout->addRow("Position", CreateVec3Row(m_PosX, m_PosY, m_PosZ, m_TransformGroup));
    transLayout->addRow("Rotation", CreateVec3Row(m_RotX, m_RotY, m_RotZ, m_TransformGroup));
    transLayout->addRow("Scale",    CreateVec3Row(m_ScaleX, m_ScaleY, m_ScaleZ, m_TransformGroup));
    m_MainLayout->addWidget(m_TransformGroup);

    // --- RigidBody Group ---
    m_RigidBodyGroup = new QGroupBox("RigidBody 3D");
    QFormLayout* rbLayout = new QFormLayout(m_RigidBodyGroup);
    rbLayout->setContentsMargins(8, 10, 8, 8);
    rbLayout->setSpacing(6);
    rbLayout->addRow(new QLabel("Body Type"), new QLabel("Dynamic"));
    m_FixedRotationCB = new QCheckBox();
    m_LinearDampingEdit = new QLineEdit(); m_LinearDampingEdit->setValidator(validator);
    m_AngularDampingEdit = new QLineEdit(); m_AngularDampingEdit->setValidator(validator);
    m_GravityScaleEdit = new QLineEdit(); m_GravityScaleEdit->setValidator(validator);
    connect(m_FixedRotationCB, &QCheckBox::stateChanged, this, &PropertiesPanel::OnFixedRotationChanged);
    connect(m_LinearDampingEdit, &QLineEdit::textEdited, this, &PropertiesPanel::OnRigidBodySettingsChanged);
    connect(m_AngularDampingEdit, &QLineEdit::textEdited, this, &PropertiesPanel::OnRigidBodySettingsChanged);
    connect(m_GravityScaleEdit, &QLineEdit::textEdited, this, &PropertiesPanel::OnRigidBodySettingsChanged);
    rbLayout->addRow("Fixed Rotation", m_FixedRotationCB);
    rbLayout->addRow("Linear Damping", m_LinearDampingEdit);
    rbLayout->addRow("Angular Damping", m_AngularDampingEdit);
    rbLayout->addRow("Gravity Scale", m_GravityScaleEdit);
    m_MainLayout->addWidget(m_RigidBodyGroup);

    // --- Box Collider Group ---
    m_BoxColliderGroup = new QGroupBox("Box Collider 3D");
    QFormLayout* bcLayout = new QFormLayout(m_BoxColliderGroup);
    bcLayout->setContentsMargins(8, 10, 8, 8);
    bcLayout->setSpacing(6);
    m_SizeX = new QLineEdit(); m_SizeX->setValidator(validator);
    m_SizeY = new QLineEdit(); m_SizeY->setValidator(validator);
    m_SizeZ = new QLineEdit(); m_SizeZ->setValidator(validator);
    m_BoxIsTriggerCB = new QCheckBox();
    m_BoxFriction = new QLineEdit(); m_BoxFriction->setValidator(validator);
    m_BoxRestitution = new QLineEdit(); m_BoxRestitution->setValidator(validator);
    connectTransform(m_SizeX); connectTransform(m_SizeY); connectTransform(m_SizeZ);
    connect(m_BoxIsTriggerCB, &QCheckBox::stateChanged, this, &PropertiesPanel::OnTransformChanged);
    connectTransform(m_BoxFriction); connectTransform(m_BoxRestitution);
    bcLayout->addRow("Size", CreateVec3Row(m_SizeX, m_SizeY, m_SizeZ, m_BoxColliderGroup));
    bcLayout->addRow("Is Trigger", m_BoxIsTriggerCB);
    bcLayout->addRow("Friction", m_BoxFriction);
    bcLayout->addRow("Restitution", m_BoxRestitution);
    m_MainLayout->addWidget(m_BoxColliderGroup);

    // --- Sphere Collider Group ---
    m_SphereColliderGroup = new QGroupBox("Sphere Collider 3D");
    QFormLayout* scLayout = new QFormLayout(m_SphereColliderGroup);
    scLayout->setContentsMargins(8, 10, 8, 8);
    scLayout->setSpacing(6);
    m_SphereRadius = new QLineEdit(); m_SphereRadius->setValidator(validator);
    m_SphereIsTriggerCB = new QCheckBox();
    m_SphereFriction = new QLineEdit(); m_SphereFriction->setValidator(validator);
    m_SphereRestitution = new QLineEdit(); m_SphereRestitution->setValidator(validator);
    connect(m_SphereRadius, &QLineEdit::textEdited, this, &PropertiesPanel::OnSphereColliderChanged);
    connect(m_SphereIsTriggerCB, &QCheckBox::stateChanged, this, &PropertiesPanel::OnSphereColliderChanged);
    connect(m_SphereFriction, &QLineEdit::textEdited, this, &PropertiesPanel::OnSphereColliderChanged);
    connect(m_SphereRestitution, &QLineEdit::textEdited, this, &PropertiesPanel::OnSphereColliderChanged);
    scLayout->addRow("Radius", m_SphereRadius);
    scLayout->addRow("Is Trigger", m_SphereIsTriggerCB);
    scLayout->addRow("Friction", m_SphereFriction);
    scLayout->addRow("Restitution", m_SphereRestitution);
    m_MainLayout->addWidget(m_SphereColliderGroup);

    // --- Capsule Collider Group ---
    m_CapsuleColliderGroup = new QGroupBox("Capsule Collider 3D");
    QFormLayout* ccLayout = new QFormLayout(m_CapsuleColliderGroup);
    ccLayout->setContentsMargins(8, 10, 8, 8);
    ccLayout->setSpacing(6);
    m_CapsuleRadius = new QLineEdit(); m_CapsuleRadius->setValidator(validator);
    m_CapsuleHeight = new QLineEdit(); m_CapsuleHeight->setValidator(validator);
    m_CapsuleIsTriggerCB = new QCheckBox();
    m_CapsuleFriction = new QLineEdit(); m_CapsuleFriction->setValidator(validator);
    m_CapsuleRestitution = new QLineEdit(); m_CapsuleRestitution->setValidator(validator);
    connect(m_CapsuleRadius, &QLineEdit::textEdited, this, &PropertiesPanel::OnCapsuleColliderChanged);
    connect(m_CapsuleHeight, &QLineEdit::textEdited, this, &PropertiesPanel::OnCapsuleColliderChanged);
    connect(m_CapsuleIsTriggerCB, &QCheckBox::stateChanged, this, &PropertiesPanel::OnCapsuleColliderChanged);
    connect(m_CapsuleFriction, &QLineEdit::textEdited, this, &PropertiesPanel::OnCapsuleColliderChanged);
    connect(m_CapsuleRestitution, &QLineEdit::textEdited, this, &PropertiesPanel::OnCapsuleColliderChanged);
    ccLayout->addRow("Radius", m_CapsuleRadius);
    ccLayout->addRow("Height", m_CapsuleHeight);
    ccLayout->addRow("Is Trigger", m_CapsuleIsTriggerCB);
    ccLayout->addRow("Friction", m_CapsuleFriction);
    ccLayout->addRow("Restitution", m_CapsuleRestitution);
    m_MainLayout->addWidget(m_CapsuleColliderGroup);

    // --- Script Group ---
    m_ScriptGroup = new QGroupBox("Script");
    QFormLayout* scriptLayout = new QFormLayout(m_ScriptGroup);
    scriptLayout->setContentsMargins(8, 10, 8, 8);
    scriptLayout->setSpacing(6);
    m_ScriptCombo = new QComboBox();
    scriptLayout->addRow("Class", m_ScriptCombo);
    m_MainLayout->addWidget(m_ScriptGroup);

    // --- Camera Group ---
    m_CameraGroup = new QGroupBox("Camera");
    QFormLayout* cameraLayout = new QFormLayout(m_CameraGroup);
    cameraLayout->setContentsMargins(8, 10, 8, 8);
    cameraLayout->setSpacing(6);
    
    m_CameraPrimary = new QCheckBox();
    m_CameraFOV = new QLineEdit(); m_CameraFOV->setValidator(validator);
    m_CameraNear = new QLineEdit(); m_CameraNear->setValidator(validator);
    m_CameraFar = new QLineEdit(); m_CameraFar->setValidator(validator);

    connect(m_CameraPrimary, &QCheckBox::stateChanged, this, &PropertiesPanel::OnCameraChanged);
    connect(m_CameraFOV, &QLineEdit::textEdited, this, &PropertiesPanel::OnCameraChanged);
    connect(m_CameraNear, &QLineEdit::textEdited, this, &PropertiesPanel::OnCameraChanged);
    connect(m_CameraFar, &QLineEdit::textEdited, this, &PropertiesPanel::OnCameraChanged);

    cameraLayout->addRow("Primary", m_CameraPrimary);
    cameraLayout->addRow("FOV", m_CameraFOV);
    cameraLayout->addRow("Near Clip", m_CameraNear);
    cameraLayout->addRow("Far Clip", m_CameraFar);
    m_MainLayout->addWidget(m_CameraGroup);

    // --- Mesh Group ---
    m_MeshGroup = new QGroupBox("Mesh Renderer");
    QFormLayout* meshLayout = new QFormLayout(m_MeshGroup);
    meshLayout->setContentsMargins(8, 10, 8, 8);
    meshLayout->setSpacing(6);
    m_MeshTypeCombo = new QComboBox();
    m_MeshTypeCombo->addItems({"Cube", "Plane", "Cylinder", "Sphere", "Custom"});
    m_MeshColorBtn = new QPushButton("Pick Color");
    m_MeshTextureBtn = new QPushButton("Select Texture...");
    m_MeshTextureLabel = new QLabel("None");
    m_MeshModelBtn = new QPushButton("Select Model (.obj)...");
    m_MeshModelLabel = new QLabel("None");
    m_MeshMetallicEdit = new QLineEdit(); m_MeshMetallicEdit->setValidator(validator);
    m_MeshRoughnessEdit = new QLineEdit(); m_MeshRoughnessEdit->setValidator(validator);
    m_MeshEmissiveColorBtn = new QPushButton("Pick Emissive");
    m_MeshEmissiveIntensityEdit = new QLineEdit(); m_MeshEmissiveIntensityEdit->setValidator(validator);
    m_MeshCastShadowsCB = new QCheckBox("Cast Shadows");
    m_MeshDoubleSidedCB = new QCheckBox("Double-Sided");

    connect(m_MeshTypeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PropertiesPanel::OnMeshTypeChanged);
    connect(m_MeshColorBtn, &QPushButton::clicked, this, &PropertiesPanel::OnMeshColorClicked);
    connect(m_MeshTextureBtn, &QPushButton::clicked, this, &PropertiesPanel::OnMeshTextureClicked);
    connect(m_MeshModelBtn, &QPushButton::clicked, this, &PropertiesPanel::OnMeshModelClicked);
    connect(m_MeshMetallicEdit, &QLineEdit::textEdited, this, &PropertiesPanel::OnMeshMaterialChanged);
    connect(m_MeshRoughnessEdit, &QLineEdit::textEdited, this, &PropertiesPanel::OnMeshMaterialChanged);
    connect(m_MeshEmissiveColorBtn, &QPushButton::clicked, this, &PropertiesPanel::OnMeshEmissiveColorClicked);
    connect(m_MeshEmissiveIntensityEdit, &QLineEdit::textEdited, this, &PropertiesPanel::OnMeshMaterialChanged);
    connect(m_MeshCastShadowsCB, &QCheckBox::stateChanged, this, &PropertiesPanel::OnMeshMaterialChanged);
    connect(m_MeshDoubleSidedCB, &QCheckBox::stateChanged, this, &PropertiesPanel::OnMeshMaterialChanged);

    meshLayout->addRow("Geometry", m_MeshTypeCombo);
    meshLayout->addRow("Model File", m_MeshModelBtn);
    meshLayout->addRow("Active Model", m_MeshModelLabel);
    meshLayout->addRow("Albedo Color", m_MeshColorBtn);
    meshLayout->addRow("Texture", m_MeshTextureBtn);
    meshLayout->addRow("Active Tex", m_MeshTextureLabel);
    meshLayout->addRow("Metallic (0-1)", m_MeshMetallicEdit);
    meshLayout->addRow("Roughness (0-1)", m_MeshRoughnessEdit);
    meshLayout->addRow("Emissive Color", m_MeshEmissiveColorBtn);
    meshLayout->addRow("Emissive Power", m_MeshEmissiveIntensityEdit);
    meshLayout->addRow("Shadows", m_MeshCastShadowsCB);
    meshLayout->addRow("Culling", m_MeshDoubleSidedCB);
    m_MainLayout->addWidget(m_MeshGroup);

    // --- Light Group ---
    m_LightGroup = new QGroupBox("Light");
    QFormLayout* lightLayout = new QFormLayout(m_LightGroup);
    lightLayout->setContentsMargins(8, 10, 8, 8);
    lightLayout->setSpacing(6);
    m_LightTypeCombo = new QComboBox();
    m_LightTypeCombo->addItems({ "Directional", "Point" });
    m_LightColorBtn = new QPushButton("Pick Color");
    m_LightIntensity = new QLineEdit(); m_LightIntensity->setValidator(validator);
    m_LightRange = new QLineEdit(); m_LightRange->setValidator(validator);
    m_LightCastShadowsCB = new QCheckBox("Cast Shadows");

    connect(m_LightTypeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PropertiesPanel::OnLightIntensityChanged);
    connect(m_LightColorBtn, &QPushButton::clicked, this, &PropertiesPanel::OnLightColorClicked);
    connect(m_LightIntensity, &QLineEdit::textEdited, this, &PropertiesPanel::OnLightIntensityChanged);
    connect(m_LightRange, &QLineEdit::textEdited, this, &PropertiesPanel::OnLightIntensityChanged);
    connect(m_LightCastShadowsCB, &QCheckBox::stateChanged, this, &PropertiesPanel::OnLightIntensityChanged);

    lightLayout->addRow("Type", m_LightTypeCombo);
    lightLayout->addRow("Color", m_LightColorBtn);
    lightLayout->addRow("Intensity", m_LightIntensity);
    lightLayout->addRow("Range", m_LightRange);
    lightLayout->addRow("Shadows", m_LightCastShadowsCB);
    m_MainLayout->addWidget(m_LightGroup);

    // --- Environment Group ---
    m_EnvironmentGroup = new QGroupBox("Environment & Fog");
    QFormLayout* envLayout = new QFormLayout(m_EnvironmentGroup);
    envLayout->setContentsMargins(8, 10, 8, 8);
    envLayout->setSpacing(6);
    m_EnvAmbientColorBtn = new QPushButton();
    m_EnvAmbientIntensity = new QLineEdit(); m_EnvAmbientIntensity->setValidator(validator);
    m_EnvFogEnabledCB = new QCheckBox("Enable Distance Fog");
    m_EnvFogColorBtn = new QPushButton();
    m_EnvFogDensity = new QLineEdit(); m_EnvFogDensity->setValidator(validator);
    m_EnvExposure = new QLineEdit(); m_EnvExposure->setValidator(validator);

    connect(m_EnvAmbientColorBtn, &QPushButton::clicked, this, &PropertiesPanel::OnEnvironmentAmbientColorClicked);
    connect(m_EnvAmbientIntensity, &QLineEdit::textEdited, this, &PropertiesPanel::OnEnvironmentChanged);
    connect(m_EnvFogEnabledCB, &QCheckBox::stateChanged, this, &PropertiesPanel::OnEnvironmentChanged);
    connect(m_EnvFogColorBtn, &QPushButton::clicked, this, &PropertiesPanel::OnEnvironmentFogColorClicked);
    connect(m_EnvFogDensity, &QLineEdit::textEdited, this, &PropertiesPanel::OnEnvironmentChanged);
    connect(m_EnvExposure, &QLineEdit::textEdited, this, &PropertiesPanel::OnEnvironmentChanged);

    envLayout->addRow("Ambient Color", m_EnvAmbientColorBtn);
    envLayout->addRow("Ambient Intensity", m_EnvAmbientIntensity);
    envLayout->addRow("Distance Fog", m_EnvFogEnabledCB);
    envLayout->addRow("Fog Color", m_EnvFogColorBtn);
    envLayout->addRow("Fog Density", m_EnvFogDensity);
    envLayout->addRow("Exposure", m_EnvExposure);
    m_MainLayout->addWidget(m_EnvironmentGroup);

    // --- Skybox Group ---
    m_SkyboxGroup = new QGroupBox("Skybox");
    QFormLayout* skyboxLayout = new QFormLayout(m_SkyboxGroup);
    skyboxLayout->setContentsMargins(8, 10, 8, 8);
    skyboxLayout->setSpacing(6);
    m_SkyboxBtnRight = new QPushButton("Select Right...");
    m_SkyboxBtnLeft = new QPushButton("Select Left...");
    m_SkyboxBtnTop = new QPushButton("Select Top...");
    m_SkyboxBtnBottom = new QPushButton("Select Bottom...");
    m_SkyboxBtnFront = new QPushButton("Select Front...");
    m_SkyboxBtnBack = new QPushButton("Select Back...");

    connect(m_SkyboxBtnRight, &QPushButton::clicked, this, [this]() { OnSkyboxTextureClicked(0); });
    connect(m_SkyboxBtnLeft, &QPushButton::clicked, this, [this]() { OnSkyboxTextureClicked(1); });
    connect(m_SkyboxBtnTop, &QPushButton::clicked, this, [this]() { OnSkyboxTextureClicked(2); });
    connect(m_SkyboxBtnBottom, &QPushButton::clicked, this, [this]() { OnSkyboxTextureClicked(3); });
    connect(m_SkyboxBtnFront, &QPushButton::clicked, this, [this]() { OnSkyboxTextureClicked(4); });
    connect(m_SkyboxBtnBack, &QPushButton::clicked, this, [this]() { OnSkyboxTextureClicked(5); });

    skyboxLayout->addRow("Right (+X)", m_SkyboxBtnRight);
    skyboxLayout->addRow("Left (-X)", m_SkyboxBtnLeft);
    skyboxLayout->addRow("Top (+Y)", m_SkyboxBtnTop);
    skyboxLayout->addRow("Bottom (-Y)", m_SkyboxBtnBottom);
    skyboxLayout->addRow("Front (+Z)", m_SkyboxBtnFront);
    skyboxLayout->addRow("Back (-Z)", m_SkyboxBtnBack);
    m_MainLayout->addWidget(m_SkyboxGroup);

    // --- Audio Group ---
    m_AudioGroup = new QGroupBox("Audio Source");
    QVBoxLayout* audioGroupLayout = new QVBoxLayout(m_AudioGroup);
    audioGroupLayout->setContentsMargins(8, 10, 8, 8);
    audioGroupLayout->setSpacing(6);

    QHBoxLayout* audioCtrlRow = new QHBoxLayout();
    m_AudioPlayCB   = new QCheckBox("Play on Start");
    m_AudioShuffleCB= new QCheckBox("Shuffle");
    m_AudioLoopCB   = new QCheckBox("Loop");
    m_AudioSpatialCB= new QCheckBox("3D");
    audioCtrlRow->addWidget(m_AudioPlayCB);
    audioCtrlRow->addWidget(m_AudioShuffleCB);
    audioCtrlRow->addWidget(m_AudioLoopCB);
    audioCtrlRow->addWidget(m_AudioSpatialCB);
    audioGroupLayout->addLayout(audioCtrlRow);

    QFormLayout* audioParamsForm = new QFormLayout();
    audioParamsForm->setSpacing(4);
    m_AudioVolume = new QLineEdit(); m_AudioVolume->setValidator(validator);
    m_AudioPitch  = new QLineEdit(); m_AudioPitch->setValidator(validator);
    m_AudioMinDist = new QLineEdit(); m_AudioMinDist->setValidator(validator);
    m_AudioMaxDist = new QLineEdit(); m_AudioMaxDist->setValidator(validator);
    audioParamsForm->addRow("Volume", m_AudioVolume);
    audioParamsForm->addRow("Pitch", m_AudioPitch);
    audioParamsForm->addRow("Min Dist", m_AudioMinDist);
    audioParamsForm->addRow("Max Dist", m_AudioMaxDist);
    audioGroupLayout->addLayout(audioParamsForm);

    connect(m_AudioPlayCB,    &QCheckBox::stateChanged, this, &PropertiesPanel::OnAudioPlayChanged);
    connect(m_AudioShuffleCB, &QCheckBox::stateChanged, this, &PropertiesPanel::OnAudioShuffleChanged);
    connect(m_AudioLoopCB,    &QCheckBox::stateChanged, this, &PropertiesPanel::OnAudioLoopChanged);
    connect(m_AudioSpatialCB, &QCheckBox::stateChanged, this, &PropertiesPanel::OnAudioSettingsChanged);
    connect(m_AudioVolume,    &QLineEdit::textEdited,   this, &PropertiesPanel::OnAudioSettingsChanged);
    connect(m_AudioPitch,     &QLineEdit::textEdited,   this, &PropertiesPanel::OnAudioSettingsChanged);
    connect(m_AudioMinDist,   &QLineEdit::textEdited,   this, &PropertiesPanel::OnAudioSettingsChanged);
    connect(m_AudioMaxDist,   &QLineEdit::textEdited,   this, &PropertiesPanel::OnAudioSettingsChanged);

    m_AudioTrackListWidget = new QWidget();
    m_AudioTrackListLayout = new QVBoxLayout(m_AudioTrackListWidget);
    m_AudioTrackListLayout->setContentsMargins(0, 0, 0, 0);
    m_AudioTrackListLayout->setSpacing(3);
    audioGroupLayout->addWidget(m_AudioTrackListWidget);

    m_AudioAddTrackBtn = new QPushButton("+ Add Audio Clip");
    connect(m_AudioAddTrackBtn, &QPushButton::clicked, this, &PropertiesPanel::OnAudioAddTrack);
    audioGroupLayout->addWidget(m_AudioAddTrackBtn);

    QHBoxLayout* previewRow = new QHBoxLayout();
    m_AudioPreviewPlayBtn = new QPushButton("Test Sound");
    m_AudioPreviewStopBtn = new QPushButton("Stop");
    connect(m_AudioPreviewPlayBtn, &QPushButton::clicked, this, &PropertiesPanel::OnAudioPreviewPlay);
    connect(m_AudioPreviewStopBtn, &QPushButton::clicked, this, &PropertiesPanel::OnAudioPreviewStop);
    previewRow->addWidget(m_AudioPreviewPlayBtn);
    previewRow->addWidget(m_AudioPreviewStopBtn);
    audioGroupLayout->addLayout(previewRow);

    m_MainLayout->addWidget(m_AudioGroup);

    // --- Lua Script Group ---
    m_LuaScriptGroup = new QGroupBox("Lua Script");
    QVBoxLayout* luaLayout = new QVBoxLayout(m_LuaScriptGroup);
    luaLayout->setContentsMargins(8, 10, 8, 8);
    luaLayout->setSpacing(6);

    m_LuaEnabledCB = new QCheckBox("Enabled");
    connect(m_LuaEnabledCB, &QCheckBox::stateChanged, this, &PropertiesPanel::OnLuaEnabledChanged);
    luaLayout->addWidget(m_LuaEnabledCB);

    m_LuaScriptPathLabel = new QLabel("No script assigned");
    m_LuaScriptPathLabel->setStyleSheet("color: #9CA3AF;");
    luaLayout->addWidget(m_LuaScriptPathLabel);

    QHBoxLayout* luaBtnRow = new QHBoxLayout();
    m_LuaSelectBtn = new QPushButton("Select .lua...");
    m_LuaNewBtn = new QPushButton("New Script...");
    connect(m_LuaSelectBtn, &QPushButton::clicked, this, &PropertiesPanel::OnLuaSelectScriptClicked);
    connect(m_LuaNewBtn, &QPushButton::clicked, this, &PropertiesPanel::OnLuaNewScriptClicked);
    luaBtnRow->addWidget(m_LuaSelectBtn);
    luaBtnRow->addWidget(m_LuaNewBtn);
    luaLayout->addLayout(luaBtnRow);

    m_MainLayout->addWidget(m_LuaScriptGroup);

    // --- Terrain Group ---
    m_TerrainGroup = new QGroupBox("Terrain");
    QFormLayout* terrainLayout = new QFormLayout(m_TerrainGroup);
    terrainLayout->setContentsMargins(8, 10, 8, 8);
    terrainLayout->setSpacing(6);
    m_TerrainHeightmapBtn = new QPushButton("Select Heightmap...");
    m_TerrainHeightmapLabel = new QLabel("None");
    m_TerrainTextureBtn = new QPushButton("Select Texture...");
    m_TerrainTextureLabel = new QLabel("None");
    
    m_TerrainSize = new QLineEdit(); m_TerrainSize->setValidator(validator);
    m_TerrainHeightScale = new QLineEdit(); m_TerrainHeightScale->setValidator(validator);
    m_TerrainResolution = new QLineEdit(); m_TerrainResolution->setValidator(new QIntValidator(this));
    m_TerrainTextureTiling = new QLineEdit(); m_TerrainTextureTiling->setValidator(validator);

    connect(m_TerrainHeightmapBtn, &QPushButton::clicked, this, &PropertiesPanel::OnTerrainHeightmapClicked);
    connect(m_TerrainTextureBtn, &QPushButton::clicked, this, &PropertiesPanel::OnTerrainTextureClicked);
    connect(m_TerrainSize, &QLineEdit::textEdited, this, &PropertiesPanel::OnTerrainValuesChanged);
    connect(m_TerrainHeightScale, &QLineEdit::textEdited, this, &PropertiesPanel::OnTerrainValuesChanged);
    connect(m_TerrainResolution, &QLineEdit::textEdited, this, &PropertiesPanel::OnTerrainValuesChanged);
    connect(m_TerrainTextureTiling, &QLineEdit::textEdited, this, &PropertiesPanel::OnTerrainValuesChanged);

    terrainLayout->addRow("Heightmap", m_TerrainHeightmapBtn);
    terrainLayout->addRow("Current Map", m_TerrainHeightmapLabel);
    terrainLayout->addRow("Texture", m_TerrainTextureBtn);
    terrainLayout->addRow("Current Tex", m_TerrainTextureLabel);
    terrainLayout->addRow("Size", m_TerrainSize);
    terrainLayout->addRow("Height Scale", m_TerrainHeightScale);
    terrainLayout->addRow("Resolution", m_TerrainResolution);
    terrainLayout->addRow("Tex Tiling", m_TerrainTextureTiling);

    m_OpenTerrainEditorBtn = new QPushButton("Open Terrain Sculptor");
    connect(m_OpenTerrainEditorBtn, &QPushButton::clicked, this, [this]() {
        if (m_SelectionContext) emit TerrainEditorRequested(m_SelectionContext);
    });
    terrainLayout->addRow("", m_OpenTerrainEditorBtn);

    m_MainLayout->addWidget(m_TerrainGroup);

    // --- UI Widget Group ---
    m_UIWidgetGroup = new QGroupBox("UI Widget");
    QFormLayout* uiWidgetLayout = new QFormLayout(m_UIWidgetGroup);
    uiWidgetLayout->setContentsMargins(8, 10, 8, 8);
    uiWidgetLayout->setSpacing(6);

    m_UIWidgetTypeCombo = new QComboBox();
    m_UIWidgetTypeCombo->addItems({ "Text", "Panel", "Progress Bar", "Crosshair" });
    m_UIWidgetVisibleCB = new QCheckBox("Visible");
    m_UIWidgetTextEdit = new QLineEdit();

    QHBoxLayout* uiPosRow = new QHBoxLayout();
    uiPosRow->setContentsMargins(0, 0, 0, 0);
    m_UIWidgetPosX = new QLineEdit(); m_UIWidgetPosX->setValidator(validator);
    m_UIWidgetPosY = new QLineEdit(); m_UIWidgetPosY->setValidator(validator);
    uiPosRow->addWidget(new QLabel("X")); uiPosRow->addWidget(m_UIWidgetPosX);
    uiPosRow->addWidget(new QLabel("Y")); uiPosRow->addWidget(m_UIWidgetPosY);

    QHBoxLayout* uiSizeRow = new QHBoxLayout();
    uiSizeRow->setContentsMargins(0, 0, 0, 0);
    m_UIWidgetWidth = new QLineEdit(); m_UIWidgetWidth->setValidator(validator);
    m_UIWidgetHeight = new QLineEdit(); m_UIWidgetHeight->setValidator(validator);
    uiSizeRow->addWidget(new QLabel("W")); uiSizeRow->addWidget(m_UIWidgetWidth);
    uiSizeRow->addWidget(new QLabel("H")); uiSizeRow->addWidget(m_UIWidgetHeight);

    m_UIWidgetFontSize = new QLineEdit(); m_UIWidgetFontSize->setValidator(validator);
    m_UIWidgetValue = new QLineEdit(); m_UIWidgetValue->setValidator(validator);
    m_UIWidgetColorBtn = new QPushButton();

    connect(m_UIWidgetTypeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PropertiesPanel::OnUIWidgetChanged);
    connect(m_UIWidgetVisibleCB, &QCheckBox::stateChanged, this, &PropertiesPanel::OnUIWidgetChanged);
    connect(m_UIWidgetTextEdit, &QLineEdit::textEdited, this, &PropertiesPanel::OnUIWidgetChanged);
    connect(m_UIWidgetPosX, &QLineEdit::textEdited, this, &PropertiesPanel::OnUIWidgetChanged);
    connect(m_UIWidgetPosY, &QLineEdit::textEdited, this, &PropertiesPanel::OnUIWidgetChanged);
    connect(m_UIWidgetWidth, &QLineEdit::textEdited, this, &PropertiesPanel::OnUIWidgetChanged);
    connect(m_UIWidgetHeight, &QLineEdit::textEdited, this, &PropertiesPanel::OnUIWidgetChanged);
    connect(m_UIWidgetFontSize, &QLineEdit::textEdited, this, &PropertiesPanel::OnUIWidgetChanged);
    connect(m_UIWidgetValue, &QLineEdit::textEdited, this, &PropertiesPanel::OnUIWidgetChanged);
    connect(m_UIWidgetColorBtn, &QPushButton::clicked, this, &PropertiesPanel::OnUIWidgetColorClicked);

    uiWidgetLayout->addRow("Type", m_UIWidgetTypeCombo);
    uiWidgetLayout->addRow("Visible", m_UIWidgetVisibleCB);
    uiWidgetLayout->addRow("Text", m_UIWidgetTextEdit);
    uiWidgetLayout->addRow("Position", uiPosRow);
    uiWidgetLayout->addRow("Size", uiSizeRow);
    uiWidgetLayout->addRow("Font Size", m_UIWidgetFontSize);
    uiWidgetLayout->addRow("Value (0-1)", m_UIWidgetValue);
    uiWidgetLayout->addRow("Color", m_UIWidgetColorBtn);

    m_MainLayout->addWidget(m_UIWidgetGroup);

    // --- Particle Emitter Group ---
    m_ParticleGroup = new QGroupBox("Particle Emitter");
    QFormLayout* partLayout = new QFormLayout(m_ParticleGroup);
    partLayout->setContentsMargins(8, 10, 8, 8);
    partLayout->setSpacing(6);

    m_PartPlayingCB = new QCheckBox("Playing");
    m_PartLoopCB = new QCheckBox("Loop");
    m_PartAdditiveCB = new QCheckBox("Additive Glow");
    m_PartRate = new QLineEdit(); m_PartRate->setValidator(validator);
    m_PartMax = new QLineEdit(); m_PartMax->setValidator(new QIntValidator(1, 5000, this));
    m_PartLifetime = new QLineEdit(); m_PartLifetime->setValidator(validator);
    m_PartStartSize = new QLineEdit(); m_PartStartSize->setValidator(validator);
    m_PartEndSize = new QLineEdit(); m_PartEndSize->setValidator(validator);
    m_PartGravity = new QLineEdit(); m_PartGravity->setValidator(validator);
    m_PartVelX = new QLineEdit(); m_PartVelX->setValidator(validator);
    m_PartVelY = new QLineEdit(); m_PartVelY->setValidator(validator);
    m_PartVelZ = new QLineEdit(); m_PartVelZ->setValidator(validator);
    m_PartSpreadX = new QLineEdit(); m_PartSpreadX->setValidator(validator);
    m_PartSpreadY = new QLineEdit(); m_PartSpreadY->setValidator(validator);
    m_PartSpreadZ = new QLineEdit(); m_PartSpreadZ->setValidator(validator);
    m_PartStartColorBtn = new QPushButton();
    m_PartEndColorBtn = new QPushButton();
    m_PartBurstBtn = new QPushButton("Burst 25 Particles");

    connect(m_PartPlayingCB, &QCheckBox::stateChanged, this, &PropertiesPanel::OnParticleEmitterChanged);
    connect(m_PartLoopCB, &QCheckBox::stateChanged, this, &PropertiesPanel::OnParticleEmitterChanged);
    connect(m_PartAdditiveCB, &QCheckBox::stateChanged, this, &PropertiesPanel::OnParticleEmitterChanged);
    connect(m_PartRate, &QLineEdit::textEdited, this, &PropertiesPanel::OnParticleEmitterChanged);
    connect(m_PartMax, &QLineEdit::textEdited, this, &PropertiesPanel::OnParticleEmitterChanged);
    connect(m_PartLifetime, &QLineEdit::textEdited, this, &PropertiesPanel::OnParticleEmitterChanged);
    connect(m_PartStartSize, &QLineEdit::textEdited, this, &PropertiesPanel::OnParticleEmitterChanged);
    connect(m_PartEndSize, &QLineEdit::textEdited, this, &PropertiesPanel::OnParticleEmitterChanged);
    connect(m_PartGravity, &QLineEdit::textEdited, this, &PropertiesPanel::OnParticleEmitterChanged);
    connect(m_PartVelX, &QLineEdit::textEdited, this, &PropertiesPanel::OnParticleEmitterChanged);
    connect(m_PartVelY, &QLineEdit::textEdited, this, &PropertiesPanel::OnParticleEmitterChanged);
    connect(m_PartVelZ, &QLineEdit::textEdited, this, &PropertiesPanel::OnParticleEmitterChanged);
    connect(m_PartSpreadX, &QLineEdit::textEdited, this, &PropertiesPanel::OnParticleEmitterChanged);
    connect(m_PartSpreadY, &QLineEdit::textEdited, this, &PropertiesPanel::OnParticleEmitterChanged);
    connect(m_PartSpreadZ, &QLineEdit::textEdited, this, &PropertiesPanel::OnParticleEmitterChanged);
    connect(m_PartStartColorBtn, &QPushButton::clicked, this, &PropertiesPanel::OnParticleStartColorClicked);
    connect(m_PartEndColorBtn, &QPushButton::clicked, this, &PropertiesPanel::OnParticleEndColorClicked);
    connect(m_PartBurstBtn, &QPushButton::clicked, this, &PropertiesPanel::OnParticleBurstClicked);

    partLayout->addRow("Playing", m_PartPlayingCB);
    partLayout->addRow("Loop", m_PartLoopCB);
    partLayout->addRow("Blend", m_PartAdditiveCB);
    partLayout->addRow("Emit Rate", m_PartRate);
    partLayout->addRow("Max Count", m_PartMax);
    partLayout->addRow("Lifetime", m_PartLifetime);
    partLayout->addRow("Start Size", m_PartStartSize);
    partLayout->addRow("End Size", m_PartEndSize);
    partLayout->addRow("Gravity", m_PartGravity);
    partLayout->addRow("Velocity", CreateVec3Row(m_PartVelX, m_PartVelY, m_PartVelZ, m_ParticleGroup));
    partLayout->addRow("Spread", CreateVec3Row(m_PartSpreadX, m_PartSpreadY, m_PartSpreadZ, m_ParticleGroup));
    partLayout->addRow("Start Color", m_PartStartColorBtn);
    partLayout->addRow("End Color", m_PartEndColorBtn);
    partLayout->addRow("", m_PartBurstBtn);
    m_MainLayout->addWidget(m_ParticleGroup);

    // --- Unified Add Component Menu Button ---
    m_AddComponentBtn = new QPushButton("Add Component");
    m_AddComponentBtn->setProperty("variant", "primary");
    QMenu* addMenu = new QMenu(m_AddComponentBtn);
    m_ActAddRigidBody   = addMenu->addAction("RigidBody 3D");
    m_ActAddBoxCollider = addMenu->addAction("Box Collider 3D");
    m_ActAddSphereCollider = addMenu->addAction("Sphere Collider 3D");
    m_ActAddCapsuleCollider = addMenu->addAction("Capsule Collider 3D");
    m_ActAddScript      = addMenu->addAction("Native C++ Script");
    m_ActAddLuaScript   = addMenu->addAction("Lua Script");
    m_ActAddCamera      = addMenu->addAction("Camera");
    m_ActAddLight       = addMenu->addAction("Light");
    m_ActAddSkybox      = addMenu->addAction("Skybox");
    m_ActAddAudio       = addMenu->addAction("Audio Source");
    m_ActAddTerrain     = addMenu->addAction("Terrain");
    m_ActAddUIWidget    = addMenu->addAction("UI Widget");
    m_ActAddEnvironment = addMenu->addAction("Environment & Fog");
    m_ActAddParticleEmitter = addMenu->addAction("Particle Emitter");

    connect(m_ActAddRigidBody,   &QAction::triggered, this, &PropertiesPanel::OnAddRigidBodyComponent);
    connect(m_ActAddBoxCollider, &QAction::triggered, this, &PropertiesPanel::OnAddBoxColliderComponent);
    connect(m_ActAddSphereCollider, &QAction::triggered, this, &PropertiesPanel::OnAddSphereColliderComponent);
    connect(m_ActAddCapsuleCollider, &QAction::triggered, this, &PropertiesPanel::OnAddCapsuleColliderComponent);
    connect(m_ActAddScript,      &QAction::triggered, this, &PropertiesPanel::OnAddScriptComponent);
    connect(m_ActAddLuaScript,   &QAction::triggered, this, &PropertiesPanel::OnAddLuaScriptComponent);
    connect(m_ActAddCamera,      &QAction::triggered, this, &PropertiesPanel::OnAddCameraComponent);
    connect(m_ActAddLight,       &QAction::triggered, this, &PropertiesPanel::OnAddLightComponent);
    connect(m_ActAddSkybox,      &QAction::triggered, this, &PropertiesPanel::OnAddSkyboxComponent);
    connect(m_ActAddAudio,       &QAction::triggered, this, &PropertiesPanel::OnAddAudioComponent);
    connect(m_ActAddTerrain,     &QAction::triggered, this, &PropertiesPanel::OnAddTerrainComponent);
    connect(m_ActAddUIWidget,    &QAction::triggered, this, &PropertiesPanel::OnAddUIWidgetComponent);
    connect(m_ActAddEnvironment, &QAction::triggered, this, &PropertiesPanel::OnAddEnvironmentComponent);
    connect(m_ActAddParticleEmitter, &QAction::triggered, this, &PropertiesPanel::OnAddParticleEmitterComponent);

    m_AddComponentBtn->setMenu(addMenu);
    m_MainLayout->addSpacing(6);
    m_MainLayout->addWidget(m_AddComponentBtn);

    scrollArea->setWidget(m_Container);
    setWidget(scrollArea);
    DrawComponents();
}


void PropertiesPanel::SetEntity(Heron::Entity entity)
{
    m_SelectionContext = entity;
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::TransformComponent>()) {
        auto& t = m_SelectionContext.GetComponent<Heron::TransformComponent>();
        m_CachedPos = glm::vec3(t.Translation[0], t.Translation[1], t.Translation[2]);
        m_CachedRot = glm::vec3(t.Rotation[0], t.Rotation[1], t.Rotation[2]);
        m_CachedScale = glm::vec3(t.Scale[0], t.Scale[1], t.Scale[2]);
    }
    DrawComponents();
}

void PropertiesPanel::UpdateValues()
{
    if (!m_SelectionContext) return;

    if (m_SelectionContext.HasComponent<Heron::TransformComponent>()) {
        auto& transform = m_SelectionContext.GetComponent<Heron::TransformComponent>();
        m_CachedPos = glm::vec3(transform.Translation[0], transform.Translation[1], transform.Translation[2]);
        m_CachedRot = glm::vec3(transform.Rotation[0], transform.Rotation[1], transform.Rotation[2]);
        m_CachedScale = glm::vec3(transform.Scale[0], transform.Scale[1], transform.Scale[2]);
        
        // Block signals to prevent recursive updates
        m_PosX->blockSignals(true); m_PosY->blockSignals(true); m_PosZ->blockSignals(true);
        m_RotX->blockSignals(true); m_RotY->blockSignals(true); m_RotZ->blockSignals(true);
        m_ScaleX->blockSignals(true); m_ScaleY->blockSignals(true); m_ScaleZ->blockSignals(true);

        m_PosX->setText(QString::number(transform.Translation[0]));
        m_PosY->setText(QString::number(transform.Translation[1]));
        m_PosZ->setText(QString::number(transform.Translation[2]));
        m_RotX->setText(QString::number(glm::degrees(transform.Rotation[0])));
        m_RotY->setText(QString::number(glm::degrees(transform.Rotation[1])));
        m_RotZ->setText(QString::number(glm::degrees(transform.Rotation[2])));
        m_ScaleX->setText(QString::number(transform.Scale[0]));
        m_ScaleY->setText(QString::number(transform.Scale[1]));
        m_ScaleZ->setText(QString::number(transform.Scale[2]));

        m_PosX->blockSignals(false); m_PosY->blockSignals(false); m_PosZ->blockSignals(false);
        m_RotX->blockSignals(false); m_RotY->blockSignals(false); m_RotZ->blockSignals(false);
        m_ScaleX->blockSignals(false); m_ScaleY->blockSignals(false); m_ScaleZ->blockSignals(false);
    }
}

void PropertiesPanel::DrawComponents()
{
    if (!m_SelectionContext) {
        m_EmptyStateLabel->show();
        m_TagGroup->hide();
        m_TransformGroup->hide();
        m_RigidBodyGroup->hide();
        m_BoxColliderGroup->hide();
        m_SphereColliderGroup->hide();
        m_CapsuleColliderGroup->hide();
        m_ScriptGroup->hide();
        m_CameraGroup->hide();
        m_MeshGroup->hide();
        m_LightGroup->hide();
        m_SkyboxGroup->hide();
        m_AudioGroup->hide();
        m_LuaScriptGroup->hide();
        m_TerrainGroup->hide();
        m_UIWidgetGroup->hide();
        m_EnvironmentGroup->hide();
        m_ParticleGroup->hide();
        m_AddComponentBtn->hide();
        return;
    }

    m_EmptyStateLabel->hide();
    m_AddComponentBtn->show();


    if (m_SelectionContext.HasComponent<Heron::TagComponent>()) {
        auto& tag = m_SelectionContext.GetComponent<Heron::TagComponent>().Tag;
        m_TagEdit->setText(QString::fromStdString(tag));
        m_TagGroup->show();
    } else {
        m_TagGroup->hide();
    }

    if (m_SelectionContext.HasComponent<Heron::TransformComponent>()) {
        auto& transform = m_SelectionContext.GetComponent<Heron::TransformComponent>();
        m_PosX->setText(QString::number(transform.Translation[0]));
        m_PosY->setText(QString::number(transform.Translation[1]));
        m_PosZ->setText(QString::number(transform.Translation[2]));
        m_RotX->setText(QString::number(transform.Rotation[0] * 180.0f / 3.14159265f));
        m_RotY->setText(QString::number(transform.Rotation[1] * 180.0f / 3.14159265f));
        m_RotZ->setText(QString::number(transform.Rotation[2] * 180.0f / 3.14159265f));
        m_ScaleX->setText(QString::number(transform.Scale[0]));
        m_ScaleY->setText(QString::number(transform.Scale[1]));
        m_ScaleZ->setText(QString::number(transform.Scale[2]));
        m_TransformGroup->show();
    } else {
        m_TransformGroup->hide();
    }

    if (m_SelectionContext.HasComponent<Heron::RigidBody3DComponent>()) {
        auto& rb = m_SelectionContext.GetComponent<Heron::RigidBody3DComponent>();
        m_FixedRotationCB->blockSignals(true);
        m_LinearDampingEdit->blockSignals(true);
        m_AngularDampingEdit->blockSignals(true);
        m_GravityScaleEdit->blockSignals(true);
        m_FixedRotationCB->setChecked(rb.FixedRotation);
        m_LinearDampingEdit->setText(QString::number(rb.LinearDamping));
        m_AngularDampingEdit->setText(QString::number(rb.AngularDamping));
        m_GravityScaleEdit->setText(QString::number(rb.GravityScale));
        m_FixedRotationCB->blockSignals(false);
        m_LinearDampingEdit->blockSignals(false);
        m_AngularDampingEdit->blockSignals(false);
        m_GravityScaleEdit->blockSignals(false);
        m_RigidBodyGroup->show();
        m_ActAddRigidBody->setVisible(false);
    } else {
        m_RigidBodyGroup->hide();
        m_ActAddRigidBody->setVisible(true);
    }

    if (m_SelectionContext.HasComponent<Heron::BoxCollider3DComponent>()) {
        auto& collider = m_SelectionContext.GetComponent<Heron::BoxCollider3DComponent>();
        m_SizeX->blockSignals(true); m_SizeY->blockSignals(true); m_SizeZ->blockSignals(true);
        m_BoxIsTriggerCB->blockSignals(true); m_BoxFriction->blockSignals(true); m_BoxRestitution->blockSignals(true);
        m_SizeX->setText(QString::number(collider.HalfSize[0] * 2.0f));
        m_SizeY->setText(QString::number(collider.HalfSize[1] * 2.0f));
        m_SizeZ->setText(QString::number(collider.HalfSize[2] * 2.0f));
        m_BoxIsTriggerCB->setChecked(collider.IsTrigger);
        m_BoxFriction->setText(QString::number(collider.Friction));
        m_BoxRestitution->setText(QString::number(collider.Restitution));
        m_SizeX->blockSignals(false); m_SizeY->blockSignals(false); m_SizeZ->blockSignals(false);
        m_BoxIsTriggerCB->blockSignals(false); m_BoxFriction->blockSignals(false); m_BoxRestitution->blockSignals(false);
        m_BoxColliderGroup->show();
        m_ActAddBoxCollider->setVisible(false);
    } else {
        m_BoxColliderGroup->hide();
        m_ActAddBoxCollider->setVisible(true);
    }

    if (m_SelectionContext.HasComponent<Heron::SphereCollider3DComponent>()) {
        auto& sc = m_SelectionContext.GetComponent<Heron::SphereCollider3DComponent>();
        m_SphereRadius->blockSignals(true);
        m_SphereIsTriggerCB->blockSignals(true);
        m_SphereFriction->blockSignals(true);
        m_SphereRestitution->blockSignals(true);
        m_SphereRadius->setText(QString::number(sc.Radius));
        m_SphereIsTriggerCB->setChecked(sc.IsTrigger);
        m_SphereFriction->setText(QString::number(sc.Friction));
        m_SphereRestitution->setText(QString::number(sc.Restitution));
        m_SphereRadius->blockSignals(false);
        m_SphereIsTriggerCB->blockSignals(false);
        m_SphereFriction->blockSignals(false);
        m_SphereRestitution->blockSignals(false);
        m_SphereColliderGroup->show();
        m_ActAddSphereCollider->setVisible(false);
    } else {
        m_SphereColliderGroup->hide();
        m_ActAddSphereCollider->setVisible(true);
    }

    if (m_SelectionContext.HasComponent<Heron::CapsuleCollider3DComponent>()) {
        auto& cc = m_SelectionContext.GetComponent<Heron::CapsuleCollider3DComponent>();
        m_CapsuleRadius->blockSignals(true);
        m_CapsuleHeight->blockSignals(true);
        m_CapsuleIsTriggerCB->blockSignals(true);
        m_CapsuleFriction->blockSignals(true);
        m_CapsuleRestitution->blockSignals(true);
        m_CapsuleRadius->setText(QString::number(cc.Radius));
        m_CapsuleHeight->setText(QString::number(cc.Height));
        m_CapsuleIsTriggerCB->setChecked(cc.IsTrigger);
        m_CapsuleFriction->setText(QString::number(cc.Friction));
        m_CapsuleRestitution->setText(QString::number(cc.Restitution));
        m_CapsuleRadius->blockSignals(false);
        m_CapsuleHeight->blockSignals(false);
        m_CapsuleIsTriggerCB->blockSignals(false);
        m_CapsuleFriction->blockSignals(false);
        m_CapsuleRestitution->blockSignals(false);
        m_CapsuleColliderGroup->show();
        m_ActAddCapsuleCollider->setVisible(false);
    } else {
        m_CapsuleColliderGroup->hide();
        m_ActAddCapsuleCollider->setVisible(true);
    }

    if (m_SelectionContext.HasComponent<Heron::NativeScriptComponent>()) {
        auto& nsc = m_SelectionContext.GetComponent<Heron::NativeScriptComponent>();
        
        // Populate combo box with registered script names
        m_ScriptCombo->blockSignals(true);
        m_ScriptCombo->clear();
        auto names = Heron::ScriptRegistry::GetRegisteredNames();
        int currentIdx = 0;
        for (int i = 0; i < (int)names.size(); i++) {
            m_ScriptCombo->addItem(QString::fromStdString(names[i]));
            if (names[i] == nsc.ScriptName)
                currentIdx = i;
        }
        m_ScriptCombo->setCurrentIndex(currentIdx);
        m_ScriptCombo->blockSignals(false);

        // Connect combo change to update script name
        disconnect(m_ScriptCombo, nullptr, nullptr, nullptr);
        connect(m_ScriptCombo, &QComboBox::currentTextChanged, this, [this](const QString& text) {
            if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::NativeScriptComponent>()) {
                m_SelectionContext.GetComponent<Heron::NativeScriptComponent>().ScriptName = text.toStdString();
            }
        });

        m_ScriptGroup->show();
        m_ActAddScript->setVisible(false);
    } else {
        m_ScriptGroup->hide();
        m_ActAddScript->setVisible(true);
    }

    if (m_SelectionContext.HasComponent<Heron::CameraComponent>()) {
        auto& camera = m_SelectionContext.GetComponent<Heron::CameraComponent>();
        m_CameraPrimary->blockSignals(true);
        m_CameraFOV->blockSignals(true);
        m_CameraNear->blockSignals(true);
        m_CameraFar->blockSignals(true);
        
        m_CameraPrimary->setChecked(camera.Primary);
        m_CameraFOV->setText(QString::number(camera.FOV));
        m_CameraNear->setText(QString::number(camera.NearClip));
        m_CameraFar->setText(QString::number(camera.FarClip));
        
        m_CameraPrimary->blockSignals(false);
        m_CameraFOV->blockSignals(false);
        m_CameraNear->blockSignals(false);
        m_CameraFar->blockSignals(false);

        m_CameraGroup->show();
        m_ActAddCamera->setVisible(false);
    } else {
        m_CameraGroup->hide();
        m_ActAddCamera->setVisible(true);
    }

    if (m_SelectionContext.HasComponent<Heron::MeshComponent>()) {
        auto& mesh = m_SelectionContext.GetComponent<Heron::MeshComponent>();
        
        m_MeshTypeCombo->blockSignals(true);
        if (mesh.Type == Heron::PrimitiveType::Cube) m_MeshTypeCombo->setCurrentIndex(0);
        else if (mesh.Type == Heron::PrimitiveType::Plane) m_MeshTypeCombo->setCurrentIndex(1);
        else if (mesh.Type == Heron::PrimitiveType::Cylinder) m_MeshTypeCombo->setCurrentIndex(2);
        else if (mesh.Type == Heron::PrimitiveType::Sphere) m_MeshTypeCombo->setCurrentIndex(3);
        else if (mesh.Type == Heron::PrimitiveType::Custom) m_MeshTypeCombo->setCurrentIndex(4);
        m_MeshTypeCombo->blockSignals(false);

        if (mesh.Type == Heron::PrimitiveType::Custom) {
            m_MeshModelBtn->show();
            m_MeshModelLabel->show();
            if (mesh.ModelPath.empty()) {
                m_MeshModelLabel->setText("None");
            } else {
                QFileInfo fi(QString::fromStdString(mesh.ModelPath));
                m_MeshModelLabel->setText(fi.fileName());
            }
        } else {
            m_MeshModelBtn->hide();
            m_MeshModelLabel->hide();
        }

        QColor c((int)(mesh.Color[0]*255), (int)(mesh.Color[1]*255), (int)(mesh.Color[2]*255), (int)(mesh.Color[3]*255));
        StyleColorButton(m_MeshColorBtn, c);

        if (mesh.TexturePath.empty()) {
            m_MeshTextureLabel->setText("None");
        } else {
            QString path = QString::fromStdString(mesh.TexturePath);
            QFileInfo fi(path);
            m_MeshTextureLabel->setText(fi.fileName());
        }

        m_MeshMetallicEdit->blockSignals(true);
        m_MeshRoughnessEdit->blockSignals(true);
        m_MeshEmissiveIntensityEdit->blockSignals(true);
        m_MeshCastShadowsCB->blockSignals(true);
        m_MeshDoubleSidedCB->blockSignals(true);
        m_MeshMetallicEdit->setText(QString::number(mesh.Metallic));
        m_MeshRoughnessEdit->setText(QString::number(mesh.Roughness));
        QColor ec((int)(mesh.EmissiveColor[0]*255), (int)(mesh.EmissiveColor[1]*255), (int)(mesh.EmissiveColor[2]*255));
        StyleColorButton(m_MeshEmissiveColorBtn, ec);
        m_MeshEmissiveIntensityEdit->setText(QString::number(mesh.EmissiveIntensity));
        m_MeshCastShadowsCB->setChecked(mesh.CastShadows);
        m_MeshDoubleSidedCB->setChecked(mesh.DoubleSided);
        m_MeshMetallicEdit->blockSignals(false);
        m_MeshRoughnessEdit->blockSignals(false);
        m_MeshEmissiveIntensityEdit->blockSignals(false);
        m_MeshCastShadowsCB->blockSignals(false);
        m_MeshDoubleSidedCB->blockSignals(false);
        
        m_MeshGroup->show();
    } else {
        m_MeshGroup->hide();
    }

    if (m_SelectionContext.HasComponent<Heron::LightComponent>()) {
        auto& light = m_SelectionContext.GetComponent<Heron::LightComponent>();
        
        QColor c((int)(light.Color[0]*255), (int)(light.Color[1]*255), (int)(light.Color[2]*255));
        StyleColorButton(m_LightColorBtn, c);

        m_LightTypeCombo->blockSignals(true);
        m_LightIntensity->blockSignals(true);
        m_LightRange->blockSignals(true);
        m_LightCastShadowsCB->blockSignals(true);

        m_LightTypeCombo->setCurrentIndex((int)light.Type);
        m_LightIntensity->setText(QString::number(light.Intensity));
        m_LightRange->setText(QString::number(light.Range));
        m_LightCastShadowsCB->setChecked(light.CastShadows);

        m_LightTypeCombo->blockSignals(false);
        m_LightIntensity->blockSignals(false);
        m_LightRange->blockSignals(false);
        m_LightCastShadowsCB->blockSignals(false);

        m_LightGroup->show();
        m_ActAddLight->setVisible(false);
    } else {
        m_LightGroup->hide();
        m_ActAddLight->setVisible(true);
    }

    if (m_SelectionContext.HasComponent<Heron::EnvironmentComponent>()) {
        auto& env = m_SelectionContext.GetComponent<Heron::EnvironmentComponent>();
        StyleColorButton(m_EnvAmbientColorBtn, QColor((int)(env.AmbientColor[0]*255), (int)(env.AmbientColor[1]*255), (int)(env.AmbientColor[2]*255)));
        StyleColorButton(m_EnvFogColorBtn, QColor((int)(env.FogColor[0]*255), (int)(env.FogColor[1]*255), (int)(env.FogColor[2]*255)));

        m_EnvAmbientIntensity->blockSignals(true);
        m_EnvFogEnabledCB->blockSignals(true);
        m_EnvFogDensity->blockSignals(true);
        m_EnvExposure->blockSignals(true);

        m_EnvAmbientIntensity->setText(QString::number(env.AmbientIntensity));
        m_EnvFogEnabledCB->setChecked(env.FogEnabled);
        m_EnvFogDensity->setText(QString::number(env.FogDensity));
        m_EnvExposure->setText(QString::number(env.Exposure));

        m_EnvAmbientIntensity->blockSignals(false);
        m_EnvFogEnabledCB->blockSignals(false);
        m_EnvFogDensity->blockSignals(false);
        m_EnvExposure->blockSignals(false);

        m_EnvironmentGroup->show();
        m_ActAddEnvironment->setVisible(false);
    } else {
        m_EnvironmentGroup->hide();
        m_ActAddEnvironment->setVisible(true);
    }

    if (m_SelectionContext.HasComponent<Heron::SkyboxComponent>()) {
        HRN_CORE_INFO("DrawComponents: Has SkyboxComponent");
        auto& sc = m_SelectionContext.GetComponent<Heron::SkyboxComponent>();
        
        auto setBtnText = [](QPushButton* btn, const std::string& path, const char* defaultText) {
            if (!btn) return;
            if (path.empty()) {
                btn->setText(defaultText);
            } else {
                QFileInfo fi(QString::fromStdString(path));
                btn->setText(fi.fileName());
            }
        };

        setBtnText(m_SkyboxBtnRight, sc.TexturePaths[0], "Select Right...");
        setBtnText(m_SkyboxBtnLeft, sc.TexturePaths[1], "Select Left...");
        setBtnText(m_SkyboxBtnTop, sc.TexturePaths[2], "Select Top...");
        setBtnText(m_SkyboxBtnBottom, sc.TexturePaths[3], "Select Bottom...");
        setBtnText(m_SkyboxBtnFront, sc.TexturePaths[4], "Select Front...");
        setBtnText(m_SkyboxBtnBack, sc.TexturePaths[5], "Select Back...");

        m_SkyboxGroup->show();
        m_ActAddSkybox->setVisible(false);
    } else {
        m_SkyboxGroup->hide();
        m_ActAddSkybox->setVisible(true);
    }

    // --- Audio Component ---
    if (m_SelectionContext.HasComponent<Heron::AudioComponent>()) {
        auto& ac = m_SelectionContext.GetComponent<Heron::AudioComponent>();

        m_AudioPlayCB->blockSignals(true);
        m_AudioShuffleCB->blockSignals(true);
        m_AudioLoopCB->blockSignals(true);
        m_AudioSpatialCB->blockSignals(true);
        m_AudioVolume->blockSignals(true);
        m_AudioPitch->blockSignals(true);
        m_AudioMinDist->blockSignals(true);
        m_AudioMaxDist->blockSignals(true);

        m_AudioPlayCB->setChecked(ac.Play);
        m_AudioShuffleCB->setChecked(ac.Shuffle);
        m_AudioLoopCB->setChecked(ac.Loop);
        m_AudioSpatialCB->setChecked(ac.Spatial3D);
        m_AudioVolume->setText(QString::number(ac.Volume));
        m_AudioPitch->setText(QString::number(ac.Pitch));
        m_AudioMinDist->setText(QString::number(ac.MinDistance));
        m_AudioMaxDist->setText(QString::number(ac.MaxDistance));

        m_AudioPlayCB->blockSignals(false);
        m_AudioShuffleCB->blockSignals(false);
        m_AudioLoopCB->blockSignals(false);
        m_AudioSpatialCB->blockSignals(false);
        m_AudioVolume->blockSignals(false);
        m_AudioPitch->blockSignals(false);
        m_AudioMinDist->blockSignals(false);
        m_AudioMaxDist->blockSignals(false);

        // Rebuild the dynamic track list
        QLayoutItem* child;
        while ((child = m_AudioTrackListLayout->takeAt(0)) != nullptr) {
            if (child->widget()) child->widget()->deleteLater();
            delete child;
        }
        for (int i = 0; i < (int)ac.AudioPaths.size(); i++) {
            QWidget* row = new QWidget();
            QHBoxLayout* rowLayout = new QHBoxLayout(row);
            rowLayout->setContentsMargins(0, 0, 0, 0);

            QFileInfo fi(QString::fromStdString(ac.AudioPaths[i]));
            QLabel* label = new QLabel(fi.fileName().isEmpty() ? QString::fromStdString(ac.AudioPaths[i]) : fi.fileName());
            label->setToolTip(QString::fromStdString(ac.AudioPaths[i]));

            QPushButton* removeBtn = new QPushButton("Remove");
            removeBtn->setFixedWidth(64);
            int idx = i;
            connect(removeBtn, &QPushButton::clicked, this, [this, idx]() { OnAudioRemoveTrack(idx); });

            rowLayout->addWidget(label, 1);
            rowLayout->addWidget(removeBtn);
            m_AudioTrackListLayout->addWidget(row);
        }

        // Show currently playing track if any
        if (ac.CurrentTrackIndex >= 0 && ac.CurrentTrackIndex < (int)ac.AudioPaths.size()) {
            QFileInfo fi(QString::fromStdString(ac.AudioPaths[ac.CurrentTrackIndex]));
            m_AudioGroup->setTitle(QString("Audio Source - %1").arg(fi.fileName()));
        } else {
            m_AudioGroup->setTitle("Audio Source");
        }

        m_AudioGroup->show();
        m_ActAddAudio->setVisible(false);
    } else {
        m_AudioGroup->hide();
        m_ActAddAudio->setVisible(true);
    }

    // --- Lua Script Component ---
    if (m_SelectionContext.HasComponent<Heron::LuaScriptComponent>()) {
        auto& lsc = m_SelectionContext.GetComponent<Heron::LuaScriptComponent>();
        m_LuaEnabledCB->blockSignals(true);
        m_LuaEnabledCB->setChecked(lsc.Enabled);
        m_LuaEnabledCB->blockSignals(false);
        if (lsc.ScriptPath.empty()) {
            m_LuaScriptPathLabel->setText("No script assigned");
        } else {
            QFileInfo fi(QString::fromStdString(lsc.ScriptPath));
            m_LuaScriptPathLabel->setText(fi.fileName());
            m_LuaScriptPathLabel->setToolTip(QString::fromStdString(lsc.ScriptPath));
        }
        m_LuaScriptGroup->show();
        m_ActAddLuaScript->setVisible(false);
    } else {
        m_LuaScriptGroup->hide();
        m_ActAddLuaScript->setVisible(true);
    }
    // --- Terrain Component ---
    if (m_SelectionContext.HasComponent<Heron::TerrainComponent>()) {
        auto& terrain = m_SelectionContext.GetComponent<Heron::TerrainComponent>();
        
        m_TerrainSize->blockSignals(true);
        m_TerrainHeightScale->blockSignals(true);
        m_TerrainResolution->blockSignals(true);
        m_TerrainTextureTiling->blockSignals(true);
        
        m_TerrainSize->setText(QString::number(terrain.Size));
        m_TerrainHeightScale->setText(QString::number(terrain.HeightScale));
        m_TerrainResolution->setText(QString::number(terrain.Resolution));
        m_TerrainTextureTiling->setText(QString::number(terrain.TextureTiling));
        
        m_TerrainSize->blockSignals(false);
        m_TerrainHeightScale->blockSignals(false);
        m_TerrainResolution->blockSignals(false);
        m_TerrainTextureTiling->blockSignals(false);

        if (terrain.HeightmapPath.empty()) {
            m_TerrainHeightmapLabel->setText("None");
        } else {
            QFileInfo fi(QString::fromStdString(terrain.HeightmapPath));
            m_TerrainHeightmapLabel->setText(fi.fileName());
        }

        if (terrain.TexturePath.empty()) {
            m_TerrainTextureLabel->setText("None");
        } else {
            QFileInfo fi(QString::fromStdString(terrain.TexturePath));
            m_TerrainTextureLabel->setText(fi.fileName());
        }

        m_TerrainGroup->show();
        m_ActAddTerrain->setVisible(false);
    } else {
        m_TerrainGroup->hide();
        m_ActAddTerrain->setVisible(true);
    }

    if (m_SelectionContext.HasComponent<Heron::UIWidgetComponent>()) {
        auto& widget = m_SelectionContext.GetComponent<Heron::UIWidgetComponent>();

        m_UIWidgetTypeCombo->blockSignals(true);
        m_UIWidgetVisibleCB->blockSignals(true);
        m_UIWidgetTextEdit->blockSignals(true);
        m_UIWidgetPosX->blockSignals(true);
        m_UIWidgetPosY->blockSignals(true);
        m_UIWidgetWidth->blockSignals(true);
        m_UIWidgetHeight->blockSignals(true);
        m_UIWidgetFontSize->blockSignals(true);
        m_UIWidgetValue->blockSignals(true);

        m_UIWidgetTypeCombo->setCurrentIndex((int)widget.Type);
        m_UIWidgetVisibleCB->setChecked(widget.Visible);
        m_UIWidgetTextEdit->setText(QString::fromStdString(widget.Text));
        m_UIWidgetPosX->setText(QString::number(widget.Position[0]));
        m_UIWidgetPosY->setText(QString::number(widget.Position[1]));
        m_UIWidgetWidth->setText(QString::number(widget.Size[0]));
        m_UIWidgetHeight->setText(QString::number(widget.Size[1]));
        m_UIWidgetFontSize->setText(QString::number(widget.FontSize));
        m_UIWidgetValue->setText(QString::number(widget.Value));

        QColor c((int)(widget.Color[0] * 255), (int)(widget.Color[1] * 255), (int)(widget.Color[2] * 255));
        StyleColorButton(m_UIWidgetColorBtn, c);

        m_UIWidgetTypeCombo->blockSignals(false);
        m_UIWidgetVisibleCB->blockSignals(false);
        m_UIWidgetTextEdit->blockSignals(false);
        m_UIWidgetPosX->blockSignals(false);
        m_UIWidgetPosY->blockSignals(false);
        m_UIWidgetWidth->blockSignals(false);
        m_UIWidgetHeight->blockSignals(false);
        m_UIWidgetFontSize->blockSignals(false);
        m_UIWidgetValue->blockSignals(false);

        m_UIWidgetGroup->show();
        m_ActAddUIWidget->setVisible(false);
    } else {
        m_UIWidgetGroup->hide();
        m_ActAddUIWidget->setVisible(true);
    }

    if (m_SelectionContext.HasComponent<Heron::ParticleEmitterComponent>()) {
        auto& pe = m_SelectionContext.GetComponent<Heron::ParticleEmitterComponent>();
        m_PartPlayingCB->blockSignals(true);
        m_PartLoopCB->blockSignals(true);
        m_PartAdditiveCB->blockSignals(true);
        m_PartRate->blockSignals(true);
        m_PartMax->blockSignals(true);
        m_PartLifetime->blockSignals(true);
        m_PartStartSize->blockSignals(true);
        m_PartEndSize->blockSignals(true);
        m_PartGravity->blockSignals(true);
        m_PartVelX->blockSignals(true); m_PartVelY->blockSignals(true); m_PartVelZ->blockSignals(true);
        m_PartSpreadX->blockSignals(true); m_PartSpreadY->blockSignals(true); m_PartSpreadZ->blockSignals(true);

        m_PartPlayingCB->setChecked(pe.Playing);
        m_PartLoopCB->setChecked(pe.Loop);
        m_PartAdditiveCB->setChecked(pe.Additive);
        m_PartRate->setText(QString::number(pe.EmitRate));
        m_PartMax->setText(QString::number(pe.MaxParticles));
        m_PartLifetime->setText(QString::number(pe.Lifetime));
        m_PartStartSize->setText(QString::number(pe.StartSize));
        m_PartEndSize->setText(QString::number(pe.EndSize));
        m_PartGravity->setText(QString::number(pe.Gravity));
        m_PartVelX->setText(QString::number(pe.Velocity[0]));
        m_PartVelY->setText(QString::number(pe.Velocity[1]));
        m_PartVelZ->setText(QString::number(pe.Velocity[2]));
        m_PartSpreadX->setText(QString::number(pe.VelocitySpread[0]));
        m_PartSpreadY->setText(QString::number(pe.VelocitySpread[1]));
        m_PartSpreadZ->setText(QString::number(pe.VelocitySpread[2]));
        StyleColorButton(m_PartStartColorBtn, QColor((int)(pe.StartColor[0]*255), (int)(pe.StartColor[1]*255), (int)(pe.StartColor[2]*255)));
        StyleColorButton(m_PartEndColorBtn, QColor((int)(pe.EndColor[0]*255), (int)(pe.EndColor[1]*255), (int)(pe.EndColor[2]*255)));

        m_PartPlayingCB->blockSignals(false);
        m_PartLoopCB->blockSignals(false);
        m_PartAdditiveCB->blockSignals(false);
        m_PartRate->blockSignals(false);
        m_PartMax->blockSignals(false);
        m_PartLifetime->blockSignals(false);
        m_PartStartSize->blockSignals(false);
        m_PartEndSize->blockSignals(false);
        m_PartGravity->blockSignals(false);
        m_PartVelX->blockSignals(false); m_PartVelY->blockSignals(false); m_PartVelZ->blockSignals(false);
        m_PartSpreadX->blockSignals(false); m_PartSpreadY->blockSignals(false); m_PartSpreadZ->blockSignals(false);

        m_ParticleGroup->show();
        m_ActAddParticleEmitter->setVisible(false);
    } else {
        m_ParticleGroup->hide();
        m_ActAddParticleEmitter->setVisible(true);
    }

    const bool anyCanAdd = m_ActAddRigidBody->isVisible() || m_ActAddBoxCollider->isVisible() ||
                           m_ActAddSphereCollider->isVisible() || m_ActAddCapsuleCollider->isVisible() ||
                           m_ActAddScript->isVisible() || m_ActAddLuaScript->isVisible() ||
                           m_ActAddCamera->isVisible() || m_ActAddLight->isVisible() ||
                           m_ActAddSkybox->isVisible() || m_ActAddAudio->isVisible() ||
                           m_ActAddTerrain->isVisible() || m_ActAddUIWidget->isVisible() ||
                           m_ActAddEnvironment->isVisible() || m_ActAddParticleEmitter->isVisible();
    m_AddComponentBtn->setVisible(anyCanAdd);
}


void PropertiesPanel::OnTagChanged(const QString& text)
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::TagComponent>()) {
        m_SelectionContext.GetComponent<Heron::TagComponent>().Tag = text.toStdString();
    }
}

void PropertiesPanel::OnTransformChanged()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::TransformComponent>()) {
        auto& transform = m_SelectionContext.GetComponent<Heron::TransformComponent>();
        transform.Translation[0] = m_PosX->text().toFloat();
        transform.Translation[1] = m_PosY->text().toFloat();
        transform.Translation[2] = m_PosZ->text().toFloat();
        
        transform.Rotation[0] = m_RotX->text().toFloat() * 3.14159265f / 180.0f;
        transform.Rotation[1] = m_RotY->text().toFloat() * 3.14159265f / 180.0f;
        transform.Rotation[2] = m_RotZ->text().toFloat() * 3.14159265f / 180.0f;
        
        transform.Scale[0] = m_ScaleX->text().toFloat();
        transform.Scale[1] = m_ScaleY->text().toFloat();
        transform.Scale[2] = m_ScaleZ->text().toFloat();
    }

    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::BoxCollider3DComponent>()) {
        auto& collider = m_SelectionContext.GetComponent<Heron::BoxCollider3DComponent>();
        collider.HalfSize[0] = m_SizeX->text().toFloat() / 2.0f;
        collider.HalfSize[1] = m_SizeY->text().toFloat() / 2.0f;
        collider.HalfSize[2] = m_SizeZ->text().toFloat() / 2.0f;
        collider.IsTrigger = m_BoxIsTriggerCB->isChecked();
        collider.Friction = m_BoxFriction->text().toFloat();
        collider.Restitution = m_BoxRestitution->text().toFloat();
    }
}

void PropertiesPanel::OnTransformEditFinished()
{
    if (!m_SelectionContext || !m_SelectionContext.HasComponent<Heron::TransformComponent>()) return;
    auto& tc = m_SelectionContext.GetComponent<Heron::TransformComponent>();
    glm::vec3 newPos(tc.Translation[0], tc.Translation[1], tc.Translation[2]);
    glm::vec3 newRot(tc.Rotation[0], tc.Rotation[1], tc.Rotation[2]);
    glm::vec3 newScale(tc.Scale[0], tc.Scale[1], tc.Scale[2]);

    if (newPos != m_CachedPos || newRot != m_CachedRot || newScale != m_CachedScale) {
        emit TransformCommitted(m_SelectionContext, m_CachedPos, m_CachedRot, m_CachedScale, newPos, newRot, newScale);
        m_CachedPos = newPos;
        m_CachedRot = newRot;
        m_CachedScale = newScale;
    }
}

void PropertiesPanel::OnAddSphereColliderComponent()
{
    if (m_SelectionContext && !m_SelectionContext.HasComponent<Heron::SphereCollider3DComponent>()) {
        m_SelectionContext.AddComponent<Heron::SphereCollider3DComponent>();
        DrawComponents();
    }
}

void PropertiesPanel::OnSphereColliderChanged()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::SphereCollider3DComponent>()) {
        auto& sc = m_SelectionContext.GetComponent<Heron::SphereCollider3DComponent>();
        sc.Radius = std::max(0.01f, m_SphereRadius->text().toFloat());
        sc.IsTrigger = m_SphereIsTriggerCB->isChecked();
        sc.Friction = m_SphereFriction->text().toFloat();
        sc.Restitution = m_SphereRestitution->text().toFloat();
    }
}

void PropertiesPanel::OnAddCapsuleColliderComponent()
{
    if (m_SelectionContext && !m_SelectionContext.HasComponent<Heron::CapsuleCollider3DComponent>()) {
        m_SelectionContext.AddComponent<Heron::CapsuleCollider3DComponent>();
        DrawComponents();
    }
}

void PropertiesPanel::OnCapsuleColliderChanged()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::CapsuleCollider3DComponent>()) {
        auto& cc = m_SelectionContext.GetComponent<Heron::CapsuleCollider3DComponent>();
        cc.Radius = std::max(0.01f, m_CapsuleRadius->text().toFloat());
        cc.Height = std::max(cc.Radius * 2.0f, m_CapsuleHeight->text().toFloat());
        cc.IsTrigger = m_CapsuleIsTriggerCB->isChecked();
        cc.Friction = m_CapsuleFriction->text().toFloat();
        cc.Restitution = m_CapsuleRestitution->text().toFloat();
    }
}

void PropertiesPanel::OnFixedRotationChanged()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::RigidBody3DComponent>()) {
        auto& rb = m_SelectionContext.GetComponent<Heron::RigidBody3DComponent>();
        rb.FixedRotation = m_FixedRotationCB->isChecked();
    }
}

void PropertiesPanel::OnRigidBodySettingsChanged()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::RigidBody3DComponent>()) {
        auto& rb = m_SelectionContext.GetComponent<Heron::RigidBody3DComponent>();
        rb.LinearDamping = std::max(0.0f, m_LinearDampingEdit->text().toFloat());
        rb.AngularDamping = std::max(0.0f, m_AngularDampingEdit->text().toFloat());
        rb.GravityScale = m_GravityScaleEdit->text().toFloat();
    }
}

void PropertiesPanel::OnAddRigidBodyComponent()
{
    if (m_SelectionContext && !m_SelectionContext.HasComponent<Heron::RigidBody3DComponent>()) {
        auto& rb = m_SelectionContext.AddComponent<Heron::RigidBody3DComponent>();
        rb.Type = b3_dynamicBody; // Default to falling bodies
        DrawComponents();
    }
}

void PropertiesPanel::OnAddBoxColliderComponent()
{
    if (m_SelectionContext && !m_SelectionContext.HasComponent<Heron::BoxCollider3DComponent>()) {
        auto& collider = m_SelectionContext.AddComponent<Heron::BoxCollider3DComponent>();
        
        // Smart defaults based on visual mesh
        if (m_SelectionContext.HasComponent<Heron::MeshComponent>()) {
            auto& mesh = m_SelectionContext.GetComponent<Heron::MeshComponent>();
            if (mesh.Type == Heron::PrimitiveType::Plane) {
                collider.HalfSize[0] = 5.0f;
                collider.HalfSize[1] = 0.05f;
                collider.HalfSize[2] = 5.0f;
            }
        }
        
        DrawComponents();
    }
}

void PropertiesPanel::OnAddScriptComponent()
{
    if (m_SelectionContext && !m_SelectionContext.HasComponent<Heron::NativeScriptComponent>()) {
        auto& nsc = m_SelectionContext.AddComponent<Heron::NativeScriptComponent>();
        
        // Default to first registered script if available
        auto names = Heron::ScriptRegistry::GetRegisteredNames();
        if (!names.empty())
            nsc.ScriptName = names[0];
        
        DrawComponents();
    }
}

void PropertiesPanel::OnAddCameraComponent()
{
    if (m_SelectionContext && !m_SelectionContext.HasComponent<Heron::CameraComponent>()) {
        m_SelectionContext.AddComponent<Heron::CameraComponent>();
        DrawComponents();
    }
}

void PropertiesPanel::OnCameraChanged()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::CameraComponent>()) {
        auto& camera = m_SelectionContext.GetComponent<Heron::CameraComponent>();
        camera.Primary = m_CameraPrimary->isChecked();
        camera.FOV = m_CameraFOV->text().toFloat();
        camera.NearClip = m_CameraNear->text().toFloat();
        camera.FarClip = m_CameraFar->text().toFloat();
    }
}

void PropertiesPanel::OnMeshColorClicked()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::MeshComponent>()) {
        auto& mesh = m_SelectionContext.GetComponent<Heron::MeshComponent>();
        QColor initial((int)(mesh.Color[0]*255), (int)(mesh.Color[1]*255), (int)(mesh.Color[2]*255), (int)(mesh.Color[3]*255));
        
        QColor newColor = QColorDialog::getColor(initial, this, "Pick Mesh Color", QColorDialog::ShowAlphaChannel);
        if (newColor.isValid()) {
            mesh.Color[0] = newColor.redF();
            mesh.Color[1] = newColor.greenF();
            mesh.Color[2] = newColor.blueF();
            mesh.Color[3] = newColor.alphaF();
            DrawComponents();
        }
    }
}

void PropertiesPanel::OnMeshTextureClicked()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::MeshComponent>()) {
        QString fileName = QFileDialog::getOpenFileName(this, "Select Texture", "", "Images (*.png *.jpg *.jpeg *.bmp *.tga)");
        if (!fileName.isEmpty()) {
            auto& mesh = m_SelectionContext.GetComponent<Heron::MeshComponent>();
            mesh.TexturePath = fileName.toStdString();
            mesh.Texture = Heron::Texture2D::Create(mesh.TexturePath);
            DrawComponents();
        }
    }
}

void PropertiesPanel::OnMeshTypeChanged(int index)
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::MeshComponent>()) {
        auto& mesh = m_SelectionContext.GetComponent<Heron::MeshComponent>();
        if (index == 0) mesh.Type = Heron::PrimitiveType::Cube;
        else if (index == 1) mesh.Type = Heron::PrimitiveType::Plane;
        else if (index == 2) mesh.Type = Heron::PrimitiveType::Cylinder;
        else if (index == 3) mesh.Type = Heron::PrimitiveType::Sphere;
        else if (index == 4) mesh.Type = Heron::PrimitiveType::Custom;
        DrawComponents();
    }
}

void PropertiesPanel::OnMeshModelClicked()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::MeshComponent>()) {
        QString fileName = QFileDialog::getOpenFileName(this, "Select Model", "", "OBJ Files (*.obj)");
        if (!fileName.isEmpty()) {
            auto& mesh = m_SelectionContext.GetComponent<Heron::MeshComponent>();
            mesh.ModelPath = fileName.toStdString();
            DrawComponents();
        }
    }
}

void PropertiesPanel::OnMeshMaterialChanged()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::MeshComponent>()) {
        auto& mesh = m_SelectionContext.GetComponent<Heron::MeshComponent>();
        mesh.Metallic = std::clamp(m_MeshMetallicEdit->text().toFloat(), 0.0f, 1.0f);
        mesh.Roughness = std::clamp(m_MeshRoughnessEdit->text().toFloat(), 0.04f, 1.0f);
        mesh.EmissiveIntensity = std::max(0.0f, m_MeshEmissiveIntensityEdit->text().toFloat());
        mesh.CastShadows = m_MeshCastShadowsCB->isChecked();
        mesh.DoubleSided = m_MeshDoubleSidedCB->isChecked();
        emit PropertiesChanged();
    }
}

void PropertiesPanel::OnMeshEmissiveColorClicked()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::MeshComponent>()) {
        auto& mesh = m_SelectionContext.GetComponent<Heron::MeshComponent>();
        QColor initial((int)(mesh.EmissiveColor[0]*255), (int)(mesh.EmissiveColor[1]*255), (int)(mesh.EmissiveColor[2]*255));
        QColor newColor = QColorDialog::getColor(initial, this, "Pick Emissive Color");
        if (newColor.isValid()) {
            mesh.EmissiveColor[0] = newColor.redF();
            mesh.EmissiveColor[1] = newColor.greenF();
            mesh.EmissiveColor[2] = newColor.blueF();
            DrawComponents();
            emit PropertiesChanged();
        }
    }
}

void PropertiesPanel::OnAddLightComponent()
{
    if (m_SelectionContext && !m_SelectionContext.HasComponent<Heron::LightComponent>()) {
        m_SelectionContext.AddComponent<Heron::LightComponent>();
        DrawComponents();
    }
}

void PropertiesPanel::OnLightColorClicked()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::LightComponent>()) {
        auto& light = m_SelectionContext.GetComponent<Heron::LightComponent>();
        QColor initial((int)(light.Color[0]*255), (int)(light.Color[1]*255), (int)(light.Color[2]*255));
        
        QColor newColor = QColorDialog::getColor(initial, this, "Pick Light Color");
        if (newColor.isValid()) {
            light.Color[0] = newColor.redF();
            light.Color[1] = newColor.greenF();
            light.Color[2] = newColor.blueF();
            DrawComponents();
        }
    }
}

void PropertiesPanel::OnLightIntensityChanged()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::LightComponent>()) {
        auto& light = m_SelectionContext.GetComponent<Heron::LightComponent>();
        light.Type = (Heron::LightType)m_LightTypeCombo->currentIndex();
        light.Intensity = m_LightIntensity->text().toFloat();
        light.Range = std::max(0.1f, m_LightRange->text().toFloat());
        light.CastShadows = m_LightCastShadowsCB->isChecked();
    }
}

void PropertiesPanel::OnAddEnvironmentComponent()
{
    if (m_SelectionContext && !m_SelectionContext.HasComponent<Heron::EnvironmentComponent>()) {
        m_SelectionContext.AddComponent<Heron::EnvironmentComponent>();
        DrawComponents();
    }
}

void PropertiesPanel::OnEnvironmentChanged()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::EnvironmentComponent>()) {
        auto& env = m_SelectionContext.GetComponent<Heron::EnvironmentComponent>();
        env.AmbientIntensity = m_EnvAmbientIntensity->text().toFloat();
        env.FogEnabled = m_EnvFogEnabledCB->isChecked();
        env.FogDensity = std::max(0.0f, m_EnvFogDensity->text().toFloat());
        env.Exposure = std::max(0.01f, m_EnvExposure->text().toFloat());
    }
}

void PropertiesPanel::OnEnvironmentAmbientColorClicked()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::EnvironmentComponent>()) {
        auto& env = m_SelectionContext.GetComponent<Heron::EnvironmentComponent>();
        QColor init((int)(env.AmbientColor[0]*255), (int)(env.AmbientColor[1]*255), (int)(env.AmbientColor[2]*255));
        QColor next = QColorDialog::getColor(init, this, "Pick Ambient Color");
        if (next.isValid()) {
            env.AmbientColor[0] = (float)next.redF();
            env.AmbientColor[1] = (float)next.greenF();
            env.AmbientColor[2] = (float)next.blueF();
            DrawComponents();
        }
    }
}

void PropertiesPanel::OnEnvironmentFogColorClicked()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::EnvironmentComponent>()) {
        auto& env = m_SelectionContext.GetComponent<Heron::EnvironmentComponent>();
        QColor init((int)(env.FogColor[0]*255), (int)(env.FogColor[1]*255), (int)(env.FogColor[2]*255));
        QColor next = QColorDialog::getColor(init, this, "Pick Fog Color");
        if (next.isValid()) {
            env.FogColor[0] = (float)next.redF();
            env.FogColor[1] = (float)next.greenF();
            env.FogColor[2] = (float)next.blueF();
            DrawComponents();
        }
    }
}

void PropertiesPanel::OnAddSkyboxComponent()
{
    HRN_CORE_INFO("PropertiesPanel::OnAddSkyboxComponent triggered");
    if (m_SelectionContext && !m_SelectionContext.HasComponent<Heron::SkyboxComponent>()) {
        HRN_CORE_INFO("Adding SkyboxComponent");
        auto& sc = m_SelectionContext.AddComponent<Heron::SkyboxComponent>();
        
        // Set default skybox images using absolute paths to avoid working directory issues
        sc.TexturePaths[0] = "D:/Heron-Engine/Skyboxdefault/r.png";
        sc.TexturePaths[1] = "D:/Heron-Engine/Skyboxdefault/L.png";
        sc.TexturePaths[2] = "D:/Heron-Engine/Skyboxdefault/t.png";
        sc.TexturePaths[3] = "D:/Heron-Engine/Skyboxdefault/bottom.png";
        sc.TexturePaths[4] = "D:/Heron-Engine/Skyboxdefault/f.png";
        sc.TexturePaths[5] = "D:/Heron-Engine/Skyboxdefault/b.png";
        sc.Texture = nullptr;
        
        HRN_CORE_INFO("Calling DrawComponents from OnAddSkyboxComponent");
        DrawComponents();
    }
}

void PropertiesPanel::OnSkyboxTextureClicked(int faceIndex)
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::SkyboxComponent>()) {
        QString fileName = QFileDialog::getOpenFileName(this, "Select Skybox Texture", "", "Images (*.png *.jpg *.jpeg *.bmp *.tga)");
        if (!fileName.isEmpty()) {
            auto& sc = m_SelectionContext.GetComponent<Heron::SkyboxComponent>();
            sc.TexturePaths[faceIndex] = fileName.toStdString();
            sc.Texture = nullptr;
            
            // The actual OpenGL texture creation is handled in ViewportWidget
            // to ensure the OpenGL context is current.
            
            DrawComponents();
        }
    }
}

// ===================== Audio Slots =====================

void PropertiesPanel::OnAddAudioComponent()
{
    if (m_SelectionContext && !m_SelectionContext.HasComponent<Heron::AudioComponent>()) {
        m_SelectionContext.AddComponent<Heron::AudioComponent>();
        DrawComponents();
    }
}

void PropertiesPanel::OnAudioAddTrack()
{
    if (!m_SelectionContext || !m_SelectionContext.HasComponent<Heron::AudioComponent>()) return;

    QString fileName = QFileDialog::getOpenFileName(
        this, "Select Audio Track", "",
        "Audio Files (*.mp3 *.wav *.flac *.ogg *.opus *.aiff)");
    if (!fileName.isEmpty()) {
        auto& ac = m_SelectionContext.GetComponent<Heron::AudioComponent>();
        ac.AudioPaths.push_back(fileName.toStdString());
        DrawComponents();
    }
}

void PropertiesPanel::OnAudioRemoveTrack(int index)
{
    if (!m_SelectionContext || !m_SelectionContext.HasComponent<Heron::AudioComponent>()) return;
    auto& ac = m_SelectionContext.GetComponent<Heron::AudioComponent>();
    if (index >= 0 && index < (int)ac.AudioPaths.size()) {
        ac.AudioPaths.erase(ac.AudioPaths.begin() + index);
        if (ac.CurrentTrackIndex >= (int)ac.AudioPaths.size())
            ac.CurrentTrackIndex = -1;
        DrawComponents();
    }
}

void PropertiesPanel::OnAudioPlayChanged(int state)
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::AudioComponent>()) {
        m_SelectionContext.GetComponent<Heron::AudioComponent>().Play = (state == Qt::Checked);
    }
}

void PropertiesPanel::OnAudioShuffleChanged(int state)
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::AudioComponent>()) {
        m_SelectionContext.GetComponent<Heron::AudioComponent>().Shuffle = (state == Qt::Checked);
    }
}

void PropertiesPanel::OnAudioLoopChanged(int state)
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::AudioComponent>()) {
        m_SelectionContext.GetComponent<Heron::AudioComponent>().Loop = (state == Qt::Checked);
    }
}

void PropertiesPanel::OnAudioSettingsChanged()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::AudioComponent>()) {
        auto& ac = m_SelectionContext.GetComponent<Heron::AudioComponent>();
        ac.Spatial3D = m_AudioSpatialCB->isChecked();
        ac.Volume = m_AudioVolume->text().toFloat();
        ac.Pitch = m_AudioPitch->text().toFloat();
        ac.MinDistance = m_AudioMinDist->text().toFloat();
        ac.MaxDistance = m_AudioMaxDist->text().toFloat();
    }
}

void PropertiesPanel::OnAudioPreviewPlay()
{
    if (!m_SelectionContext || !m_SelectionContext.HasComponent<Heron::AudioComponent>()) return;
    auto& ac = m_SelectionContext.GetComponent<Heron::AudioComponent>();
    if (ac.AudioPaths.empty()) return;

    int idx = (ac.CurrentTrackIndex >= 0 && ac.CurrentTrackIndex < (int)ac.AudioPaths.size()) ? ac.CurrentTrackIndex : 0;
    uint32_t id = (uint32_t)(entt::entity)m_SelectionContext;
    Heron::AudioSystem::PlayTrack(id, ac.AudioPaths[idx], ac.Volume, ac.Pitch, ac.Spatial3D, ac.MinDistance, ac.MaxDistance);
    if (m_SelectionContext.HasComponent<Heron::TransformComponent>()) {
        auto& tc = m_SelectionContext.GetComponent<Heron::TransformComponent>();
        Heron::AudioSystem::SetSoundPosition(id, tc.Translation[0], tc.Translation[1], tc.Translation[2]);
    }
}

void PropertiesPanel::OnAudioPreviewStop()
{
    if (!m_SelectionContext) return;
    Heron::AudioSystem::StopTrack((uint32_t)(entt::entity)m_SelectionContext);
}

// ===================== Lua Script Slots =====================

void PropertiesPanel::OnAddLuaScriptComponent()
{
    if (m_SelectionContext && !m_SelectionContext.HasComponent<Heron::LuaScriptComponent>()) {
        m_SelectionContext.AddComponent<Heron::LuaScriptComponent>();
        DrawComponents();
    }
}

void PropertiesPanel::OnLuaSelectScriptClicked()
{
    if (!m_SelectionContext || !m_SelectionContext.HasComponent<Heron::LuaScriptComponent>()) return;
    QString fileName = QFileDialog::getOpenFileName(this, "Select Lua Script", QDir::currentPath(), "Lua Scripts (*.lua)");
    if (!fileName.isEmpty()) {
        auto& lsc = m_SelectionContext.GetComponent<Heron::LuaScriptComponent>();
        lsc.ScriptPath = fileName.toStdString();
        DrawComponents();
    }
}

void PropertiesPanel::OnLuaNewScriptClicked()
{
    if (!m_SelectionContext || !m_SelectionContext.HasComponent<Heron::LuaScriptComponent>()) return;
    bool ok = false;
    QString name = QInputDialog::getText(this, "New Lua Script", "Script filename (without .lua):", QLineEdit::Normal, "audio_behavior", &ok);
    if (!ok || name.trimmed().isEmpty()) return;

    QString scriptsDir = QDir::currentPath() + "/assets/scripts";
    QDir().mkpath(scriptsDir);
    QString filePath = scriptsDir + "/" + name.trimmed() + ".lua";

    if (!QFile::exists(filePath)) {
        QFile file(filePath);
        if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream out(&file);
            out << "-- Heron Engine Lua Script\n"
                << "function OnCreate()\n"
                << "    Log.Info(\"Lua script initialized\")\n"
                << "end\n\n"
                << "function OnUpdate(dt)\n"
                << "    if Input.IsKeyPressed(\"Space\") then\n"
                << "        if not Audio.IsPlaying() then\n"
                << "            Audio.Play()\n"
                << "        end\n"
                << "    end\n"
                << "end\n";
        }
    }

    auto& lsc = m_SelectionContext.GetComponent<Heron::LuaScriptComponent>();
    lsc.ScriptPath = filePath.toStdString();
    DrawComponents();
}

void PropertiesPanel::OnLuaEnabledChanged(int state)
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::LuaScriptComponent>()) {
        m_SelectionContext.GetComponent<Heron::LuaScriptComponent>().Enabled = (state == Qt::Checked);
    }
}

// ===================== Terrain Slots =====================

void PropertiesPanel::OnAddTerrainComponent()
{
    if (m_SelectionContext && !m_SelectionContext.HasComponent<Heron::TerrainComponent>()) {
        m_SelectionContext.AddComponent<Heron::TerrainComponent>();
        DrawComponents();
    }
}

void PropertiesPanel::OnTerrainHeightmapClicked()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::TerrainComponent>()) {
        QString fileName = QFileDialog::getOpenFileName(this, "Select Heightmap Image", "", "Images (*.png *.jpg *.jpeg *.bmp)");
        if (!fileName.isEmpty()) {
            auto& terrain = m_SelectionContext.GetComponent<Heron::TerrainComponent>();
            terrain.HeightmapPath = fileName.toStdString();
            terrain.Mesh = nullptr; // Invalidate mesh so it regenerates
            DrawComponents();
        }
    }
}

void PropertiesPanel::OnTerrainTextureClicked()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::TerrainComponent>()) {
        QString fileName = QFileDialog::getOpenFileName(this, "Select Terrain Texture", "", "Images (*.png *.jpg *.jpeg *.bmp)");
        if (!fileName.isEmpty()) {
            auto& terrain = m_SelectionContext.GetComponent<Heron::TerrainComponent>();
            terrain.TexturePath = fileName.toStdString();
            terrain.Texture = nullptr; // Invalidate texture so it reloads
            DrawComponents();
        }
    }
}

void PropertiesPanel::OnTerrainValuesChanged()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::TerrainComponent>()) {
        auto& terrain = m_SelectionContext.GetComponent<Heron::TerrainComponent>();
        float oldSize = terrain.Size;
        float oldHeight = terrain.HeightScale;
        int oldRes = terrain.Resolution;
        float oldTiling = terrain.TextureTiling;
        
        terrain.Size = m_TerrainSize->text().toFloat();
        terrain.HeightScale = m_TerrainHeightScale->text().toFloat();
        terrain.Resolution = m_TerrainResolution->text().toInt();
        terrain.TextureTiling = m_TerrainTextureTiling->text().toFloat();
        
        // Ensure valid constraints
        if (terrain.Size < 1.0f) terrain.Size = 1.0f;
        if (terrain.Resolution < 2) terrain.Resolution = 2;
        if (terrain.Resolution > 1000) terrain.Resolution = 1000;
        if (terrain.TextureTiling < 0.1f) terrain.TextureTiling = 0.1f;
        
        // Only invalidate mesh if shape parameters changed
        if (oldSize != terrain.Size || oldHeight != terrain.HeightScale || oldRes != terrain.Resolution || oldTiling != terrain.TextureTiling) {
            terrain.Mesh = nullptr;
        }
    }
}

// ===================== UI Widget Slots =====================

void PropertiesPanel::OnAddUIWidgetComponent()
{
    if (m_SelectionContext && !m_SelectionContext.HasComponent<Heron::UIWidgetComponent>()) {
        m_SelectionContext.AddComponent<Heron::UIWidgetComponent>();
        DrawComponents();
    }
}

void PropertiesPanel::OnUIWidgetChanged()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::UIWidgetComponent>()) {
        auto& widget = m_SelectionContext.GetComponent<Heron::UIWidgetComponent>();
        widget.Type = (Heron::UIWidgetType)m_UIWidgetTypeCombo->currentIndex();
        widget.Visible = m_UIWidgetVisibleCB->isChecked();
        widget.Text = m_UIWidgetTextEdit->text().toStdString();
        widget.Position[0] = m_UIWidgetPosX->text().toFloat();
        widget.Position[1] = m_UIWidgetPosY->text().toFloat();
        widget.Size[0] = m_UIWidgetWidth->text().toFloat();
        widget.Size[1] = m_UIWidgetHeight->text().toFloat();
        widget.FontSize = m_UIWidgetFontSize->text().toFloat();
        widget.Value = m_UIWidgetValue->text().toFloat();
    }
}

void PropertiesPanel::OnUIWidgetColorClicked()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::UIWidgetComponent>()) {
        auto& widget = m_SelectionContext.GetComponent<Heron::UIWidgetComponent>();
        QColor initial((int)(widget.Color[0] * 255), (int)(widget.Color[1] * 255), (int)(widget.Color[2] * 255), (int)(widget.Color[3] * 255));
        QColor newColor = QColorDialog::getColor(initial, this, "Pick UI Widget Color", QColorDialog::ShowAlphaChannel);
        if (newColor.isValid()) {
            widget.Color[0] = (float)newColor.redF();
            widget.Color[1] = (float)newColor.greenF();
            widget.Color[2] = (float)newColor.blueF();
            widget.Color[3] = (float)newColor.alphaF();
            DrawComponents();
        }
    }
}

void PropertiesPanel::OnAddParticleEmitterComponent()
{
    if (m_SelectionContext && !m_SelectionContext.HasComponent<Heron::ParticleEmitterComponent>()) {
        m_SelectionContext.AddComponent<Heron::ParticleEmitterComponent>();
        DrawComponents();
    }
}

void PropertiesPanel::OnParticleEmitterChanged()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::ParticleEmitterComponent>()) {
        auto& pe = m_SelectionContext.GetComponent<Heron::ParticleEmitterComponent>();
        pe.Playing = m_PartPlayingCB->isChecked();
        pe.Loop = m_PartLoopCB->isChecked();
        pe.Additive = m_PartAdditiveCB->isChecked();
        pe.EmitRate = std::max(0.0f, m_PartRate->text().toFloat());
        pe.MaxParticles = std::max(1, m_PartMax->text().toInt());
        pe.Lifetime = std::max(0.05f, m_PartLifetime->text().toFloat());
        pe.StartSize = std::max(0.001f, m_PartStartSize->text().toFloat());
        pe.EndSize = std::max(0.0f, m_PartEndSize->text().toFloat());
        pe.Gravity = m_PartGravity->text().toFloat();
        pe.Velocity[0] = m_PartVelX->text().toFloat();
        pe.Velocity[1] = m_PartVelY->text().toFloat();
        pe.Velocity[2] = m_PartVelZ->text().toFloat();
        pe.VelocitySpread[0] = m_PartSpreadX->text().toFloat();
        pe.VelocitySpread[1] = m_PartSpreadY->text().toFloat();
        pe.VelocitySpread[2] = m_PartSpreadZ->text().toFloat();
    }
}

void PropertiesPanel::OnParticleStartColorClicked()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::ParticleEmitterComponent>()) {
        auto& pe = m_SelectionContext.GetComponent<Heron::ParticleEmitterComponent>();
        QColor init((int)(pe.StartColor[0]*255), (int)(pe.StartColor[1]*255), (int)(pe.StartColor[2]*255), (int)(pe.StartColor[3]*255));
        QColor next = QColorDialog::getColor(init, this, "Pick Particle Start Color", QColorDialog::ShowAlphaChannel);
        if (next.isValid()) {
            pe.StartColor[0] = (float)next.redF();
            pe.StartColor[1] = (float)next.greenF();
            pe.StartColor[2] = (float)next.blueF();
            pe.StartColor[3] = (float)next.alphaF();
            DrawComponents();
        }
    }
}

void PropertiesPanel::OnParticleEndColorClicked()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::ParticleEmitterComponent>()) {
        auto& pe = m_SelectionContext.GetComponent<Heron::ParticleEmitterComponent>();
        QColor init((int)(pe.EndColor[0]*255), (int)(pe.EndColor[1]*255), (int)(pe.EndColor[2]*255), (int)(pe.EndColor[3]*255));
        QColor next = QColorDialog::getColor(init, this, "Pick Particle End Color", QColorDialog::ShowAlphaChannel);
        if (next.isValid()) {
            pe.EndColor[0] = (float)next.redF();
            pe.EndColor[1] = (float)next.greenF();
            pe.EndColor[2] = (float)next.blueF();
            pe.EndColor[3] = (float)next.alphaF();
            DrawComponents();
        }
    }
}

void PropertiesPanel::OnParticleBurstClicked()
{
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::ParticleEmitterComponent>()) {
        m_SelectionContext.GetComponent<Heron::ParticleEmitterComponent>().PendingBurst += 25;
    }
}

