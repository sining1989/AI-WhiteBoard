#include "BrushTool.h"
#include "core/WhiteboardScene.h"
#include "modules/undo/UndoCommands.h"
#include <QPainter>
#include <QPainterPath>
#include <QGraphicsPathItem>
#include <QtMath>

BrushTool::BrushTool(WhiteboardScene* scene, QObject* parent)
    : DrawingTool(scene, parent)
    , m_inkColor(Qt::black)
    , m_baseWidth(8.0)
    , m_inkWetness(0.7)
    , m_drawing(false)
    , m_lastVelocity(0)
{
}

void BrushTool::activate() {}
void BrushTool::deactivate() {}

void BrushTool::onMousePress(const QPointF& pos, Qt::MouseButton btn)
{
    if (btn != Qt::LeftButton) return;
    m_drawing = true;
    m_currentStroke.clear();
    m_lastPos = pos;
    m_lastVelocity = 0;

    // 起点笔触：以点击位置为起点，压力最大（模拟落笔时按压）
    BrushPoint bp;
    bp.pos      = pos;
    bp.width    = m_baseWidth;
    bp.pressure = 1.0;   // 落笔时最大压力
    bp.opacity  = 1.0;
    m_currentStroke.append(bp);

    // 在起点立即绘制一个圆点，让用户看到落笔位置
    qreal r = m_baseWidth / 2.0;
    QPainterPath dotPath;
    dotPath.addEllipse(pos, r, r);

    auto* dotItem = new QGraphicsPathItem(dotPath);
    dotItem->setPen(Qt::NoPen);
    dotItem->setBrush(QBrush(m_inkColor));
    dotItem->setOpacity(bp.opacity);

    m_scene->addItem(dotItem);
    m_scene->undoStack()->push(new AddStrokeCommand(m_scene, dotItem));
}

void BrushTool::onMouseMove(const QPointF& pos)
{
    if (!m_drawing) return;

    QPointF delta = pos - m_lastPos;
    qreal velocity = qSqrt(delta.x()*delta.x() + delta.y()*delta.y());

    // 速度平滑（指数移动平均）
    m_lastVelocity = 0.7 * m_lastVelocity + 0.3 * velocity;

    // 毛笔效果：速度慢→宽（按压），速度快→细（提笔）
    // 使用S曲线映射
    qreal pressure = 1.0 / (1.0 + m_lastVelocity / 10.0);
    pressure = qBound(0.15, pressure, 1.0);

    qreal width = m_baseWidth * pressure * 2.0;

    // 墨色浓度（湿润效果：笔画开始浓，随行程变淡）
    qreal progress = static_cast<qreal>(m_currentStroke.size()) / 200.0;
    qreal opacity  = 1.0 - progress * m_inkWetness * 0.3;
    opacity = qBound(0.5, opacity, 1.0);

    BrushPoint bp;
    bp.pos      = pos;
    bp.width    = width;
    bp.pressure = pressure;
    bp.opacity  = opacity;
    m_currentStroke.append(bp);

    m_lastPos = pos;
}

void BrushTool::onMouseRelease(const QPointF& /*pos*/, Qt::MouseButton btn)
{
    if (btn != Qt::LeftButton || !m_drawing) return;
    m_drawing = false;

    // 至少需要起点+一个移动点才构成线段
    if (m_currentStroke.size() < 2) return;

    // 将毛笔笔画渲染到变宽多边形图元，提交到撤销栈
    buildBrushStroke();
    m_completedStrokes.append(m_currentStroke);
    m_currentStroke.clear();
}

// ============================================================
// 毛笔笔画渲染（核心）
// 使用可变宽度的连续多边形模拟毛笔效果
// ============================================================
void BrushTool::buildBrushStroke()
{
    if (m_currentStroke.size() < 2) return;

    // 构建变宽路径（左边缘 + 右边缘合并为轮廓）
    QPolygonF leftEdge, rightEdge;

    for (int i = 1; i < m_currentStroke.size(); ++i) {
        const BrushPoint& p0 = m_currentStroke[i-1];
        const BrushPoint& p1 = m_currentStroke[i];

        QPointF dir = p1.pos - p0.pos;
        qreal len = qSqrt(dir.x()*dir.x() + dir.y()*dir.y());
        if (len < 0.001) continue;

        QPointF perp(-dir.y()/len, dir.x()/len);
        qreal hw0 = p0.width / 2.0;
        qreal hw1 = p1.width / 2.0;

        if (i == 1) {
            leftEdge.append(p0.pos + perp * hw0);
            rightEdge.append(p0.pos - perp * hw0);
        }
        leftEdge.append(p1.pos + perp * hw1);
        rightEdge.append(p1.pos - perp * hw1);
    }

    // 合并为完整多边形
    QPainterPath strokePath;
    if (!leftEdge.isEmpty()) {
        strokePath.addPolygon(leftEdge);
        // 反向添加右边缘（闭合）
        QPolygonF reversed;
        for (int i = rightEdge.size()-1; i >= 0; --i)
            reversed.append(rightEdge[i]);
        strokePath.addPolygon(reversed);
        strokePath.closeSubpath();
    }

    auto* pathItem = new QGraphicsPathItem(strokePath);
    pathItem->setPen(Qt::NoPen);

    // 墨色（稍带蓝黑色调，模拟墨汁）
    QColor inkColor = m_inkColor;
    pathItem->setBrush(QBrush(inkColor));
    pathItem->setOpacity(m_currentStroke.last().opacity);

    m_scene->addItem(pathItem);
    // AddStrokeCommand 首次 push 时 redo() 因 m_ownsItem==false 不会重复 addItem
    m_scene->undoStack()->push(new AddStrokeCommand(m_scene, pathItem));
}

void BrushTool::onPaintOverlay(QPainter* painter, const QRectF&)
{
    if (!m_drawing || m_currentStroke.size() < 2) return;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    // 实时预览当前笔画（简化线条，最终提交时用完整路径）
    QPainterPath preview;
    preview.moveTo(m_currentStroke.first().pos);
    for (int i = 1; i < m_currentStroke.size() - 1; ++i) {
        QPointF c = m_currentStroke[i].pos;
        QPointF n = m_currentStroke[i+1].pos;
        preview.quadTo(c, (c + n) / 2.0);
    }
    preview.lineTo(m_currentStroke.last().pos);

    // 预览用渐变粗细
    QPen previewPen(m_inkColor, m_baseWidth * 0.8,
                    Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter->setPen(previewPen);
    painter->drawPath(preview);

    painter->restore();
}
