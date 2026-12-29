#include "RulerTool.h"
#include "core/WhiteboardScene.h"
#include "modules/undo/UndoCommands.h"
#include "modules/layers/LayerManager.h"
#include "modules/layers/LayerItem.h"
#include <QPainter>
#include <QGraphicsLineItem>
#include <QLinearGradient>
#include <QtMath>

// 每厘米对应的像素数（1cm = 37.8px，这里用 40px = 1cm 方便刻度显示）
static constexpr qreal PIXELS_PER_CM = 40.0;

RulerTool::RulerTool(WhiteboardScene* scene, QObject* parent)
    : DrawingTool(scene, parent)
    , m_angleSnap(true)
    , m_snapDegree(15.0)
    , m_rulerLength(20 * PIXELS_PER_CM)  // 默认 20cm
    , m_snappedAngle(0)
    , m_snappedLength(0)
{
}

void RulerTool::activate()
{
    m_mode = Idle;
    QPointF c = m_scene->sceneRect().center();
    m_rulerStart = c - QPointF(m_rulerLength / 2, 0);
    m_rulerEnd   = c + QPointF(m_rulerLength / 2, 0);
    m_rulerAngle = 0.0;
    m_hitTest = HitNone;
    m_scene->update();
}

void RulerTool::deactivate()
{
    m_mode = Idle;
    m_hitTest = HitNone;
}

bool RulerTool::hitTestSelect(const QPointF& pos) const
{
    return hitTest(pos) != HitNone;
}

void RulerTool::moveBy(const QPointF& delta)
{
    m_rulerStart += delta;
    m_rulerEnd   += delta;
    m_scene->update();
}

QRectF RulerTool::selectBoundingRect() const
{
    QLineF rulerLine(m_rulerStart, m_rulerEnd);
    qreal len = rulerLine.length();
    if (len < 1) return QRectF();
    QPointF dir = (m_rulerEnd - m_rulerStart) / len;
    QPointF perp(-dir.y(), dir.x());
    qreal halfH = 26.0;  // 匹配新的半高度
    QPointF p0 = m_rulerStart - perp * halfH;
    QPointF p1 = m_rulerStart + perp * halfH;
    QPointF p2 = m_rulerEnd   + perp * halfH;
    QPointF p3 = m_rulerEnd   - perp * halfH;
    QPolygonF poly; poly << p0 << p1 << p2 << p3;
    return poly.boundingRect();
}

RulerTool::HitTest RulerTool::hitTest(const QPointF& pos) const
{
    QLineF rulerLine(m_rulerStart, m_rulerEnd);
    qreal len = rulerLine.length();
    if (len < 1) return HitNone;

    // 计算点在尺子坐标系中的位置（沿尺子方向 u, 垂直方向 v）
    QPointF d = pos - m_rulerStart;
    QPointF dir = (m_rulerEnd - m_rulerStart) / len;
    QPointF perp(-dir.y(), dir.x());
    qreal u = QPointF::dotProduct(d, dir);
    qreal v = QPointF::dotProduct(d, perp);

    qreal rulerHalfH = 20.0;  // 尺子半高（含边框）
    qreal endCapR    = 14.0;

    // 检测端点拉伸手柄（小圆圈区域）
    if (u < endCapR && qAbs(v) < rulerHalfH) return HitStart;
    if (u > len - endCapR && qAbs(v) < rulerHalfH) return HitEnd;

    // 检测尺子内部（移动）
    if (u >= 0 && u <= len && qAbs(v) < rulerHalfH * 0.6) return HitBody;

    // 检测尺子边缘（旋转）
    if (u >= 0 && u <= len && qAbs(v) < rulerHalfH * 1.4) return HitEdge;

    return HitNone;
}

void RulerTool::onMousePress(const QPointF& pos, Qt::MouseButton btn)
{
    if (btn == Qt::RightButton) {
        activate();
        return;
    }
    if (btn != Qt::LeftButton) return;

    m_hitTest = hitTest(pos);

    switch (m_hitTest) {
    case HitStart:
        m_mode = StretchRuler;
        m_stretchFixed = m_rulerEnd;
        break;
    case HitEnd:
        m_mode = StretchRuler;
        m_stretchFixed = m_rulerStart;
        break;
    case HitEdge:
        m_mode = RotateRuler;
        m_originalLine = QLineF(m_rulerStart, m_rulerEnd);
        m_rotateStartAngle = QLineF(m_rulerStart, pos).angle();
        break;
    case HitBody: {
        m_mode = MoveRuler;
        m_dragOffset = pos - m_rulerStart;
        break;
    }
    default:
        m_mode = DrawLine;
        m_drawStart = pos;
        m_snappedEnd = pos;
        break;
    }
}

void RulerTool::onMouseMove(const QPointF& pos)
{
    HitTest currentHit = hitTest(pos);
    if (m_mode == Idle && currentHit != m_hitTest) {
        m_hitTest = currentHit;
        m_scene->update();
    }

    switch (m_mode) {
    case MoveRuler: {
        QPointF newStart = pos - m_dragOffset;
        QPointF delta = newStart - m_rulerStart;
        m_rulerStart += delta;
        m_rulerEnd   += delta;
        m_scene->update();
        break;
    }
    case StretchRuler: {
        // 以固定端为起点，鼠标为另一端
        qreal newLen = QLineF(m_stretchFixed, pos).length();
        newLen = qBound(2 * PIXELS_PER_CM, newLen, 60 * PIXELS_PER_CM);
        QLineF newLine = QLineF::fromPolar(newLen, QLineF(m_stretchFixed, pos).angle());
        newLine.translate(m_stretchFixed);

        if (m_hitTest == HitStart) {
            m_rulerStart = newLine.p2();
        } else {
            m_rulerEnd = newLine.p2();
        }
        // 确保 rulerStart 始终在左侧
        if (m_hitTest == HitStart) {
            m_rulerStart = newLine.p2();
        } else {
            m_rulerEnd = newLine.p2();
        }
        m_rulerLength = QLineF(m_rulerStart, m_rulerEnd).length();
        m_scene->update();
        break;
    }
    case RotateRuler: {
        qreal currentAngle = QLineF(m_rulerStart, pos).angle();
        qreal deltaAngle = currentAngle - m_rotateStartAngle;
        if (m_angleSnap) {
            deltaAngle = qRound(deltaAngle / m_snapDegree) * m_snapDegree;
        }
        QLineF rotated = m_originalLine;
        rotated.setAngle(m_originalLine.angle() + deltaAngle);
        m_rulerStart = rotated.p1();
        m_rulerEnd   = rotated.p2();
        m_rulerAngle = rotated.angle();
        m_rulerLength = rotated.length();
        m_scene->update();
        break;
    }
    case DrawLine: {
        if (m_angleSnap) {
            QLineF line(m_drawStart, pos);
            qreal snapped = qRound(line.angle() / m_snapDegree) * m_snapDegree;
            QLineF sl = QLineF::fromPolar(line.length(), snapped);
            sl.translate(m_drawStart);
            m_snappedEnd = sl.p2();
            m_snappedAngle = snapped;
        } else {
            m_snappedEnd = pos;
            m_snappedAngle = QLineF(m_drawStart, pos).angle();
        }
        m_snappedLength = QLineF(m_drawStart, m_snappedEnd).length();
        m_scene->update();
        break;
    }
    default: break;
    }
}

void RulerTool::onMouseRelease(const QPointF&, Qt::MouseButton btn)
{
    if (btn != Qt::LeftButton) return;

    if (m_mode == DrawLine && m_snappedLength > 5) {
        auto* lineItem = new QGraphicsLineItem(QLineF(m_drawStart, m_snappedEnd));
        QPen pen(m_scene->penColor(), m_scene->penWidth(), Qt::SolidLine, Qt::RoundCap);
        lineItem->setPen(pen);

        LayerManager* lm = m_scene->layerManager();
        LayerItem* drawLayer = lm->getLayer(LayerManager::DrawingLayer);
        if (drawLayer) {
            lineItem->setParentItem(drawLayer);
        } else {
            m_scene->addItem(lineItem);
        }
        m_scene->undoStack()->push(new AddShapeCommand(m_scene, lineItem));
    }

    m_mode = Idle;
    m_hitTest = HitNone;
    m_scene->update();
}

void RulerTool::onPaintOverlay(QPainter* painter, const QRectF&)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::TextAntialiasing);

    drawRuler(painter);

    // 绘制预览直线
    if (m_mode == DrawLine && m_snappedLength > 1) {
        QPen previewPen(m_scene->penColor(), m_scene->penWidth(), Qt::SolidLine, Qt::RoundCap);
        painter->setPen(previewPen);
        painter->drawLine(m_drawStart, m_snappedEnd);

        // 端点
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(66, 133, 244, 200));
        painter->drawEllipse(m_drawStart, 4, 4);
        painter->drawEllipse(m_snappedEnd, 4, 4);

        // 长度标注（cm）
        QPointF mid = (m_drawStart + m_snappedEnd) / 2;
        qreal cm = m_snappedLength / PIXELS_PER_CM;
        QString info = QString("%1 cm  %2°").arg(cm, 0, 'f', 1).arg(int(m_snappedAngle));

        painter->setPen(QColor(30, 30, 30));
        QFont f; f.setPointSize(9); f.setBold(true);
        painter->setFont(f);
        // 背景
        QFontMetrics fm(f);
        QRectF tr = fm.boundingRect(info).adjusted(-4, -2, 4, 2);
        tr.moveTopLeft(mid + QPointF(8, -14));
        painter->setBrush(QColor(255, 255, 255, 200));
        painter->setPen(Qt::NoPen);
        painter->drawRoundedRect(tr, 3, 3);
        painter->setPen(QColor(50, 50, 200));
        painter->drawText(tr, Qt::AlignCenter, info);
    }

    painter->restore();
}

// ─────────────────────────────────────────────────────────────────────────────
// 绘制金属质感直尺
// ─────────────────────────────────────────────────────────────────────────────
void RulerTool::drawRuler(QPainter* painter)
{
    QLineF line(m_rulerStart, m_rulerEnd);
    qreal len = line.length();
    if (len < 1) return;

    qreal angleDeg = -line.angle();
    qreal h = 50.0;  // 尺子总高度（宽度方向，增大以提升可操作性）

    painter->save();
    painter->translate(m_rulerStart);
    painter->rotate(angleDeg);

    // ── 1. 尺子主体（金属渐变）──────────────────────────────
    QRectF rulerRect(0, -h / 2, len, h);

    // 金属渐变：亮银色
    QLinearGradient metalGrad(0, -h / 2, 0, h / 2);
    metalGrad.setColorAt(0.00, QColor(230, 232, 235));  // 顶部亮
    metalGrad.setColorAt(0.15, QColor(245, 247, 250));  // 高光
    metalGrad.setColorAt(0.30, QColor(210, 215, 220));  // 略暗
    metalGrad.setColorAt(0.50, QColor(195, 200, 208));  // 中间
    metalGrad.setColorAt(0.70, QColor(215, 220, 228));  // 渐亮
    metalGrad.setColorAt(0.85, QColor(240, 242, 245));  // 高光条
    metalGrad.setColorAt(1.00, QColor(200, 205, 212));  // 底部

    painter->setPen(Qt::NoPen);
    painter->setBrush(metalGrad);
    painter->drawRect(rulerRect);

    // ── 2. 上边缘高光线 ──────────────────────────────────────
    painter->setPen(QPen(QColor(255, 255, 255, 180), 1.2));
    painter->drawLine(QPointF(0, -h / 2 + 0.5), QPointF(len, -h / 2 + 0.5));

    // ── 3. 下边缘暗线 ────────────────────────────────────────
    painter->setPen(QPen(QColor(140, 145, 155, 200), 1.2));
    painter->drawLine(QPointF(0, h / 2 - 0.5), QPointF(len, h / 2 - 0.5));

    // ── 4. 外边框 ────────────────────────────────────────────
    painter->setPen(QPen(QColor(155, 160, 170, 220), 1.0));
    painter->setBrush(Qt::NoBrush);
    painter->drawRect(rulerRect);

    // ── 5. 刻度线（cm / mm）──────────────────────────────────
    // 刻度只在上半部分（从顶边向下）
    int totalCm = int(len / PIXELS_PER_CM);
    painter->setClipRect(rulerRect);

    for (int mm = 0; mm <= totalCm * 10; ++mm) {
        qreal x = mm * PIXELS_PER_CM / 10.0;
        if (x > len) break;

        bool isCm   = (mm % 10 == 0);
        bool isHalf = (mm % 5  == 0);

        // 上边刻度（随高度调整）
        qreal tickTop;
        if (isCm)       tickTop = 18.0;
        else if (isHalf) tickTop = 12.0;
        else             tickTop = 7.0;

        qreal tickPen = isCm ? 1.2 : (isHalf ? 0.9 : 0.7);
        painter->setPen(QPen(QColor(50, 50, 60), tickPen));
        painter->drawLine(QPointF(x, -h / 2), QPointF(x, -h / 2 + tickTop));

        // 下边对称刻度（半高）
        painter->drawLine(QPointF(x, h / 2), QPointF(x, h / 2 - tickTop * 0.7));
    }
    painter->setClipping(false);

    // ── 6. cm 数字（上排，从顶部往下 16px 处）────────────────
    {
        QFont numFont;
        numFont.setFamily("Arial");
        numFont.setPointSize(7);
        painter->setFont(numFont);

        for (int cm = 0; cm <= totalCm; ++cm) {
            qreal x = cm * PIXELS_PER_CM;
            if (x > len + 1) break;

            painter->setPen(QPen(QColor(30, 30, 40), 1));
            QString label = QString::number(cm);
            QFontMetrics fm(numFont);
            qreal tw = fm.horizontalAdvance(label);
            // 上侧数字（位置随高度调整）
            painter->drawText(QPointF(x - tw / 2, -h / 2 + 28), label);
            // 下侧数字（倒序，模仿真尺双面）
            painter->save();
            painter->translate(x, h / 2 - 18);
            painter->rotate(180);
            painter->drawText(QPointF(-tw / 2, 0), label);
            painter->restore();
        }
    }

    // ── 7. 中心参考线（细红虚线）──────────────────────────────
    painter->setPen(QPen(QColor(200, 80, 80, 120), 0.5, Qt::DashLine));
    painter->drawLine(QPointF(0, 0), QPointF(len, 0));

    // ── 8. 端点拉伸手柄 ──────────────────────────────────────
    auto drawHandle = [&](qreal x, bool hovered) {
        QLinearGradient hg(x - 8, -8, x + 8, 8);
        hg.setColorAt(0, hovered ? QColor(100, 160, 240) : QColor(200, 205, 215));
        hg.setColorAt(1, hovered ? QColor(50, 100, 200)  : QColor(160, 165, 178));
        painter->setPen(QPen(QColor(100, 105, 120), 1.2));
        painter->setBrush(hg);
        painter->drawEllipse(QPointF(x, 0), 8, 8);
        // 内部高光
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(255, 255, 255, 100));
        painter->drawEllipse(QPointF(x - 2, -3), 3, 2);
    };

    bool startHover = (m_hitTest == HitStart);
    bool endHover   = (m_hitTest == HitEnd);
    drawHandle(0,   startHover);
    drawHandle(len, endHover);

    // ── 9. 旋转手柄（边缘中点小箭头提示）──────────────────────
    if (m_hitTest == HitEdge) {
        qreal mx = len / 2;
        painter->setPen(QPen(QColor(66, 133, 244, 180), 1.5));
        painter->setBrush(Qt::NoBrush);
        // 旋转弧线提示
        painter->drawArc(QRectF(mx - 10, h / 2, 20, 14),
                         0 * 16, 180 * 16);
    }

    // ── 10. 长度标注（中部，仅非绘线模式）──────────────────────
    {
        qreal cm = len / PIXELS_PER_CM;
        QString lenText = QString("%1 cm").arg(cm, 0, 'f', 1);
        QFont lf; lf.setFamily("Arial"); lf.setPointSize(8); lf.setBold(true);
        painter->setFont(lf);
        painter->setPen(QPen(QColor(60, 60, 120), 1));
        QFontMetrics fm(lf);
        qreal tw = fm.horizontalAdvance(lenText);
        painter->drawText(QPointF(len / 2 - tw / 2, h / 2 + 14), lenText);
    }

    painter->restore();

    // ── 11. 操作提示 ─────────────────────────────────────────
    if (m_hitTest != HitNone) {
        QString tip;
        switch (m_hitTest) {
        case HitStart: case HitEnd: tip = "拖动拉伸尺子"; break;
        case HitEdge:  tip = "拖动旋转尺子"; break;
        case HitBody:  tip = "拖动移动尺子"; break;
        default: break;
        }
        if (!tip.isEmpty()) {
            QPointF mid = (m_rulerStart + m_rulerEnd) / 2 + QPointF(0, 30);
            QFont tf; tf.setPointSize(8);
            painter->setFont(tf);
            painter->setPen(QColor(100, 100, 200, 200));
            painter->drawText(mid, tip);
        }
    }
}
