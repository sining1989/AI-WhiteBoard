#pragma once
#include "DrawingTool.h"
#include <QPointF>
#include <QRectF>
#include <QList>
#include <QGraphicsItem>

// ============================================================
// 选择工具
// 支持框选、单击选中、移动、删除选中元素
// 同时支持选中并移动 overlay 工具（直尺/三角尺/量角器/圆规）
// ============================================================
class SelectTool : public DrawingTool
{
    Q_OBJECT
public:
    explicit SelectTool(WhiteboardScene* scene, QObject* parent = nullptr);

    QString name() const override { return "选择"; }
    void activate() override;
    void deactivate() override;

    void onMousePress(const QPointF& pos, Qt::MouseButton btn) override;
    void onMouseMove(const QPointF& pos) override;
    void onMouseRelease(const QPointF& pos, Qt::MouseButton btn) override;
    void onPaintOverlay(QPainter* painter, const QRectF& rect) override;

    QCursor cursor() const override;

    // 删除当前选中项
    void deleteSelected();

signals:
    void selectionChanged(int count);

private:
    QGraphicsItem* itemAt(const QPointF& pos) const;
    DrawingTool*   overlayToolAt(const QPointF& pos) const;

    enum State { Idle, DraggingItem, DraggingTool, Selecting } m_state;

    QPointF     m_startPos;
    QPointF     m_dragStartPos;
    QRectF      m_selectionRect;
    QList<QGraphicsItem*> m_selectedItems;  // 拖拽时的 QGraphicsItem 快照
    DrawingTool* m_selectedOverlayTool = nullptr;  // 当前选中的 overlay 工具

    // 当前鼠标下的项（单选高亮）
    QGraphicsItem* m_hoveredItem = nullptr;
    DrawingTool*   m_hoveredTool = nullptr;
};
