#include "ShapeItem.h"
#include "ShapeLibrary.h"
#include <QPainter>
#include <QStyleOptionGraphicsItem>

ShapeItem::ShapeItem(ShapeType type, const QRectF& rect, QGraphicsItem* parent)
    : QGraphicsPathItem(parent)
    , m_shapeType(type)
    , m_rect(rect)
    , m_strokeColor(Qt::black)
    , m_fillColor(Qt::transparent)
    , m_strokeWidth(2.0)
{
    // 不在构造时设置 Selectable/Movable，由 WhiteboardScene::setCurrentTool 统一控制
    // 避免与场景的 flag 管理冲突
    setFlag(QGraphicsItem::ItemIsSelectable, false);
    setFlag(QGraphicsItem::ItemIsMovable, false);
    updatePath();
}

void ShapeItem::setShapeRect(const QRectF& rect)
{
    m_rect = rect;
    updatePath();
}

void ShapeItem::setStrokeWidth(qreal w)
{
    m_strokeWidth = w;
    updatePath();
}

void ShapeItem::setFillColor(const QColor& c)
{
    m_fillColor = c;
    setBrush(QBrush(c));
}

void ShapeItem::setStrokeColor(const QColor& c)
{
    m_strokeColor = c;
    updatePath();
}

void ShapeItem::updatePath()
{
    QPainterPath p = ShapeLibrary::createShapePath(m_shapeType, m_rect);
    setPath(p);
    setPen(QPen(m_strokeColor, m_strokeWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    setBrush(QBrush(m_fillColor));
}

void ShapeItem::paint(QPainter* painter,
                      const QStyleOptionGraphicsItem* option,
                      QWidget* widget)
{
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);

    // 选中时绘制蓝色高亮遮罩
    if (option->state & QStyle::State_Selected) {
        painter->save();
        painter->setPen(Qt::NoPen);
        // 半透明蓝色覆盖原路径
        QColor selFill(66, 133, 244, 30);
        painter->setBrush(selFill);
        painter->drawPath(path());
        painter->restore();
    }

    // 绘制形状本体（父类会用已设置的 pen/brush 绘制）
    QGraphicsPathItem::paint(painter, option, widget);

    // 选中时绘制虚线边框和控制点
    if (option->state & QStyle::State_Selected) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);

        // 虚线边框
        QPen selPen(QColor(66, 133, 244), 1.5, Qt::DashLine);
        selPen.setDashPattern({4, 3});
        painter->setPen(selPen);
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(m_rect.adjusted(-1, -1, 1, 1));

        // 绘制8个控制点（白色填充+蓝色边框，圆形）
        QPen handlePen(QColor(66, 133, 244), 1.5);
        painter->setPen(handlePen);
        painter->setBrush(Qt::white);
        QList<QPointF> handles = {
            m_rect.topLeft(), m_rect.topRight(),
            m_rect.bottomLeft(), m_rect.bottomRight(),
            QPointF(m_rect.center().x(), m_rect.top()),
            QPointF(m_rect.center().x(), m_rect.bottom()),
            QPointF(m_rect.left(), m_rect.center().y()),
            QPointF(m_rect.right(), m_rect.center().y()),
        };
        for (const auto& h : handles)
            painter->drawEllipse(h, 5, 5);

        painter->restore();
    }
}

QVariantMap ShapeItem::toVariant() const
{
    return QVariantMap{
        {"type", static_cast<int>(m_shapeType)},
        {"x", m_rect.x()}, {"y", m_rect.y()},
        {"w", m_rect.width()}, {"h", m_rect.height()},
        {"stroke", m_strokeColor.name()},
        {"fill", m_fillColor.name()},
        {"strokeWidth", m_strokeWidth}
    };
}

ShapeItem* ShapeItem::fromVariant(const QVariantMap& data)
{
    ShapeType type = static_cast<ShapeType>(data["type"].toInt());
    QRectF rect(data["x"].toDouble(), data["y"].toDouble(),
                data["w"].toDouble(), data["h"].toDouble());
    auto* item = new ShapeItem(type, rect);
    item->setStrokeColor(QColor(data["stroke"].toString()));
    item->setFillColor(QColor(data["fill"].toString()));
    item->setStrokeWidth(data["strokeWidth"].toDouble());
    return item;
}
