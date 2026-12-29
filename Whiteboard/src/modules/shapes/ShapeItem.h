#pragma once
#include <QGraphicsPathItem>
#include "ShapeLibrary.h"

// ============================================================
// ShapeItem - 可编辑的形状图元
// 支持选中后的控制点调整大小
// ============================================================
class ShapeItem : public QGraphicsPathItem
{
public:
    explicit ShapeItem(ShapeType type, const QRectF& rect,
                       QGraphicsItem* parent = nullptr);

    ShapeType shapeType() const { return m_shapeType; }
    QRectF shapeRect() const { return m_rect; }

    void setShapeRect(const QRectF& rect);
    void setStrokeWidth(qreal w);
    void setFillColor(const QColor& c);
    void setStrokeColor(const QColor& c);

    // 序列化（用于撤销/保存）
    QVariantMap toVariant() const;
    static ShapeItem* fromVariant(const QVariantMap& data);

protected:
    void paint(QPainter* painter,
               const QStyleOptionGraphicsItem* option,
               QWidget* widget) override;

private:
    void updatePath();

    ShapeType   m_shapeType;
    QRectF      m_rect;
    QColor      m_strokeColor;
    QColor      m_fillColor;
    qreal       m_strokeWidth;
};
