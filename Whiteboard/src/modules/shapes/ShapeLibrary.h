#pragma once
#include <QObject>
#include <QList>
#include <QString>
#include <QRectF>
#include <QPointF>
#include <QPainterPath>

class QGraphicsScene;
class ShapeItem;

// ============================================================
// 模块5：形状库
// 支持多种基础形状，与直尺/圆规/量角器联动，吸附精准
// ============================================================

enum ShapeType {
    Shape_Line,         // 直线
    Shape_Rectangle,    // 矩形
    Shape_RoundRect,    // 圆角矩形
    Shape_Ellipse,      // 椭圆/圆
    Shape_Triangle,     // 等边三角形
    Shape_RightTriangle,// 直角三角形
    Shape_Diamond,      // 菱形
    Shape_Pentagon,     // 五边形
    Shape_Hexagon,      // 六边形
    Shape_Star5,        // 五角星
    Shape_Arrow,        // 箭头
    Shape_DoubleArrow,  // 双向箭头
    Shape_Cloud,        // 云朵
    Shape_Heart,        // 心形
    Shape_Cross,        // 十字
    Shape_Custom        // 自定义路径
};

struct ShapeDefinition {
    ShapeType   type;
    QString     name;
    QString     icon;       // Unicode或图标路径
    QString     category;   // 基础形状/箭头/标注/自然
};

class ShapeLibrary : public QObject
{
    Q_OBJECT
public:
    explicit ShapeLibrary(QGraphicsScene* scene, QObject* parent = nullptr);

    // 获取所有形状定义
    QList<ShapeDefinition> allShapes() const { return m_shapes; }
    QList<ShapeDefinition> shapesByCategory(const QString& cat) const;

    // 创建形状路径
    static QPainterPath createShapePath(ShapeType type, const QRectF& rect);

    // 在场景中创建形状图元
    ShapeItem* createShape(ShapeType type, const QRectF& rect,
                            const QColor& stroke, const QColor& fill,
                            qreal strokeWidth = 2.0);

    // 吸附功能：将点吸附到最近的网格/形状端点
    QPointF snapPoint(const QPointF& pos, qreal snapRadius = 15.0) const;

    // 直尺吸附：将角度约束为 0/15/30/45/60/75/90 度
    qreal snapAngle(qreal angle, qreal snapDegree = 15.0) const;

private:
    void registerBuiltinShapes();

    QGraphicsScene*         m_scene;
    QList<ShapeDefinition>  m_shapes;
};
