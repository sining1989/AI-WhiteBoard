#include "ProtractorTool.h"
#include "core/WhiteboardScene.h"
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QFont>
#include <QFontMetrics>
#include <QtMath>

static constexpr qreal PROT_PX_PER_CM = 40.0;

ProtractorTool::ProtractorTool(WhiteboardScene* scene, QObject* parent)
    : DrawingTool(scene, parent)
    , m_radius(160.0)
    , m_baseDeg(0.0)
    , m_measuredAngle(0.0)
    , m_mode(Idle)
{
    m_center = QPointF(400, 300);
    m_measLine = m_center + QPointF(m_radius, 0);
}

void ProtractorTool::activate()
{
    m_center   = m_scene->sceneRect().center();
    m_baseDeg  = 0.0;
    m_radius   = 160.0;
    m_measLine = m_center + QPointF(0, -m_radius);
    m_measuredAngle = 90.0;
    m_mode = Idle;
    m_scene->update();
}

void ProtractorTool::deactivate()
{
    m_mode = Idle;
}

bool ProtractorTool::hitTestSelect(const QPointF& pos) const
{
    // 命中半圆区域：在圆弧内（距圆心 < radius+20），且y在圆心上方或底边附近
    QPointF d = pos - m_center;
    qreal dist = std::sqrt(d.x()*d.x() + d.y()*d.y());
    return dist < m_radius + 24.0;
}

void ProtractorTool::moveBy(const QPointF& delta)
{
    m_center   += delta;
    m_measLine += delta;
    m_scene->update();
}

QRectF ProtractorTool::selectBoundingRect() const
{
    return QRectF(m_center.x() - m_radius - 10, m_center.y() - m_radius - 10,
                  (m_radius + 10) * 2, m_radius + 30);
}

// ─── Hit Test ──────────────────────────────────────────────────────────────

bool ProtractorTool::hitCenter(const QPointF& p) const
{
    return QLineF(p, m_center).length() < 20.0;
}

bool ProtractorTool::hitArc(const QPointF& p) const
{
    qreal d = QLineF(p, m_center).length();
    // 外弧附近（r ±20）
    if (qAbs(d - m_radius) > 22.0) return false;
    // 仅上半圆（量角器弧在上）
    // 将 p 变换到量角器坐标系（以 m_baseDeg 为基准角）
    QPointF dp = p - m_center;
    qreal localAngle = qRadiansToDegrees(qAtan2(-dp.y(), dp.x())) - m_baseDeg;
    while (localAngle < 0)   localAngle += 360;
    while (localAngle > 360) localAngle -= 360;
    return localAngle >= 0 && localAngle <= 180;
}

bool ProtractorTool::hitBase(const QPointF& p, bool* leftEnd) const
{
    // 底边：从 left 到 right（沿 baseDeg 方向）
    qreal rad = qDegreesToRadians(m_baseDeg);
    QPointF dir(qCos(rad), -qSin(rad));
    QPointF left  = m_center - dir * m_radius;
    QPointF right = m_center + dir * m_radius;

    // 检测端点
    if (QLineF(p, left).length() < 16) { if (leftEnd) *leftEnd = true;  return true; }
    if (QLineF(p, right).length() < 16){ if (leftEnd) *leftEnd = false; return true; }

    // 检测底边中部（移动）
    QLineF seg(left, right);
    qreal len = seg.length();
    QPointF dv = (right - left) / len;
    qreal t = QPointF::dotProduct(p - left, dv);
    if (t < 0 || t > len) return false;
    QPointF closest = left + dv * t;
    return QLineF(p, closest).length() < 10.0;
}

bool ProtractorTool::hitMeasureLine(const QPointF& p) const
{
    // 检测测量线末端
    return QLineF(p, m_measLine).length() < 14.0;
}

// ─── Mouse Events ──────────────────────────────────────────────────────────

void ProtractorTool::onMousePress(const QPointF& pos, Qt::MouseButton btn)
{
    if (btn == Qt::RightButton) { activate(); return; }
    if (btn != Qt::LeftButton)  return;

    m_dragStart      = pos;
    m_centerAtPress  = m_center;
    m_baseAtPress    = m_baseDeg;
    m_radiusAtPress  = m_radius;

    if (hitMeasureLine(pos)) {
        m_mode = Measuring;
    } else if (hitCenter(pos)) {
        m_mode = Moving;
    } else if (hitArc(pos)) {
        m_mode = Rotating;
    } else {
        // 底边 -> 缩放 or 移动
        bool leftEnd = false;
        if (hitBase(pos, &leftEnd)) {
            // 拖动端点 = 缩放
            m_mode = Scaling;
        } else {
            // 其他区域：移动测量线
            m_mode = Measuring;
            m_measLine = pos;
        }
    }
}

void ProtractorTool::onMouseMove(const QPointF& pos)
{
    switch (m_mode) {
    case Moving: {
        QPointF delta = pos - m_dragStart;
        m_center   = m_centerAtPress + delta;
        m_measLine += delta;
        m_scene->update();
        break;
    }
    case Rotating: {
        // 旋转量角器整体（底边跟随鼠标角度）
        qreal angleCur   = qRadiansToDegrees(qAtan2(-(pos.y() - m_center.y()),
                                                      pos.x() - m_center.x()));
        qreal angleStart = qRadiansToDegrees(qAtan2(-(m_dragStart.y() - m_center.y()),
                                                      m_dragStart.x() - m_center.x()));
        qreal delta = angleCur - angleStart;
        m_baseDeg = m_baseAtPress + delta;
        m_scene->update();
        break;
    }
    case Scaling: {
        // 缩放（新半径 = 鼠标到圆心的距离）
        qreal newR = QLineF(pos, m_center).length();
        newR = qBound(60.0, newR, 400.0);
        m_radius = newR;
        m_scene->update();
        break;
    }
    case Measuring: {
        m_measLine = pos;
        // 计算角度
        // 测量线相对于底边（基准方向）的夹角
        QPointF refDir(qCos(qDegreesToRadians(m_baseDeg)),
                       -qSin(qDegreesToRadians(m_baseDeg)));
        QPointF measDir = (m_measLine - m_center);
        qreal measLen = QLineF({0,0}, measDir).length();
        if (measLen < 1) break;
        measDir /= measLen;

        qreal cosA = QPointF::dotProduct(refDir, measDir);
        cosA = qBound(-1.0, cosA, 1.0);
        m_measuredAngle = qRadiansToDegrees(qAcos(cosA));
        emit angleMeasured(m_measuredAngle);
        m_scene->update();
        break;
    }
    default: break;
    }
}

void ProtractorTool::onMouseRelease(const QPointF&, Qt::MouseButton)
{
    m_mode = Idle;
}

void ProtractorTool::onPaintOverlay(QPainter* painter, const QRectF&)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::TextAntialiasing);
    drawProtractor(painter);
    painter->restore();
}

void ProtractorTool::drawProtractor(QPainter* painter)
{
    qreal r = m_radius;
    QPointF c = m_center;

    painter->save();
    painter->translate(c);
    painter->rotate(-m_baseDeg);  // 旋转坐标系

    // ── 1. 半圆金属渐变主体 ──────────────────────────────────
    QPainterPath arcPath;
    arcPath.moveTo(-r, 0);
    arcPath.arcTo(QRectF(-r, -r, r*2, r*2), 180, -180);
    arcPath.lineTo(r, 0);
    arcPath.lineTo(-r, 0);

    QLinearGradient metalGrad(0, -r, 0, 0);
    metalGrad.setColorAt(0.00, QColor(235, 237, 242, 230));
    metalGrad.setColorAt(0.20, QColor(250, 252, 255, 225));
    metalGrad.setColorAt(0.45, QColor(212, 218, 228, 218));
    metalGrad.setColorAt(0.70, QColor(225, 230, 240, 215));
    metalGrad.setColorAt(1.00, QColor(205, 210, 222, 218));

    painter->setPen(Qt::NoPen);
    painter->setBrush(metalGrad);
    painter->drawPath(arcPath);

    // ── 2. 内弧（小半圆孔）──────────────────────────────────
    qreal rIn = r * 0.20;
    QPainterPath holeArc;
    holeArc.moveTo(-rIn, 0);
    holeArc.arcTo(QRectF(-rIn, -rIn, rIn*2, rIn*2), 180, -180);
    holeArc.lineTo(rIn, 0);
    holeArc.lineTo(-rIn, 0);
    painter->setBrush(QColor(240, 245, 255, 180));
    painter->setPen(QPen(QColor(150, 158, 175, 180), 1.0));
    painter->drawPath(holeArc);

    // ── 3. 外弧高光 ──────────────────────────────────────────
    painter->setPen(QPen(QColor(255, 255, 255, 160), 1.5));
    painter->setBrush(Qt::NoBrush);
    painter->drawArc(QRectF(-r+1, -r+1, (r-1)*2, (r-1)*2), 0, 180 * 16);

    // ── 4. 外边框 ────────────────────────────────────────────
    painter->setPen(QPen(QColor(140, 148, 168, 210), 1.2));
    painter->setBrush(Qt::NoBrush);
    painter->drawPath(arcPath);

    // ── 5. 刻度线 ────────────────────────────────────────────
    for (int deg = 0; deg <= 180; ++deg) {
        bool major  = (deg % 10 == 0);
        bool medium = (deg % 5  == 0);

        qreal tickLen = major ? 16.0 : (medium ? 10.0 : 6.0);
        qreal tPen    = major ? 1.2  : (medium ? 0.9  : 0.6);

        // 量角器 0° 在右，180° 在左（标准方向）
        qreal angRad = qDegreesToRadians((qreal)deg);
        qreal cosA = qCos(M_PI - angRad);
        qreal sinA = qSin(M_PI - angRad);

        QPointF outer(r * cosA, -r * sinA);
        QPointF inner((r - tickLen) * cosA, -(r - tickLen) * sinA);

        painter->setPen(QPen(QColor(45, 50, 65), tPen));
        painter->drawLine(outer, inner);

        // 内侧小刻度（双面）
        QPointF outerIn((r * 0.22) * cosA, -(r * 0.22) * sinA);
        QPointF innerIn((r * 0.22 + tickLen * 0.55) * cosA,
                        -(r * 0.22 + tickLen * 0.55) * sinA);
        painter->setPen(QPen(QColor(45, 50, 65), tPen * 0.7));
        painter->drawLine(outerIn, innerIn);
    }

    // ── 6. 刻度数字 ──────────────────────────────────────────
    QFont numFont; numFont.setFamily("Arial"); numFont.setPointSize(7);
    painter->setFont(numFont);
    painter->setPen(QPen(QColor(30, 35, 55), 1));

    for (int deg = 0; deg <= 180; deg += 10) {
        qreal angRad = qDegreesToRadians((qreal)deg);
        qreal cosA = qCos(M_PI - angRad);
        qreal sinA = qSin(M_PI - angRad);

        qreal nr = r - 28;
        QPointF textPt(nr * cosA, -nr * sinA);

        painter->save();
        painter->translate(textPt);
        // 保持文字水平（逆转旋转）
        QString label = QString::number(deg);
        QFontMetrics fm(numFont);
        qreal tw = fm.horizontalAdvance(label);
        painter->drawText(QPointF(-tw / 2, 5), label);

        // 外圈对应的补角（量角器双向读数）
        if (deg > 0 && deg < 180) {
            qreal nr2 = r - 13;
            painter->restore();
            painter->save();
            QPointF textPt2(nr2 * cosA, -nr2 * sinA);
            painter->translate(textPt2);
            QString label2 = QString::number(180 - deg);
            qreal tw2 = fm.horizontalAdvance(label2);
            painter->drawText(QPointF(-tw2 / 2, 5), label2);
        }
        painter->restore();
    }

    // ── 7. 底边端点拉伸手柄 ──────────────────────────────────
    auto drawEndHandle = [&](qreal x) {
        QRadialGradient rg(x - 3, -3, 8);
        rg.setColorAt(0, QColor(230, 235, 245));
        rg.setColorAt(1, QColor(160, 168, 185));
        painter->setPen(QPen(QColor(110, 118, 135), 1.2));
        painter->setBrush(rg);
        painter->drawEllipse(QPointF(x, 0), 8, 8);
    };
    drawEndHandle(-r);
    drawEndHandle( r);

    // ── 8. 中心点 ────────────────────────────────────────────
    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(60, 60, 80));
    painter->drawEllipse(QPointF(0, 0), 4, 4);
    painter->setBrush(QColor(255, 255, 255, 180));
    painter->drawEllipse(QPointF(-1.5, -1.5), 2, 2);

    painter->restore();  // 恢复到场景坐标

    // ── 9. 测量线 ────────────────────────────────────────────
    // 基准线（从圆心延伸到底边方向 = baseDeg）
    QPointF baseDir(qCos(qDegreesToRadians(m_baseDeg)),
                    -qSin(qDegreesToRadians(m_baseDeg)));
    painter->setPen(QPen(QColor(200, 60, 60), 2.0));
    painter->drawLine(c, c + baseDir * r * 1.05);

    // 测量线
    painter->setPen(QPen(QColor(50, 50, 200), 2.0, Qt::DashLine));
    painter->drawLine(c, m_measLine);

    // 测量线末端手柄
    QRadialGradient measGrad(m_measLine - QPointF(4, 4), 10);
    measGrad.setColorAt(0, QColor(100, 150, 255));
    measGrad.setColorAt(1, QColor(50, 80, 200));
    painter->setPen(QPen(QColor(30, 50, 180), 1.5));
    painter->setBrush(measGrad);
    painter->drawEllipse(m_measLine, 8, 8);

    // ── 10. 角度弧线 + 数值 ──────────────────────────────────
    if (m_measuredAngle > 0.5) {
        // 计算角度弧线
        qreal refAngle  = m_baseDeg;
        QPointF measVec = m_measLine - c;
        qreal measAngleDeg = qRadiansToDegrees(qAtan2(-measVec.y(), measVec.x()));

        qreal startA = refAngle;
        qreal spanA  = measAngleDeg - startA;
        // 规范化
        while (spanA < 0)   spanA += 360;
        while (spanA > 360) spanA -= 360;
        if (spanA > 180) { startA = measAngleDeg; spanA = 360 - spanA; }

        qreal arcR = r * 0.28;
        painter->setPen(QPen(QColor(200, 100, 20), 2.0));
        painter->setBrush(QColor(255, 180, 50, 60));
        painter->drawArc(QRectF(c - QPointF(arcR, arcR), QSizeF(arcR*2, arcR*2)),
                         static_cast<int>(startA * 16),
                         static_cast<int>(spanA * 16));

        // 角度文字
        QString aText = QString("%1°").arg(m_measuredAngle, 0, 'f', 1);
        QFont aFont; aFont.setFamily("Arial"); aFont.setPointSize(12); aFont.setBold(true);
        painter->setFont(aFont);
        QFontMetrics fm(aFont);
        QPointF midAng = c + QPointF(qCos(qDegreesToRadians(startA + spanA / 2)),
                                     -qSin(qDegreesToRadians(startA + spanA / 2))) * (arcR + 20);
        // 背景
        QRectF textRect(midAng - QPointF(30, 12), QSizeF(60, 24));
        painter->setBrush(QColor(255, 255, 255, 200));
        painter->setPen(Qt::NoPen);
        painter->drawRoundedRect(textRect, 4, 4);
        painter->setPen(QColor(160, 60, 10));
        painter->drawText(textRect, Qt::AlignCenter, aText);
    }

    // ── 11. 操作提示 ─────────────────────────────────────────
    {
        QString hint;
        switch (m_mode) {
        case Moving:    hint = "移动中"; break;
        case Rotating:  hint = QString("基准角: %1°").arg(int(m_baseDeg) % 360); break;
        case Scaling:   hint = QString("半径: %1 cm").arg(r / PROT_PX_PER_CM, 0, 'f', 1); break;
        case Measuring: hint = QString("测量角: %1°").arg(m_measuredAngle, 0, 'f', 1); break;
        default:
            hint = "蓝色线=测量 | 拖动外弧=旋转 | 拖端点=缩放 | 拖中心=移动";
            break;
        }
        QFont hf; hf.setPointSize(8);
        painter->setFont(hf);
        painter->setPen(QColor(80, 80, 160, 200));
        painter->drawText(c + QPointF(-r, r + 18), hint);
    }
}
