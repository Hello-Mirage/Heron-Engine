#pragma once

#include <QWidget>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QButtonGroup>
#include <QStackedWidget>
#include <QLabel>
#include "Heron/Scene/Entity.h"

class TerrainEditorPanel : public QWidget
{
    Q_OBJECT

public:
    TerrainEditorPanel(QWidget* parent = nullptr);
    ~TerrainEditorPanel() = default;

    void SetEntity(Heron::Entity entity);

    enum class ToolMode {
        Sculpt, Paint, Grass
    };

    enum class BrushType {
        Raise, Lower, Flatten, Smooth
    };

    ToolMode GetToolMode() const;
    BrushType GetActiveBrush() const;
    int GetPaintLayer() const;
    float GetBrushSize() const;
    float GetBrushStrength() const;
    int GetGrassDensity() const;
    float GetGrassBladeScale() const;
    bool IsGrassErase() const;

signals:
    void ExitRequested();
    void TerrainModified();

private:
    void SelectLayerTexture(int layerIndex);
    void SelectGrassTexture();
    void ClearAllGrass();

    Heron::Entity m_SelectionContext;

    // Mode switcher
    QButtonGroup* m_ModeGroup;
    QPushButton* m_ModeSculptBtn;
    QPushButton* m_ModePaintBtn;
    QPushButton* m_ModeGrassBtn;
    QStackedWidget* m_ModeStack;

    // Sculpt page
    QButtonGroup* m_ToolGroup;
    QPushButton* m_RaiseBtn;
    QPushButton* m_LowerBtn;
    QPushButton* m_FlattenBtn;
    QPushButton* m_SmoothBtn;

    // Paint page
    QButtonGroup* m_LayerGroup;
    QPushButton* m_LayerBtns[4];
    QLabel* m_LayerTexLabels[4];

    // Grass page
    QButtonGroup* m_GrassModeGroup;
    QPushButton* m_GrassAddBtn;
    QPushButton* m_GrassEraseBtn;
    QSlider* m_GrassDensitySlider;
    QSpinBox* m_GrassDensitySpin;
    QSlider* m_GrassScaleSlider;
    QDoubleSpinBox* m_GrassScaleSpin;
    QLabel* m_GrassTexLabel;

    // Shared brush properties
    QSlider* m_BrushSizeSlider;
    QSpinBox* m_BrushSizeSpinBox;
    QSlider* m_BrushStrengthSlider;
    QDoubleSpinBox* m_BrushStrengthSpinBox;

    QPushButton* m_ExitBtn;
};
