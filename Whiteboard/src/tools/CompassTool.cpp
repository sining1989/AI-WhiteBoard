#include "CompassTool.h"
#include "core/WhiteboardScene.h"
#include "modules/undo/UndoCommands.h"
#include "modules/layers/LayerManager.h"
#include "modules/layers/LayerItem.h"
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QGraphicsEllipseItem>
#include <QtMath>

static constexpr qreal COMP_PX_PER_CM = 40.0;

CompassTool::CompassTool(WhiteboardScene* scene, QObject* parent)
    : DrawingTool(scene, parent)
    , m_state(Idle)
    , m_radius(120.0)
    , m_drawing(false)
    , m_drawRadius(0)
{
}

void CompassTool::activate()
{
    m_state = Idle;
    m_drawing = false;
    QPointF c = m_scene->sceneRect().center();
    m_needleTip = c;
    m_penTip    = c + QPointF(m_radius, 0);
    m_scene->update();
}

void CompassTool::deactivate()
{
    m_state   = Idle;
    m_drawing = false;
}

bool CompassTool::hitTestSelect(const QPointF& pos) const
{
    // 命中针脚附近或两腿范围
    qreal dNeedle = QLineF(pos, m_needleTip).length();
    if (dNeedle < 30.0) return true;
    // 命中整体包围盒
    return selectBoundingRect().contains(pos);
}

void CompassTool::moveBy(const QPointF& delta)
{
    m_needleTip += delta;
    m_penTip    += delta;
    m_scene->update();
}

QRectF CompassTool::selectBoundingRect() const
{
    // 包含针脚+笔脚+圆规头部区域
    qreal top  = qMin(m_needleTip.y(), m_penTip.y()) - m_radius - 40;
    qreal bot  = qMax(m_needleTip.y(), m_penTip.y()) + 20;
    qreal left = qMin(m_needleTip.x(), m_penTip.x()) - 20;
    qreal righ = qMax(m_needleTip.x(), m_penTip.x()) + 20;
    return QRectF(left, top, righ - left, bot - top);
}



void CompassTool::onMousePress(const QPointF& pos, Qt::MouseButton btn)
{
    if (btn == Qt::RightButton) { activate(); return; }
    if (btn != Qt::LeftButton)  return;

    m_dragStart    = pos;
    m_needleAtPress = m_needleTip;
    m_penAtPress   = m_penTip;

    qreal dNeedle = QLineF(pos, m_needleTip).length();
    qreal dPen    = QLineF(pos, m_penTip).length();

    if (dNeedle < 18.0) {
        m_state = DraggingCenter;
    } else if (dPen < 18.0) {
        m_state = AdjustingRadius;
    } else {
        // 开始绘制：从鼠标位置作为圆心，拖出半径
        m_needleTip  = pos;
        m_penTip     = pos;
        m_radius     = 0;
        m_drawing    = true;
        m_drawRadius = 0;
        m_state      = Drawing;
    }
}

void CompassTool::onMouseMove(const QPointF& pos)
{
    switch (m_state) {
    case DraggingCenter: {
        QPointF delta = pos - m_dragStart;
        m_needleTip = m_needleAtPress + delta;
        m_penTip    = m_penAtPress    + delta;
        m_scene->update();
        break;
    }
    case AdjustingRadius: {
        m_penTip = pos;
        m_radius = QLineF(m_needleTip, m_penTip).length();
        m_radius = qBound(10.0, m_radius, 500.0);
        m_scene->update();
        break;
    }
    case Drawing: {
        m_penTip  = pos;
        m_radius  = QLineF(m_needleTip, pos).length();
        m_drawRadius = m_radius;
        m_scene->update();
        break;
    }
    default: break;
    }
}

void CompassTool::onMouseRelease(const QPointF& pos, Qt::MouseButton btn)
{
    if (btn != Qt::LeftButton) return;

    if (m_state == Drawing && m_drawRadius > 5) {
        // 提交圆形到画布
        QRectF circleRect(m_needleTip.x() - m_drawRadius,
                          m_needleTip.y() - m_drawRadius,
                          m_drawRadius * 2, m_drawRadius * 2);

        auto* ellipseItem = new QGraphicsEllipseItem(circleRect);
        QPen pen(m_scene->penColor(), m_scene->penWidth(), Qt::SolidLine, Qt::RoundCap);
        ellipseItem->setPen(pen);
        ellipseItem->setBrush(Qt::NoBrush);

        LayerManager* lm = m_scene->layerManager();
        LayerItem* drawLayer = lm->getLayer(LayerManager::DrawingLayer);
        if (drawLayer) ellipseItem->setParentItem(drawLayer);
        else           m_scene->addItem(ellipseItem);

        m_scene->undoStack()->push(new AddShapeCommand(m_scene, ellipseItem));
        emit circleDrawn(m_needleTip, m_drawRadius);

        // 绘制完成后保留圆规在当前位置
        m_penTip = m_needleTip + QPointF(m_drawRadius, 0);
        m_radius = m_drawRadius;
    }

    m_drawing = false;
    m_state   = Idle;
    m_scene->update();
}

void CompassTool::onPaintOverlay(QPainter* painter, const QRectF&)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::TextAntialiasing);

    drawPreviewCircle(painter);
    drawCompass(painter);

    painter->restore();
}

// ─── 绘制预览圆 ───────────────────────────────────────────────────────────
void CompassTool::drawPreviewCircle(QPainter* painter)
{
    if (m_radius < 1) return;

    // 虚线预览圆
    QPen circlePen(m_scene->penColor(), m_scene->penWidth() + 0.5, Qt::DashLine);
    circlePen.setDashPattern({6, 4});
    painter->setPen(circlePen);
    painter->setBrush(Qt::NoBrush);
    painter->drawEllipse(m_needleTip, m_radius, m_radius);

    // 半径标注
    QPointF midPt = (m_needleTip + m_penTip) / 2;
    qreal cm = m_radius / COMP_PX_PER_CM;
    QString rText = QString("r = %1 cm").arg(cm, 0, 'f', 1);

    QFont rf; rf.setFamily("Arial"); rf.setPointSize(9); rf.setBold(true);
    painter->setFont(rf);
    QFontMetrics fm(rf);
    QRectF tr(midPt + QPointF(6, -14), QSizeF(fm.horizontalAdvance(rText) + 10, 18));
    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(255, 255, 255, 200));
    painter->drawRoundedRect(tr, 3, 3);
    painter->setPen(QColor(50, 50, 160));
    painter->drawText(tr, Qt::AlignCenter, rText);
}

// ─── 绘制金属质感圆规图形 ──────────────────────────────────────────────────
void CompassTool::drawCompass(QPainter* painter)
{
    // 圆规形态：
    //   顶部铰链点 = 两脚交汇处（在针脚和笔脚连线的上方）
    //   针脚 = m_needleTip
    //   笔脚 = m_penTip

    QLineF axis(m_needleTip, m_penTip);
    qreal legSpread = axis.length();  // 两脚间距（= 半径）

    // 圆规顶点（铰链）在 needleTip 上方，高度约 = 腿长
    qreal legLen = qMax(80.0, legSpread * 1.2);
    // 铰链在两脚中点正上方
    QPointF midFoot = (m_needleTip + m_penTip) / 2;
    QPointF up = QPointF(0, -1);  // 默认向上

    // 实际铰链位置：让两腿等长
    // 针脚方向 = midFoot → needleTip（单位向量）
    // 铰链到针脚距离 = 铰链到笔脚距离 = legLen
    // 用几何方法求铰链位置
    QPointF pivotPos;
    {
        // 两脚各 legLen，分开 legSpread
        qreal halfSpread = legSpread / 2.0;
        qreal h = qSqrt(qMax(0.0, legLen * legLen - halfSpread * halfSpread));

        // 铰链垂直于底边方向，在中点上方
        QPointF perp;
        if (legSpread > 1) {
            QPointF axisDir = (m_penTip - m_needleTip) / legSpread;
            perp = QPointF(-axisDir.y(), axisDir.x());  // 旋转90度（向上）
            // 选择上方（视觉上）
            if (perp.y() > 0) perp = -perp;  // 确保向上
        } else {
            perp = QPointF(0, -1);
        }
        pivotPos = midFoot + perp * h;
    }

    // 腿宽（像素）
    qreal legW = 5.0;

    // 绘制辅助函数：绘制一条金属腿（从 A 到 B，宽度 legW）
    auto drawLeg = [&](const QPointF& from, const QPointF& to, bool isNeedle) {
        QLineF legLine(from, to);
        qreal len = legLine.length();
        if (len < 1) return;

        QPointF dir  = (to - from) / len;
        QPointF perp(-dir.y(), dir.x());

        // 腿的四个角点（梯形：顶端宽，脚端细）
        qreal topW   = legW;
        qreal botW   = isNeedle ? 2.0 : 3.0;

        QPointF tl = from + perp * (topW / 2);
        QPointF tr2 = from - perp * (topW / 2);
        QPointF bl = to   + perp * (botW / 2);
        QPointF br = to   - perp * (botW / 2);

        QPainterPath legPath;
        legPath.moveTo(tl);
        legPath.lineTo(tr2);
        legPath.lineTo(br);
        legPath.lineTo(bl);
        legPath.closeSubpath();

        // 金属渐变
        QLinearGradient lg(from + perp * (topW / 2), from - perp * (topW / 2));
        lg.setColorAt(0.0, QColor(245, 248, 252));
        lg.setColorAt(0.3, QColor(210, 215, 225));
        lg.setColorAt(0.6, QColor(195, 200, 215));
        lg.setColorAt(1.0, QColor(235, 238, 245));

        painter->setPen(QPen(QColor(120, 128, 148), 0.8));
        painter->setBrush(lg);
        painter->drawPath(legPath);

        // 高光边
        painter->setPen(QPen(QColor(255, 255, 255, 150), 0.8));
        painter->drawLine(tl, bl);
    };

    // ── 画两腿 ──────────────────────────────────────────────
    drawLeg(pivotPos, m_needleTip, true);
    drawLeg(pivotPos, m_penTip,    false);

    // ── 铰链（顶部圆形）──────────────────────────────────────
    {
        QRadialGradient rg(pivotPos - QPointF(4, 4), 12);
        rg.setColorAt(0, QColor(250, 252, 255));
        rg.setColorAt(0.5, QColor(210, 218, 230));
        rg.setColorAt(1.0, QColor(160, 168, 185));
        painter->setPen(QPen(QColor(110, 120, 140), 1.2));
        painter->setBrush(rg);
        painter->drawEllipse(pivotPos, 10, 10);

        // 铰链高光
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(255, 255, 255, 160));
        painter->drawEllipse(pivotPos - QPointF(3, 3), 4, 3);

        // 铰链螺丝（小点）
        painter->setBrush(QColor(120, 125, 140));
        painter->drawEllipse(pivotPos, 3, 3);
    }

    // ── 针脚尖端 ────────────────────────────────────────────
    {
        painter->setPen(QPen(QColor(80, 80, 100), 1.2));
        painter->setBrush(QColor(40, 40, 60));
        painter->drawEllipse(m_needleTip, 4, 4);
        // 高光
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(255, 255, 255, 180));
        painter->drawEllipse(m_needleTip - QPointF(1.5, 1.5), 1.5, 1.5);
    }

    // ── 笔脚（铅笔头）──────────────────────────────────────
    {
        // 笔头方向（从腿末端向外）
        QLineF penLeg(pivotPos, m_penTip);
        QPointF penDir = penLeg.length() > 1 ?
            (m_penTip - pivotPos) / penLeg.length() : QPointF(0, 1);

        QPointF penBase = m_penTip - penDir * 14;
        QPointF perp(-penDir.y(), penDir.x());

        // 铅笔矩形
        QPointF pl0 = penBase + perp * 3;
        QPointF pl1 = penBase - perp * 3;
        QPointF pl2 = m_penTip - perp * 1.2;
        QPointF pl3 = m_penTip + perp * 1.2;

        QPainterPath penPath;
        penPath.moveTo(pl0);
        penPath.lineTo(pl1);
        penPath.lineTo(pl2);
        penPath.lineTo(pl3);
        penPath.closeSubpath();

        painter->setPen(QPen(QColor(80, 60, 40), 1.0));
        painter->setBrush(QColor(255, 220, 100));
        painter->drawPath(penPath);

        // 铅笔尖
        QPainterPath tipPath;
        tipPath.moveTo(m_penTip - perp * 1.2);
        tipPath.lineTo(m_penTip + perp * 1.2);
        tipPath.lineTo(m_penTip + penDir * 4);
        tipPath.closeSubpath();
        painter->setBrush(QColor(60, 40, 20));
        painter->drawPath(tipPath);
    }

    // ── 操作提示 ─────────────────────────────────────────────
    {
        QString hint;
        switch (m_state) {
        case DraggingCenter:   hint = "移动圆心"; break;
        case AdjustingRadius:  hint = QString("半径: %1 cm").arg(m_radius / COMP_PX_PER_CM, 0, 'f', 1); break;
        case Drawing:          hint = QString("画圆  r = %1 cm").arg(m_drawRadius / COMP_PX_PER_CM, 0, 'f', 1); break;
        default:
            hint = "拖动针脚=移动 | 拖动笔脚=调半径 | 空白处拖动=画圆";
            break;
        }
        QFont hf; hf.setPointSize(8);
        painter->setFont(hf);
        painter->setPen(QColor(80, 80, 160, 200));
        painter->drawText(m_needleTip + QPointF(-60, 30), hint);
    }
}
