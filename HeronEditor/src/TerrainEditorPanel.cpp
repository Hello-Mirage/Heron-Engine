#include "TerrainEditorPanel.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QFormLayout>
#include <QFileDialog>
#include <QFileInfo>
#include <Heron/Scene/Components.h>
#include <Heron/Renderer/TerrainGenerator.h>

TerrainEditorPanel::TerrainEditorPanel(QWidget* parent)
    : QWidget(parent)
{
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setAlignment(Qt::AlignTop);
    mainLayout->setContentsMargins(8, 8, 8, 12);
    mainLayout->setSpacing(8);

    // --- Mode Switcher ---
    QHBoxLayout* modeLayout = new QHBoxLayout();
    modeLayout->setSpacing(4);
    m_ModeGroup = new QButtonGroup(this);
    m_ModeGroup->setExclusive(true);

    m_ModeSculptBtn = new QPushButton("Sculpt");
    m_ModeSculptBtn->setCheckable(true);
    m_ModePaintBtn = new QPushButton("Paint");
    m_ModePaintBtn->setCheckable(true);
    m_ModeGrassBtn = new QPushButton("Grass");
    m_ModeGrassBtn->setCheckable(true);

    m_ModeGroup->addButton(m_ModeSculptBtn, 0);
    m_ModeGroup->addButton(m_ModePaintBtn, 1);
    m_ModeGroup->addButton(m_ModeGrassBtn, 2);
    m_ModeSculptBtn->setChecked(true);

    modeLayout->addWidget(m_ModeSculptBtn);
    modeLayout->addWidget(m_ModePaintBtn);
    modeLayout->addWidget(m_ModeGrassBtn);
    mainLayout->addLayout(modeLayout);

    m_ModeStack = new QStackedWidget(this);

    // === PAGE 0: SCULPTING ===
    QWidget* sculptPage = new QWidget();
    QVBoxLayout* sculptPageLayout = new QVBoxLayout(sculptPage);
    sculptPageLayout->setContentsMargins(0, 0, 0, 0);

    QGroupBox* toolsGroup = new QGroupBox("Sculpting Brushes", sculptPage);
    QGridLayout* toolsLayout = new QGridLayout(toolsGroup);
    toolsLayout->setContentsMargins(8, 12, 8, 8);
    toolsLayout->setSpacing(6);

    m_ToolGroup = new QButtonGroup(this);
    m_ToolGroup->setExclusive(true);

    m_RaiseBtn = new QPushButton("Raise");
    m_RaiseBtn->setCheckable(true);
    m_LowerBtn = new QPushButton("Lower");
    m_LowerBtn->setCheckable(true);
    m_FlattenBtn = new QPushButton("Flatten");
    m_FlattenBtn->setCheckable(true);
    m_SmoothBtn = new QPushButton("Smooth");
    m_SmoothBtn->setCheckable(true);

    m_ToolGroup->addButton(m_RaiseBtn);
    m_ToolGroup->addButton(m_LowerBtn);
    m_ToolGroup->addButton(m_FlattenBtn);
    m_ToolGroup->addButton(m_SmoothBtn);
    m_RaiseBtn->setChecked(true);

    toolsLayout->addWidget(m_RaiseBtn, 0, 0);
    toolsLayout->addWidget(m_LowerBtn, 0, 1);
    toolsLayout->addWidget(m_FlattenBtn, 1, 0);
    toolsLayout->addWidget(m_SmoothBtn, 1, 1);
    sculptPageLayout->addWidget(toolsGroup);
    m_ModeStack->addWidget(sculptPage);

    // === PAGE 1: TEXTURE PAINTING ===
    QWidget* paintPage = new QWidget();
    QVBoxLayout* paintPageLayout = new QVBoxLayout(paintPage);
    paintPageLayout->setContentsMargins(0, 0, 0, 0);

    QGroupBox* layersGroup = new QGroupBox("Texture Layers", paintPage);
    QVBoxLayout* layersLayout = new QVBoxLayout(layersGroup);
    layersLayout->setContentsMargins(8, 12, 8, 8);
    layersLayout->setSpacing(6);

    m_LayerGroup = new QButtonGroup(this);
    m_LayerGroup->setExclusive(true);

    const char* layerNames[4] = { "Layer 1: Grass", "Layer 2: Dirt", "Layer 3: Rock", "Layer 4: Sand" };
    const char* layerColors[4] = { "#3D6B35", "#6E4E34", "#5A606B", "#C8BE9C" };

    for (int i = 0; i < 4; ++i) {
        QHBoxLayout* row = new QHBoxLayout();
        row->setSpacing(6);

        QLabel* swatch = new QLabel();
        swatch->setFixedSize(16, 22);
        swatch->setStyleSheet(QString("background-color: %1; border-radius: 3px; border: 1px solid #3E4656;").arg(layerColors[i]));

        m_LayerBtns[i] = new QPushButton(layerNames[i]);
        m_LayerBtns[i]->setCheckable(true);
        m_LayerGroup->addButton(m_LayerBtns[i], i);

        QPushButton* loadTexBtn = new QPushButton("Tex...");
        loadTexBtn->setFixedWidth(52);
        connect(loadTexBtn, &QPushButton::clicked, this, [this, i]() { SelectLayerTexture(i); });

        m_LayerTexLabels[i] = new QLabel("Procedural");
        m_LayerTexLabels[i]->setStyleSheet("color: #9CA3AF; font-size: 10px;");
        m_LayerTexLabels[i]->setMaximumWidth(75);

        row->addWidget(swatch);
        row->addWidget(m_LayerBtns[i], 1);
        row->addWidget(loadTexBtn);
        layersLayout->addLayout(row);
        layersLayout->addWidget(m_LayerTexLabels[i]);
    }
    m_LayerBtns[0]->setChecked(true);

    paintPageLayout->addWidget(layersGroup);
    m_ModeStack->addWidget(paintPage);

    // === PAGE 2: GRASS LAYING ===
    QWidget* grassPage = new QWidget();
    QVBoxLayout* grassPageLayout = new QVBoxLayout(grassPage);
    grassPageLayout->setContentsMargins(0, 0, 0, 0);

    QGroupBox* grassGroup = new QGroupBox("Grass Laying", grassPage);
    QVBoxLayout* grassLayout = new QVBoxLayout(grassGroup);
    grassLayout->setContentsMargins(8, 12, 8, 8);
    grassLayout->setSpacing(6);

    QHBoxLayout* grassToggleRow = new QHBoxLayout();
    m_GrassModeGroup = new QButtonGroup(this);
    m_GrassModeGroup->setExclusive(true);
    m_GrassAddBtn = new QPushButton("Paint Grass");
    m_GrassAddBtn->setCheckable(true);
    m_GrassEraseBtn = new QPushButton("Erase Grass");
    m_GrassEraseBtn->setCheckable(true);
    m_GrassModeGroup->addButton(m_GrassAddBtn);
    m_GrassModeGroup->addButton(m_GrassEraseBtn);
    m_GrassAddBtn->setChecked(true);
    grassToggleRow->addWidget(m_GrassAddBtn);
    grassToggleRow->addWidget(m_GrassEraseBtn);
    grassLayout->addLayout(grassToggleRow);

    QFormLayout* grassForm = new QFormLayout();
    grassForm->setSpacing(6);

    QHBoxLayout* densityRow = new QHBoxLayout();
    m_GrassDensitySlider = new QSlider(Qt::Horizontal);
    m_GrassDensitySlider->setRange(1, 50);
    m_GrassDensitySlider->setValue(18);
    m_GrassDensitySpin = new QSpinBox();
    m_GrassDensitySpin->setRange(1, 50);
    m_GrassDensitySpin->setValue(18);
    connect(m_GrassDensitySlider, &QSlider::valueChanged, m_GrassDensitySpin, &QSpinBox::setValue);
    connect(m_GrassDensitySpin, qOverload<int>(&QSpinBox::valueChanged), m_GrassDensitySlider, &QSlider::setValue);
    densityRow->addWidget(m_GrassDensitySlider);
    densityRow->addWidget(m_GrassDensitySpin);
    grassForm->addRow("Density", densityRow);

    QHBoxLayout* scaleRow = new QHBoxLayout();
    m_GrassScaleSlider = new QSlider(Qt::Horizontal);
    m_GrassScaleSlider->setRange(40, 300);
    m_GrassScaleSlider->setValue(100);
    m_GrassScaleSpin = new QDoubleSpinBox();
    m_GrassScaleSpin->setRange(0.4, 3.0);
    m_GrassScaleSpin->setSingleStep(0.1);
    m_GrassScaleSpin->setValue(1.0);
    connect(m_GrassScaleSlider, &QSlider::valueChanged, this, [this](int val) {
        m_GrassScaleSpin->setValue(val / 100.0);
    });
    connect(m_GrassScaleSpin, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double val) {
        m_GrassScaleSlider->setValue((int)(val * 100));
    });
    scaleRow->addWidget(m_GrassScaleSlider);
    scaleRow->addWidget(m_GrassScaleSpin);
    grassForm->addRow("Blade Scale", scaleRow);
    grassLayout->addLayout(grassForm);

    QHBoxLayout* grassTexRow = new QHBoxLayout();
    QPushButton* grassTexBtn = new QPushButton("Grass Texture...");
    connect(grassTexBtn, &QPushButton::clicked, this, &TerrainEditorPanel::SelectGrassTexture);
    m_GrassTexLabel = new QLabel("Procedural");
    m_GrassTexLabel->setStyleSheet("color: #9CA3AF; font-size: 11px;");
    grassTexRow->addWidget(grassTexBtn);
    grassTexRow->addWidget(m_GrassTexLabel, 1);
    grassLayout->addLayout(grassTexRow);

    QPushButton* clearGrassBtn = new QPushButton("Clear All Grass");
    connect(clearGrassBtn, &QPushButton::clicked, this, &TerrainEditorPanel::ClearAllGrass);
    grassLayout->addWidget(clearGrassBtn);

    grassPageLayout->addWidget(grassGroup);
    m_ModeStack->addWidget(grassPage);

    connect(m_ModeGroup, &QButtonGroup::idClicked, m_ModeStack, &QStackedWidget::setCurrentIndex);

    mainLayout->addWidget(m_ModeStack);

    // --- Brush Properties Group ---
    QGroupBox* brushGroup = new QGroupBox("Brush Settings", this);
    QFormLayout* brushLayout = new QFormLayout(brushGroup);
    brushLayout->setContentsMargins(8, 12, 8, 8);
    brushLayout->setSpacing(8);

    // Brush Size
    QHBoxLayout* sizeLayout = new QHBoxLayout();
    m_BrushSizeSlider = new QSlider(Qt::Horizontal);
    m_BrushSizeSlider->setRange(1, 100);
    m_BrushSizeSlider->setValue(14);
    
    m_BrushSizeSpinBox = new QSpinBox();
    m_BrushSizeSpinBox->setRange(1, 100);
    m_BrushSizeSpinBox->setValue(14);

    connect(m_BrushSizeSlider, &QSlider::valueChanged, m_BrushSizeSpinBox, &QSpinBox::setValue);
    connect(m_BrushSizeSpinBox, qOverload<int>(&QSpinBox::valueChanged), m_BrushSizeSlider, &QSlider::setValue);

    sizeLayout->addWidget(m_BrushSizeSlider);
    sizeLayout->addWidget(m_BrushSizeSpinBox);
    brushLayout->addRow("Size", sizeLayout);

    // Brush Strength
    QHBoxLayout* strengthLayout = new QHBoxLayout();
    m_BrushStrengthSlider = new QSlider(Qt::Horizontal);
    m_BrushStrengthSlider->setRange(1, 100);
    m_BrushStrengthSlider->setValue(50);

    m_BrushStrengthSpinBox = new QDoubleSpinBox();
    m_BrushStrengthSpinBox->setRange(0.01, 1.0);
    m_BrushStrengthSpinBox->setSingleStep(0.05);
    m_BrushStrengthSpinBox->setValue(0.5);

    connect(m_BrushStrengthSlider, &QSlider::valueChanged, this, [this](int value) {
        m_BrushStrengthSpinBox->setValue(value / 100.0);
    });
    connect(m_BrushStrengthSpinBox, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double value) {
        m_BrushStrengthSlider->setValue((int)(value * 100));
    });

    strengthLayout->addWidget(m_BrushStrengthSlider);
    strengthLayout->addWidget(m_BrushStrengthSpinBox);
    brushLayout->addRow("Strength", strengthLayout);

    mainLayout->addWidget(brushGroup);
    
    // --- Exit Button ---
    m_ExitBtn = new QPushButton("Close Terrain Sculptor", this);
    m_ExitBtn->setProperty("variant", "danger");
    connect(m_ExitBtn, &QPushButton::clicked, this, &TerrainEditorPanel::ExitRequested);
    mainLayout->addWidget(m_ExitBtn);
    
    this->setEnabled(false);
}

void TerrainEditorPanel::SetEntity(Heron::Entity entity)
{
    m_SelectionContext = entity;
    
    if (m_SelectionContext && m_SelectionContext.HasComponent<Heron::TerrainComponent>()) {
        this->setEnabled(true);
        auto& tc = m_SelectionContext.GetComponent<Heron::TerrainComponent>();
        for (int i = 0; i < 4; ++i) {
            if (tc.LayerTexturePaths[i].empty()) {
                m_LayerTexLabels[i]->setText("Procedural");
            } else {
                QFileInfo fi(QString::fromStdString(tc.LayerTexturePaths[i]));
                m_LayerTexLabels[i]->setText(fi.fileName());
            }
        }
        if (tc.GrassTexturePath.empty()) {
            m_GrassTexLabel->setText("Procedural");
        } else {
            QFileInfo fi(QString::fromStdString(tc.GrassTexturePath));
            m_GrassTexLabel->setText(fi.fileName());
        }
    } else {
        this->setEnabled(false);
    }
}

void TerrainEditorPanel::SelectLayerTexture(int layerIndex)
{
    if (!m_SelectionContext || !m_SelectionContext.HasComponent<Heron::TerrainComponent>()) return;
    QString fileName = QFileDialog::getOpenFileName(this, "Select Layer Texture", "", "Images (*.png *.jpg *.jpeg *.bmp *.tga)");
    if (!fileName.isEmpty()) {
        auto& tc = m_SelectionContext.GetComponent<Heron::TerrainComponent>();
        tc.LayerTexturePaths[layerIndex] = fileName.toStdString();
        tc.LayerTextures[layerIndex] = nullptr; // Lazy reload on GL thread
        QFileInfo fi(fileName);
        m_LayerTexLabels[layerIndex]->setText(fi.fileName());
        emit TerrainModified();
    }
}

void TerrainEditorPanel::SelectGrassTexture()
{
    if (!m_SelectionContext || !m_SelectionContext.HasComponent<Heron::TerrainComponent>()) return;
    QString fileName = QFileDialog::getOpenFileName(this, "Select Grass Blade Texture", "", "Images (*.png *.jpg *.jpeg *.bmp *.tga)");
    if (!fileName.isEmpty()) {
        auto& tc = m_SelectionContext.GetComponent<Heron::TerrainComponent>();
        tc.GrassTexturePath = fileName.toStdString();
        tc.GrassTexture = nullptr; // Lazy reload on GL thread
        QFileInfo fi(fileName);
        m_GrassTexLabel->setText(fi.fileName());
        emit TerrainModified();
    }
}

void TerrainEditorPanel::ClearAllGrass()
{
    if (!m_SelectionContext || !m_SelectionContext.HasComponent<Heron::TerrainComponent>()) return;
    auto& tc = m_SelectionContext.GetComponent<Heron::TerrainComponent>();
    tc.GrassInstances.clear();
    tc.GrassMesh = nullptr;
    tc.GrassDirty = false;
    emit TerrainModified();
}

TerrainEditorPanel::ToolMode TerrainEditorPanel::GetToolMode() const
{
    int id = m_ModeGroup->checkedId();
    if (id == 1) return ToolMode::Paint;
    if (id == 2) return ToolMode::Grass;
    return ToolMode::Sculpt;
}

TerrainEditorPanel::BrushType TerrainEditorPanel::GetActiveBrush() const
{
    if (m_RaiseBtn->isChecked()) return BrushType::Raise;
    if (m_LowerBtn->isChecked()) return BrushType::Lower;
    if (m_FlattenBtn->isChecked()) return BrushType::Flatten;
    if (m_SmoothBtn->isChecked()) return BrushType::Smooth;
    return BrushType::Raise;
}

int TerrainEditorPanel::GetPaintLayer() const
{
    int id = m_LayerGroup->checkedId();
    return (id >= 0 && id <= 3) ? id : 0;
}

float TerrainEditorPanel::GetBrushSize() const
{
    return (float)m_BrushSizeSlider->value();
}

float TerrainEditorPanel::GetBrushStrength() const
{
    return (float)m_BrushStrengthSpinBox->value();
}

int TerrainEditorPanel::GetGrassDensity() const
{
    return m_GrassDensitySlider->value();
}

float TerrainEditorPanel::GetGrassBladeScale() const
{
    return (float)m_GrassScaleSpin->value();
}

bool TerrainEditorPanel::IsGrassErase() const
{
    return m_GrassEraseBtn->isChecked();
}
