#pragma once
#include <QObject>
#include <QList>
#include <QString>

class LayerItem;
class QGraphicsScene;

// ============================================================
// 模块2：图层管理器
// 四层架构：背景层/绘图层/文字层/工具层
// ============================================================
class LayerManager : public QObject
{
    Q_OBJECT
public:
    enum LayerType {
        BackgroundLayer = 0,  // 背景层（最底部）
        DrawingLayer    = 1,  // 绘图层（笔迹、形状）
        TextLayer       = 2,  // 文字层
        ToolLayer       = 3   // 工具层（直尺、量角器等，最顶部）
    };

    explicit LayerManager(QObject* parent = nullptr);
    ~LayerManager();

    void initialize(QGraphicsScene* scene);

    // 获取图层
    LayerItem* getLayer(LayerType type) const;

    // 图层控制
    void setLayerVisible(LayerType type, bool visible);
    void setLayerLocked(LayerType type, bool locked);
    void setLayerOpacity(LayerType type, qreal opacity);
    bool isLayerVisible(LayerType type) const;
    bool isLayerLocked(LayerType type) const;
    qreal layerOpacity(LayerType type) const;

    // 图层名称
    QString layerName(LayerType type) const;

    // 清空所有图层内容（保留图层结构）
    void clearAllLayers();

    // 获取所有图层（从底到顶）
    QList<LayerItem*> allLayers() const { return m_layers; }

signals:
    void layerChanged(int layerIndex);

private:
    QList<LayerItem*>   m_layers;
    QGraphicsScene*     m_scene;
};
