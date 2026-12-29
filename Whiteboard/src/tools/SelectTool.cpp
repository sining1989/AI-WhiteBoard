#include "SelectTool.h"
#include "core/WhiteboardScene.h"
#include <QPainter>
#include <QGraphicsItem>
#include <QDebug>

SelectTool::SelectTool(WhiteboardScene* scene, QObject* parent)
    : DrawingTool(scene, parent)
    , m_state(Idle)
    , m_hoveredItem(nullptr)
    , m_hoveredTool(nullptr)
    , m_selectedOverlayTool(nullptr)
{
}

void SelectTool::activate()
{
    m_state = Idle;
    m_hoveredItem = nullptr;
    m_hoveredTool = nullptr;
    m_selectedOverlayTool = nullptr;
    // 清除所有 overlay 工具的选中状态
    for (DrawingTool* t : m_scene->overlayTools())
        t->setSelected(false);
    m_scene->update();
}

void SelectTool::deactivate()
{
    m_scene->clearSelection();
    for (DrawingTool* t : m_scene->overlayTools())
        t->setSelected(false);
    m_selectedOverlayTool = nullptr;
    m_state = Idle;
    m_scene->update();
}

void SelectTool::onMousePress(const QPointF& pos, Qt::MouseButton btn)
{
    if (btn == Qt::RightButton) {
        deleteSelected();
        return;
    }

    if (btn == Qt::LeftButton) {
        // 先检查是否命中 overlay 工具（优先）
        DrawingTool* hitTool = overlayToolAt(pos);
        if (hitTool) {
            // 清除 QGraphicsItem 选中
            m_scene->clearSelection();
            m_selectedItems.clear();
            // 清除其他 overlay 工具选中
            for (DrawingTool* t : m_scene->overlayTools())
                t->setSelected(false);
            hitTool->setSelected(true);
            m_selectedOverlayTool = hitTool;
            m_state = DraggingTool;
            m_dragStartPos = pos;
            emit selectionChanged(1);
            m_scene->update();
            return;
        }

        // 再检查 QGraphicsItem
        QGraphicsItem* clickedItem = itemAt(pos);
        if (clickedItem) {
            // 清除 overlay 工具选中
            for (DrawingTool* t : m_scene->overlayTools())
                t->setSelected(false);
            m_selectedOverlayTool = nullptr;

            m_state = DraggingItem;
            m_dragStartPos = pos;
            m_selectedItems = m_scene->selectedItems();
            if (!m_selectedItems.contains(clickedItem)) {
                m_scene->clearSelection();
                clickedItem->setSelected(true);
                m_selectedItems = m_scene->selectedItems();
            }
        } else {
            // 空区域开始框选
            m_state = Selecting;
            m_startPos = pos;
            m_selectionRect = QRectF(pos, pos);
            m_scene->clearSelection();
            for (DrawingTool* t : m_scene->overlayTools())
                t->setSelected(false);
            m_selectedOverlayTool = nullptr;
        }

        emit selectionChanged(m_scene->selectedItems().size());
        m_scene->update();
    }
}

void SelectTool::onMouseMove(const QPointF& pos)
{
    if (m_state == DraggingTool && m_selectedOverlayTool) {
        QPointF delta = pos - m_dragStartPos;
        m_selectedOverlayTool->moveBy(delta);
        m_dragStartPos = pos;
    } else if (m_state == DraggingItem) {
        QPointF delta = pos - m_dragStartPos;
        for (QGraphicsItem* item : m_selectedItems) {
            item->setPos(item->pos() + delta);
        }
        m_dragStartPos = pos;
    } else if (m_state == Selecting) {
        m_selectionRect = QRectF(m_startPos, pos).normalized();
        m_scene->update();
    } else {
        // Idle: 高亮悬停
        DrawingTool* hitTool = overlayToolAt(pos);
        QGraphicsItem* hovered = hitTool ? nullptr : itemAt(pos);
        bool changed = (hovered != m_hoveredItem) || (hitTool != m_hoveredTool);
        m_hoveredItem = hovered;
        m_hoveredTool = hitTool;
        if (changed) m_scene->update();
    }
}

void SelectTool::onMouseRelease(const QPointF& pos, Qt::MouseButton btn)
{
    if (btn == Qt::LeftButton) {
        if (m_state == Selecting) {
            m_selectionRect = QRectF(m_startPos, pos).normalized();
            // 选择框内所有 QGraphicsItem（跳过背景/阴影）
            QList<QGraphicsItem*> items = m_scene->items(m_selectionRect,
                                                          Qt::IntersectsItemShape);
            for (QGraphicsItem* item : items) {
                if (!item->isVisible()) continue;
                if (item->type() == QGraphicsItemGroup::Type) continue;
                QVariant tag = item->data(0);
                if (tag.isValid()) {
                    QString tagStr = tag.toString();
                    if (tagStr == "background" || tagStr == "shadow" || tagStr == "tool")
                        continue;
                }
                // 自动赋予 selectable 标志
                if (!item->flags().testFlag(QGraphicsItem::ItemIsSelectable)) {
                    item->setFlag(QGraphicsItem::ItemIsSelectable, true);
                    item->setFlag(QGraphicsItem::ItemIsMovable, true);
                }
                item->setSelected(true);
            }
            // 选择框内所有 overlay 工具
            for (DrawingTool* t : m_scene->overlayTools()) {
                if (!t->selectBoundingRect().isNull() &&
                    m_selectionRect.intersects(t->selectBoundingRect())) {
                    t->setSelected(true);
                }
            }
            int total = m_scene->selectedItems().size();
            for (DrawingTool* t : m_scene->overlayTools())
                if (t->isSelected()) total++;
            emit selectionChanged(total);
        }
        m_state = Idle;
        m_selectionRect = QRectF();
        m_scene->update();
    }
}

QCursor SelectTool::cursor() const
{
    if (m_hoveredTool) return Qt::SizeAllCursor;
    if (m_hoveredItem) return Qt::SizeAllCursor;
    return Qt::CrossCursor;
}

void SelectTool::onPaintOverlay(QPainter* painter, const QRectF&)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);

    // 悬停的 QGraphicsItem 高亮
    if (m_hoveredItem && m_state == Idle) {
        painter->setPen(QPen(QColor(66, 133, 244, 180), 2, Qt::DashLine));
        painter->setBrush(Qt::NoBrush);
        QRectF br = m_hoveredItem->mapToScene(m_hoveredItem->boundingRect()).boundingRect();
        painter->drawRect(br);
    }

    // 悬停的 overlay 工具高亮
    if (m_hoveredTool && m_state == Idle) {
        painter->setPen(QPen(QColor(255, 165, 0, 200), 2, Qt::DashLine));
        painter->setBrush(Qt::NoBrush);
        QRectF br = m_hoveredTool->selectBoundingRect();
        if (!br.isNull()) painter->drawRect(br);
    }

    // 选中的 QGraphicsItem 高亮
    for (QGraphicsItem* item : m_scene->selectedItems()) {
        painter->setPen(QPen(QColor(66, 133, 244, 220), 2));
        painter->setBrush(QColor(66, 133, 244, 20));
        QRectF br = item->mapToScene(item->boundingRect()).boundingRect();
        painter->drawRect(br);
        // 四角手柄
        painter->setBrush(QColor(66, 133, 244, 220));
        const qreal H = 6.0;
        for (const QPointF& c : {br.topLeft(), br.topRight(), br.bottomLeft(), br.bottomRight()})
            painter->drawRect(QRectF(c.x()-H/2, c.y()-H/2, H, H));
    }

    // 选中的 overlay 工具高亮
    for (DrawingTool* t : m_scene->overlayTools()) {
        if (t->isSelected()) {
            painter->setPen(QPen(QColor(255, 100, 30, 230), 2, Qt::DashLine));
            painter->setBrush(QColor(255, 165, 0, 15));
            QRectF br = t->selectBoundingRect();
            if (!br.isNull()) {
                painter->drawRect(br);
                // 移动提示标签
                painter->setPen(QColor(255, 100, 30, 230));
                QFont f; f.setPointSize(8); painter->setFont(f);
                painter->drawText(br.topLeft() + QPointF(4, -4), t->name());
            }
        }
    }

    // 框选矩形
    if (!m_selectionRect.isNull() && !m_selectionRect.isEmpty()) {
        painter->setPen(QPen(QColor(66, 133, 244, 200), 1));
        painter->setBrush(QColor(66, 133, 244, 40));
        painter->drawRect(m_selectionRect);
    }

    // 选中数量提示
    int toolCount = 0;
    for (DrawingTool* t : m_scene->overlayTools()) if (t->isSelected()) toolCount++;
    int total = m_scene->selectedItems().size() + toolCount;
    if (total > 0) {
        painter->save();
        QFont f; f.setPointSize(9);
        painter->setFont(f);
        painter->setPen(QPen(QColor(66, 133, 244, 200), 1));
        painter->setBrush(QColor(255,255,255,180));
        QRectF hintRect(0, 0, 140, 22);
        hintRect.moveBottomRight(m_scene->sceneRect().bottomRight() - QPointF(10, 10));
        painter->drawRoundedRect(hintRect, 4, 4);
        painter->drawText(hintRect, Qt::AlignCenter,
                         QString("已选中 %1 项 | 右键删除").arg(total));
        painter->restore();
    }

    painter->restore();
}

void SelectTool::deleteSelected()
{
    // 删除选中 QGraphicsItem
    QList<QGraphicsItem*> selected = m_scene->selectedItems();
    for (QGraphicsItem* item : selected) {
        m_scene->removeItem(item);
        delete item;
    }
    m_scene->clearSelection();

    // 删除（移除）选中 overlay 工具
    for (DrawingTool* t : m_scene->overlayTools()) {
        if (t->isSelected()) {
            t->setVisible(false);
            t->setSelected(false);
        }
    }
    // 从 overlayTools 列表中移除不可见的工具
    m_scene->removeInvisibleOverlayTools();

    m_selectedOverlayTool = nullptr;
    emit selectionChanged(0);
    m_scene->update();
}

QGraphicsItem* SelectTool::itemAt(const QPointF& pos) const
{
    QList<QGraphicsItem*> items = m_scene->items(pos);
    for (QGraphicsItem* item : items) {
        // 跳过背景/阴影用的 item（通过 tag 属性标识）
        QVariant tag = item->data(0);
        if (tag.isValid()) {
            QString tagStr = tag.toString();
            if (tagStr == "background" || tagStr == "shadow" || tagStr == "tool")
                continue;
        }
        // 跳过不可见或父 item（LayerItem 等容器）
        if (!item->isVisible()) continue;
        if (item->type() == QGraphicsItemGroup::Type) continue;

        // 优先返回有 selectable 标志的
        if (item->flags().testFlag(QGraphicsItem::ItemIsSelectable))
            return item;

        // 对于没有 selectable 标志但可见的非背景 item，自动赋予可选/可移动标志
        item->setFlag(QGraphicsItem::ItemIsSelectable, true);
        item->setFlag(QGraphicsItem::ItemIsMovable, true);
        return item;
    }
    return nullptr;
}

DrawingTool* SelectTool::overlayToolAt(const QPointF& pos) const
{
    // 倒序遍历（后添加的工具在上层）
    const QList<DrawingTool*>& tools = m_scene->overlayTools();
    for (int i = tools.size() - 1; i >= 0; --i) {
        DrawingTool* t = tools[i];
        if (t->isVisible() && t->hitTestSelect(pos))
            return t;
    }
    return nullptr;
}
