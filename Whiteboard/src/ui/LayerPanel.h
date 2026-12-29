#pragma once
#include <QWidget>

class LayerManager;
class QCheckBox;
class QSlider;
class QLabel;
class QListWidget;

// ============================================================
// LayerPanel - 图层管理面板
// 显示四层架构，支持显示/隐藏/锁定/透明度调整、统计显示
// ============================================================
class LayerPanel : public QWidget
{
    Q_OBJECT
public:
    explicit LayerPanel(LayerManager* mgr, QWidget* parent = nullptr);

public slots:
    void refreshLayerStats();  // 刷新图层内容数量统计

private slots:
    void onLayerVisibilityChanged(int layerIndex, bool visible);
    void onLayerLockedChanged(int layerIndex, bool locked);
    void onLayerOpacityChanged(int layerIndex, int opacity);

private:
    void setupUI();
    void buildLayerRow(QWidget* container, int layerIndex,
                       const QString& name, const QString& icon);

    LayerManager* m_layerManager;
};
