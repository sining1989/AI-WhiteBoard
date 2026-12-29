#include "ShapeLibrary.h"
#include "ShapeItem.h"
#include "core/WhiteboardScene.h"
#include "modules/layers/LayerManager.h"
#include "modules/layers/LayerItem.h"
#include <QGraphicsScene>
#include <QtMath>

ShapeLibrary::ShapeLibrary(QGraphicsScene* scene, QObject* parent)
    : QObject(parent)
    , m_scene(scene)
{
    registerBuiltinShapes();
}

void ShapeLibrary::registerBuiltinShapes()
{
    m_shapes = {
        // 基础形状
        { Shape_Line,         "直线",     "—",  "基础" },
        { Shape_Rectangle,    "矩形",     "▭",  "基础" },
        { Shape_RoundRect,    "圆角矩形", "▢",  "基础" },
        { Shape_Ellipse,      "椭圆",     "○",  "基础" },
        { Shape_Triangle,     "三角形",   "△",  "基础" },
        { Shape_RightTriangle,"直角三角", "◺",  "基础" },
        { Shape_Diamond,      "菱形",     "◇",  "基础" },
        { Shape_Pentagon,     "五边形",   "⬠",  "基础" },
        { Shape_Hexagon,      "六边形",   "⬡",  "基础" },
        { Shape_Star5,        "五角星",   "★",  "基础" },
        // 箭头
        { Shape_Arrow,        "单向箭头", "→",  "箭头" },
        { Shape_DoubleArrow,  "双向箭头", "↔",  "箭头" },
        // 标注/其他
        { Shape_Cloud,        "云朵",     "☁",  "标注" },
        { Shape_Heart,        "心形",     "♥",  "标注" },
        { Shape_Cross,        "十字",     "+",  "标注" },
    };
}

QList<ShapeDefinition> ShapeLibrary::shapesByCategory(const QString& cat) const
{
    QList<ShapeDefinition> result;
    for (const auto& s : m_shapes) {
        if (s.category == cat) result.append(s);
    }
    return result;
}

// ============================================================
// 核心：形状路径生成
// ============================================================
QPainterPath ShapeLibrary::createShapePath(ShapeType type, const QRectF& rect)
{
    QPainterPath path;
    qreal cx = rect.center().x();
    qreal cy = rect.center().y();
    qreal w  = rect.width();
    qreal h  = rect.height();
    qreal r  = qMin(w, h) / 2.0;

    switch (type) {
    case Shape_Line:
        path.moveTo(rect.topLeft());
        path.lineTo(rect.bottomRight());
        break;

    case Shape_Rectangle:
        path.addRect(rect);
        break;

    case Shape_RoundRect:
        path.addRoundedRect(rect, r * 0.2, r * 0.2);
        break;

    case Shape_Ellipse:
        path.addEllipse(rect);
        break;

    case Shape_Triangle: {
        QPolygonF poly;
        poly << QPointF(cx, rect.top())
             << QPointF(rect.left(), rect.bottom())
             << QPointF(rect.right(), rect.bottom());
        path.addPolygon(poly);
        path.closeSubpath();
        break;
    }

    case Shape_RightTriangle: {
        QPolygonF poly;
        poly << QPointF(rect.left(), rect.top())
             << QPointF(rect.left(), rect.bottom())
             << QPointF(rect.right(), rect.bottom());
        path.addPolygon(poly);
        path.closeSubpath();
        break;
    }

    case Shape_Diamond: {
        QPolygonF poly;
        poly << QPointF(cx, rect.top())
             << QPointF(rect.right(), cy)
             << QPointF(cx, rect.bottom())
             << QPointF(rect.left(), cy);
        path.addPolygon(poly);
        path.closeSubpath();
        break;
    }

    case Shape_Pentagon: {
        QPolygonF poly;
        for (int i = 0; i < 5; ++i) {
            qreal angle = qDegreesToRadians(-90.0 + 72.0 * i);
            poly << QPointF(cx + r * qCos(angle), cy + r * qSin(angle));
        }
        path.addPolygon(poly);
        path.closeSubpath();
        break;
    }

    case Shape_Hexagon: {
        QPolygonF poly;
        for (int i = 0; i < 6; ++i) {
            qreal angle = qDegreesToRadians(60.0 * i);
            poly << QPointF(cx + r * qCos(angle), cy + r * qSin(angle));
        }
        path.addPolygon(poly);
        path.closeSubpath();
        break;
    }

    case Shape_Star5: {
        QPolygonF poly;
        qreal innerR = r * 0.38;
        for (int i = 0; i < 10; ++i) {
            qreal angle = qDegreesToRadians(-90.0 + 36.0 * i);
            qreal cr = (i % 2 == 0) ? r : innerR;
            poly << QPointF(cx + cr * qCos(angle), cy + cr * qSin(angle));
        }
        path.addPolygon(poly);
        path.closeSubpath();
        break;
    }

    case Shape_Arrow: {
        qreal hw = h * 0.3; // 箭头半宽
        qreal nw = h * 0.15; // 杆半宽
        qreal hx = w * 0.65; // 杆长度
        QPolygonF poly;
        poly << QPointF(rect.left(),  cy - nw)
             << QPointF(rect.left() + hx, cy - nw)
             << QPointF(rect.left() + hx, cy - hw)
             << QPointF(rect.right(), cy)
             << QPointF(rect.left() + hx, cy + hw)
             << QPointF(rect.left() + hx, cy + nw)
             << QPointF(rect.left(),  cy + nw);
        path.addPolygon(poly);
        path.closeSubpath();
        break;
    }

    case Shape_DoubleArrow: {
        qreal hw = h * 0.3;
        qreal nw = h * 0.15;
        qreal hx = w * 0.3;
        QPolygonF poly;
        poly << QPointF(rect.left(), cy)
             << QPointF(rect.left() + hx, cy - hw)
             << QPointF(rect.left() + hx, cy - nw)
             << QPointF(rect.right() - hx, cy - nw)
             << QPointF(rect.right() - hx, cy - hw)
             << QPointF(rect.right(), cy)
             << QPointF(rect.right() - hx, cy + hw)
             << QPointF(rect.right() - hx, cy + nw)
             << QPointF(rect.left() + hx, cy + nw)
             << QPointF(rect.left() + hx, cy + hw);
        path.addPolygon(poly);
        path.closeSubpath();
        break;
    }

    case Shape_Cloud: {
        // 云朵：多个圆弧组合
        path.addEllipse(cx - r*0.5, cy - r*0.2, r, r*0.8);
        path.addEllipse(cx - r*0.1, cy - r*0.45, r*0.9, r*0.7);
        path.addEllipse(cx + r*0.25, cy - r*0.2, r*0.75, r*0.65);
        path.addEllipse(cx - r*0.6, cy, r*0.8, r*0.6);
        path.addEllipse(cx + r*0.0, cy + r*0.05, r*0.85, r*0.55);
        path.addEllipse(cx + r*0.5, cy, r*0.65, r*0.55);
        break;
    }

    case Shape_Heart: {
        // 心形近似（贝塞尔曲线）
        path.moveTo(cx, cy + r * 0.6);
        path.cubicTo(cx - r*1.2, cy - r*0.1,
                     cx - r*1.2, cy - r*0.9,
                     cx,          cy - r*0.35);
        path.cubicTo(cx + r*1.2, cy - r*0.9,
                     cx + r*1.2, cy - r*0.1,
                     cx,          cy + r*0.6);
        break;
    }

    case Shape_Cross: {
        qreal tw = w / 3.0;
        qreal th = h / 3.0;
        QPolygonF poly;
        poly << QPointF(cx - tw/2, rect.top())
             << QPointF(cx + tw/2, rect.top())
             << QPointF(cx + tw/2, cy - th/2)
             << QPointF(rect.right(), cy - th/2)
             << QPointF(rect.right(), cy + th/2)
             << QPointF(cx + tw/2, cy + th/2)
             << QPointF(cx + tw/2, rect.bottom())
             << QPointF(cx - tw/2, rect.bottom())
             << QPointF(cx - tw/2, cy + th/2)
             << QPointF(rect.left(), cy + th/2)
             << QPointF(rect.left(), cy - th/2)
             << QPointF(cx - tw/2, cy - th/2);
        path.addPolygon(poly);
        path.closeSubpath();
        break;
    }

    default:
        path.addRect(rect);
        break;
    }

    return path;
}

ShapeItem* ShapeLibrary::createShape(ShapeType type, const QRectF& rect,
                                     const QColor& stroke, const QColor& fill,
                                     qreal strokeWidth)
{
    ShapeItem* item = new ShapeItem(type, rect);
    item->setStrokeColor(stroke);
    item->setFillColor(fill);
    item->setStrokeWidth(strokeWidth);

    // 添加到绘图图层
    auto* wbScene = qobject_cast<WhiteboardScene*>(m_scene);
    if (wbScene) {
        LayerManager* lm = wbScene->layerManager();
        LayerItem* drawLayer = lm->getLayer(LayerManager::DrawingLayer);
        if (drawLayer) {
            item->setParentItem(drawLayer);
        } else {
            m_scene->addItem(item);
        }
    } else if (m_scene) {
        m_scene->addItem(item);
    }
    return item;
}

QPointF ShapeLibrary::snapPoint(const QPointF& pos, qreal snapRadius) const
{
    if (!m_scene) return pos;

    // 吸附到场景中形状的端点/中心点
    QPointF best = pos;
    qreal bestDist = snapRadius;

    QList<QGraphicsItem*> items = m_scene->items();
    for (auto* item : items) {
        QRectF r = item->boundingRect().translated(item->pos());
        QList<QPointF> snapPoints = {
            r.topLeft(), r.topRight(), r.bottomLeft(), r.bottomRight(), r.center(),
            QPointF(r.center().x(), r.top()), QPointF(r.center().x(), r.bottom()),
            QPointF(r.left(), r.center().y()), QPointF(r.right(), r.center().y())
        };
        for (const auto& sp : snapPoints) {
            qreal d = QLineF(pos, sp).length();
            if (d < bestDist) {
                bestDist = d;
                best = sp;
            }
        }
    }

    // 吸附到网格（30px网格）
    qreal gs = 30.0;
    QPointF gridSnap(qRound(pos.x() / gs) * gs,
                     qRound(pos.y() / gs) * gs);
    qreal gd = QLineF(pos, gridSnap).length();
    if (gd < bestDist) {
        best = gridSnap;
    }

    return best;
}

qreal ShapeLibrary::snapAngle(qreal angle, qreal snapDegree) const
{
    return qRound(angle / snapDegree) * snapDegree;
}
