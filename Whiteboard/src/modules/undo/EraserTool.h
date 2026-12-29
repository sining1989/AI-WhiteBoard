#pragma once
#include <QObject>
#include <QPointF>
#include <QRectF>
#include <QList>
#include <QGraphicsItem>

class WhiteboardScene;
class QUndoStack;

// ============================================================
// EraserTool - 橡皮擦工具
// 支持：点擦除 / 区域擦除，操作可撤销
// ============================================================
class EraserTool : public QObject
{
    Q_OBJECT
public:
    enum EraserMode {
        PointErase,     // 点擦除（接触到的图元）
        AreaErase       // 区域擦除（矩形区域内所有图元）
    };

    explicit EraserTool(WhiteboardScene* scene, QObject* parent = nullptr);

    void setMode(EraserMode mode) { m_mode = mode; }
    EraserMode mode() const { return m_mode; }

    void setEraserSize(qreal size) { m_eraserSize = size; }
    qreal eraserSize() const { return m_eraserSize; }

    // 事件处理
    void onMousePress(const QPointF& pos);
    void onMouseMove(const QPointF& pos);
    void onMouseRelease(const QPointF& pos);

    // 获取橡皮擦矩形（用于绘制橡皮擦提示框）
    QRectF eraserRect(const QPointF& center) const;

signals:
    void itemsErased(const QList<QGraphicsItem*>& items);

private:
    void eraseAt(const QPointF& pos);
    void commitErasedItems();
    bool itemIntersectsWithEraser(QGraphicsItem* item, const QRectF& eraseRect);  // 精确相交检查

    WhiteboardScene*        m_scene;
    EraserMode              m_mode;
    qreal                   m_eraserSize;
    bool                    m_erasing;
    QPointF                 m_areaStart;
    QList<QGraphicsItem*>   m_pendingErase; // 待擦除的图元
    QList<QGraphicsItem*>   m_erasedItems;  // 已擦除的图元（用于commit）
};
