#include "LayerManager.h"
#include "LayerItem.h"
#include <QGraphicsScene>
#include <QGraphicsRectItem>

LayerManager::LayerManager(QObject* parent)
    : QObject(parent)
    , m_scene(nullptr)
{
}

LayerManager::~LayerManager()
{
}

void LayerManager::initialize(QGraphicsScene* scene)
{
    m_scene = scene;
    m_layers.clear();

    // 创建四层架构（从下到上）
    auto* bgLayer   = new LayerItem("背景层", 0);
    auto* drawLayer = new LayerItem("绘图层", 10);
    auto* textLayer = new LayerItem("文字层", 20);
    auto* toolLayer = new LayerItem("工具层", 30);

    m_layers.append(bgLayer);
    m_layers.append(drawLayer);
    m_layers.append(textLayer);
    m_layers.append(toolLayer);

    // 设置tag
    bgLayer->setData(0, "background");
    toolLayer->setData(0, "tool");

    for (auto* layer : m_layers) {
        scene->addItem(layer);
    }

    // 背景层标记（透明占位，真正背景由 WhiteboardView::drawBackground() 绘制）
    QGraphicsRectItem* bg = new QGraphicsRectItem(scene->sceneRect());
    bg->setBrush(Qt::NoBrush);   // 透明，不覆盖 drawBackground() 的图案
    bg->setPen(Qt::NoPen);
    bg->setParentItem(bgLayer);
    bg->setData(0, "background"); // 保留 tag，橡皮擦跳过
}

LayerItem* LayerManager::getLayer(LayerType type) const
{
    if (type >= 0 && type < m_layers.size())
        return m_layers[type];
    return nullptr;
}

void LayerManager::setLayerVisible(LayerType type, bool visible)
{
    LayerItem* layer = getLayer(type);
    if (layer) {
        layer->setVisible(visible);
        emit layerChanged(type);
    }
}

void LayerManager::setLayerLocked(LayerType type, bool locked)
{
    LayerItem* layer = getLayer(type);
    if (layer) {
        layer->setLocked(locked);
        emit layerChanged(type);
    }
}

void LayerManager::setLayerOpacity(LayerType type, qreal opacity)
{
    LayerItem* layer = getLayer(type);
    if (layer) {
        layer->setOpacity(opacity);
        emit layerChanged(type);
    }
}

bool LayerManager::isLayerVisible(LayerType type) const
{
    LayerItem* layer = getLayer(type);
    return layer ? layer->isVisible() : false;
}

bool LayerManager::isLayerLocked(LayerType type) const
{
    LayerItem* layer = getLayer(type);
    return layer ? layer->isLocked() : false;
}

qreal LayerManager::layerOpacity(LayerType type) const
{
    LayerItem* layer = getLayer(type);
    return layer ? layer->opacity() : 1.0;
}

QString LayerManager::layerName(LayerType type) const
{
    LayerItem* layer = getLayer(type);
    return layer ? layer->name() : QString();
}

void LayerManager::clearAllLayers()
{
    for (int i = DrawingLayer; i <= ToolLayer; ++i) {
        LayerItem* layer = getLayer(static_cast<LayerType>(i));
        if (layer) layer->clearItems();
    }
}
