#include "EraserTool.h"
#include "UndoCommands.h"
#include "core/WhiteboardScene.h"
#include <QGraphicsScene>
#include <QGraphicsItem>
#include <QGraphicsPathItem>
#include <QPainterPath>

EraserTool::EraserTool(WhiteboardScene* scene, QObject* parent)
    : QObject(parent)
    , m_scene(scene)
    , m_mode(PointErase)
    , m_eraserSize(20.0)
    , m_erasing(false)
{
}

void EraserTool::onMousePress(const QPointF& pos)
{
    m_erasing = true;
    m_erasedItems.clear();

    if (m_mode == AreaErase) {
        m_areaStart = pos;
    } else {
        eraseAt(pos);
    }
}

void EraserTool::onMouseMove(const QPointF& pos)
{
    if (!m_erasing) return;

    if (m_mode == PointErase) {
        eraseAt(pos);
    }
    // AreaErase 在 release 时处理
}

void EraserTool::onMouseRelease(const QPointF& pos)
{
    if (!m_erasing) return;
    m_erasing = false;

    if (m_mode == AreaErase) {
        // 区域擦除
        QRectF eraseArea = QRectF(m_areaStart, pos).normalized();
        // ★ 同样使用 IntersectsItemShape 精确判断
        QList<QGraphicsItem*> items = m_scene->items(eraseArea, Qt::IntersectsItemShape);

        for (auto* item : items) {
            // 跳过已被删除或不在当前场景的 item，防止崩溃
            if (!item || item->scene() != m_scene) continue;

            QString tag = item->data(0).toString();
            if (tag == "background" || tag == "tool") continue;
            // 只擦除绘图层/文字层的直接子项
            QGraphicsItem* parent = item->parentItem();
            if (!parent) continue;
            QString parentTag = parent->data(0).toString();
            if (parentTag == "background" || parentTag == "tool") continue;
            if (!m_erasedItems.contains(item)) {
                m_erasedItems.append(item);
            }
        }
    }

    // 统一提交擦除命令
    // ★ eraseAt() 不再提前 delete item，只做 removeItem()，
    //   所以 m_erasedItems 中所有指针均有效，无需过滤
    if (!m_erasedItems.isEmpty()) {
        RemoveItemsCommand* cmd = new RemoveItemsCommand(m_scene, m_erasedItems);
        m_scene->undoStack()->push(cmd);
        emit itemsErased(m_erasedItems);
        m_erasedItems.clear();
    }
}

bool EraserTool::itemIntersectsWithEraser(QGraphicsItem* item, const QRectF& eraseRect)
{
    // ★ 统一使用 item->shape() 做精确形状相交判断，
    //   不再用 boundingRect（边界矩形比实际笔画大，容易误擦）
    QPainterPath itemShape = item->shape();

    // 将橡皮擦矩形从场景坐标映射到图元局部坐标
    QPolygonF polyInScene;
    polyInScene << eraseRect.topLeft()
                << eraseRect.topRight()
                << eraseRect.bottomRight()
                << eraseRect.bottomLeft();
    QPolygonF polyInItem = item->mapFromScene(polyInScene);

    QPainterPath erasePath;
    erasePath.addPolygon(polyInItem);
    erasePath.closeSubpath();

    return itemShape.intersects(erasePath);
}

void EraserTool::eraseAt(const QPointF& pos)
{
    QRectF eraseRect = eraserRect(pos);
    // ★ 使用 IntersectsItemShape 替代 IntersectsItemBoundingRect，
    //   只搜索形状真正与橡皮擦相交的图元，避免误擦边界矩形相交但笔画未碰到的对象
    QList<QGraphicsItem*> items = m_scene->items(eraseRect, Qt::IntersectsItemShape);

    for (auto* item : items) {
        // 跳过已被删除或不在当前场景的 item，防止崩溃
        if (!item || item->scene() != m_scene) continue;

        // 跳过背景/工具标记的 item
        QString tag = item->data(0).toString();
        if (tag == "background" || tag == "tool") continue;

        // 只擦除绘图层和文字层的直接子项（LayerItem 的 child），
        // 跳过 LayerItem 本身（它是容器）
        QGraphicsItem* parent = item->parentItem();
        if (!parent) continue;  // 顶层 item 可能是 LayerItem 自身，跳过
        QString parentTag = parent->data(0).toString();
        // 只允许擦除绘图层（无 tag）和文字层（无 tag），跳过背景层和工具层
        if (parentTag == "background" || parentTag == "tool") continue;

        if (m_erasedItems.contains(item)) continue;

        // 检查是否完全被橡皮擦覆盖，若是则立即从场景移除（实时反馈）
        if (item->boundingRect().contains(eraseRect) ||
            (itemIntersectsWithEraser(item, eraseRect) &&
             !eraseRect.contains(item->boundingRect()))) {
            // 完全覆盖：立即从 scene 移除以提供实时视觉反馈
            // ★ 不 delete item！指针保留在 m_erasedItems 中，
            //   统一由 onMouseRelease 的 RemoveItemsCommand 管理生命周期，
            //   避免悬垂指针（delete 后再访问 item->scene() 必崩）
            if (!m_erasedItems.contains(item)) {
                m_erasedItems.append(item);
            }
            if (item->scene() == m_scene) {
                m_scene->removeItem(item);
            }
        } else if (itemIntersectsWithEraser(item, eraseRect)) {
            // 部分相交：延迟到释放时删除
            if (!m_erasedItems.contains(item)) {
                m_erasedItems.append(item);
            }
        }
    }

    // 实时刷新橡皮擦经过区域，减少拖影
    m_scene->update(eraseRect.adjusted(-4, -4, 4, 4));
}

void EraserTool::commitErasedItems()
{
    // 擦除现已完成在 onMouseRelease 中，此函数保留兼容
    // ★ 不再提前 delete，所有 m_erasedItems 指针均有效
    if (!m_erasedItems.isEmpty()) {
        RemoveItemsCommand* cmd = new RemoveItemsCommand(m_scene, m_erasedItems);
        m_scene->undoStack()->push(cmd);
        emit itemsErased(m_erasedItems);
        m_erasedItems.clear();
    }
}

QRectF EraserTool::eraserRect(const QPointF& center) const
{
    return QRectF(center.x() - m_eraserSize / 2,
                  center.y() - m_eraserSize / 2,
                  m_eraserSize,
                  m_eraserSize);
}
