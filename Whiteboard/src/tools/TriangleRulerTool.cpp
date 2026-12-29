#include "TriangleRulerTool.h"
#include "core/WhiteboardScene.h"
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QFont>
#include <QFontMetrics>
#include <QtMath>

static constexpr qreal TRI_PX_PER_CM = 40.0;  // 像素/厘米

TriangleRulerTool::TriangleRulerTool(WhiteboardScene* scene, QObject* parent)
    : DrawingTool(scene, parent)
    , m_legA(20.0)   // 20cm
    , m_legB(14.0)   // 14cm (约 20 * cos60 = 10 or 20/sqrt(2) ≈14)
    , m_angleDeg(0.0)
    , m_dragMode(None)
{
}

void TriangleRulerTool::activate()
{
    QPointF c = m_scene->sceneRect().center();
    m_origin   = c + QPointF(-m_legA * TRI_PX_PER_CM / 2,
                               m_legB * TRI_PX_PER_CM / 2);
    m_angleDeg = 0.0;
    m_dragMode = None;
    rebuildVertices();
    m_scene->update();
}

void TriangleRulerTool::deactivate()
{
    m_dragMode = None;
}

bool TriangleRulerTool::hitTestSelect(const QPointF& pos) const
{
    return pointInTriangle(pos);
}

void TriangleRulerTool::moveBy(const QPointF& delta)
{
    m_origin += delta;
    rebuildVertices();
    m_scene->update();
}

QRectF TriangleRulerTool::selectBoundingRect() const
{
    QPolygonF poly;
    poly << m_v[0] << m_v[1] << m_v[2];
    return poly.boundingRect().adjusted(-6, -6, 6, 6);
}

// 由 m_origin, m_angleDeg, m_legA, m_legB 重建三顶点（场景坐标）
void TriangleRulerTool::rebuildVertices()
{
    // 本地坐标（以 v0 直角顶点为原点）:
    //   v0 = (0, 0)
    //   v1 = (legA * px, 0)      长直角边沿 X 轴
    //   v2 = (0, -legB * px)     短直角边沿 -Y 轴
    qreal pxA = m_legA * TRI_PX_PER_CM;
    qreal pxB = m_legB * TRI_PX_PER_CM;

    QPointF local[3] = {
        QPointF(0,    0),
        QPointF(pxA,  0),
        QPointF(0,   -pxB)
    };

    // 旋转变换
    qreal rad = qDegreesToRadians(m_angleDeg);
    qreal cosA = qCos(rad), sinA = qSin(rad);
    for (int i = 0; i < 3; ++i) {
        qreal lx = local[i].x(), ly = local[i].y();
        m_v[i] = m_origin + QPointF(lx * cosA - ly * sinA,
                                     lx * sinA + ly * cosA);
    }
}

bool TriangleRulerTool::pointInTriangle(const QPointF& p) const
{
    // 向量叉积法判断点在三角形内
    auto cross = [](const QPointF& o, const QPointF& a, const QPointF& b) -> qreal {
        return (a.x()-o.x())*(b.y()-o.y()) - (a.y()-o.y())*(b.x()-o.x());
    };
    qreal d0 = cross(m_v[0], m_v[1], p);
    qreal d1 = cross(m_v[1], m_v[2], p);
    qreal d2 = cross(m_v[2], m_v[0], p);
    bool hasNeg = (d0 < 0) || (d1 < 0) || (d2 < 0);
    bool hasPos = (d0 > 0) || (d1 > 0) || (d2 > 0);
    return !(hasNeg && hasPos);
}

int TriangleRulerTool::hitTestVertex(const QPointF& p) const
{
    for (int i = 0; i < 3; ++i) {
        if (QLineF(p, m_v[i]).length() < 16.0) return i;
    }
    return -1;
}

bool TriangleRulerTool::hitTestEdge(const QPointF& p) const
{
    // 检测是否在三角形边附近（用于旋转）
    auto ptSegDist = [](const QPointF& p, const QPointF& a, const QPointF& b) -> qreal {
        QLineF seg(a, b);
        qreal len = seg.length();
        if (len < 1) return QLineF(p, a).length();
        QPointF d = (b - a) / len;
        qreal t = QPointF::dotProduct(p - a, d);
        t = qBound(0.0, t, len);
        return QLineF(p, a + d * t).length();
    };
    qreal d0 = ptSegDist(p, m_v[0], m_v[1]);
    qreal d1 = ptSegDist(p, m_v[1], m_v[2]);
    qreal d2 = ptSegDist(p, m_v[2], m_v[0]);
    return qMin(d0, qMin(d1, d2)) < 18.0;
}

void TriangleRulerTool::onMousePress(const QPointF& pos, Qt::MouseButton btn)
{
    if (btn == Qt::RightButton) {
        activate();
        return;
    }
    if (btn != Qt::LeftButton) return;

    m_dragStart     = pos;
    m_originAtPress = m_origin;
    m_angleAtPress  = m_angleDeg;
    m_legAAtPress   = m_legA;
    m_legBAtPress   = m_legB;

    int vIdx = hitTestVertex(pos);
    if (vIdx == 1) {
        m_dragMode = ScalingA;   // 拖动 v1 → 改变 legA
    } else if (vIdx == 2) {
        m_dragMode = ScalingB;   // 拖动 v2 → 改变 legB
    } else if (pointInTriangle(pos)) {
        m_dragMode = Moving;
    } else if (hitTestEdge(pos)) {
        m_dragMode = Rotating;
    } else {
        m_dragMode = None;
    }
}

void TriangleRulerTool::onMouseMove(const QPointF& pos)
{
    switch (m_dragMode) {
    case Moving: {
        QPointF delta = pos - m_dragStart;
        m_origin = m_originAtPress + delta;
        rebuildVertices();
        m_scene->update();
        break;
    }
    case ScalingA: {
        // 鼠标位置相对于 v0（直角顶点）在旋转后坐标系中的 X 分量
        QPointF delta = pos - m_v[0];
        qreal rad = qDegreesToRadians(m_angleDeg);
        qreal cosA = qCos(rad), sinA = qSin(rad);
        // 投影到旋转后的 X 轴
        qreal localX =  delta.x() * cosA + delta.y() * sinA;
        qreal newLegA = qBound(5.0, localX / TRI_PX_PER_CM, 50.0);
        m_legA = newLegA;
        rebuildVertices();
        m_scene->update();
        break;
    }
    case ScalingB: {
        QPointF delta = pos - m_v[0];
        qreal rad = qDegreesToRadians(m_angleDeg);
        qreal cosA = qCos(rad), sinA = qSin(rad);
        // 投影到旋转后的 -Y 轴（v2 在 -Y 方向）
        qreal localY = -(delta.x() * (-sinA) + delta.y() * cosA);
        qreal newLegB = qBound(4.0, localY / TRI_PX_PER_CM, 40.0);
        m_legB = newLegB;
        rebuildVertices();
        m_scene->update();
        break;
    }
    case Rotating: {
        // 以三角形重心为旋转中心
        QPointF centroid = (m_v[0] + m_v[1] + m_v[2]) / 3.0;
        qreal angleCurrent = QLineF(centroid, pos).angle();
        qreal angleStart   = QLineF(centroid, m_dragStart).angle();
        qreal delta        = angleStart - angleCurrent;  // Qt 角度 = 逆时针为正
        m_angleDeg = m_angleAtPress + delta;
        // 同时保持重心不变，重新计算 origin
        QPointF localOrigin(0, 0);
        QPointF localCentroid(
            (m_legA * TRI_PX_PER_CM) / 3.0,
            -(m_legB * TRI_PX_PER_CM) / 3.0);
        qreal rad  = qDegreesToRadians(m_angleDeg);
        qreal cosA = qCos(rad), sinA = qSin(rad);
        QPointF rotCentroid = QPointF(
            localCentroid.x() * cosA - localCentroid.y() * sinA,
            localCentroid.x() * sinA + localCentroid.y() * cosA);
        m_origin = centroid - rotCentroid;
        rebuildVertices();
        m_scene->update();
        break;
    }
    default: break;
    }
}

void TriangleRulerTool::onMouseRelease(const QPointF&, Qt::MouseButton)
{
    m_dragMode = None;
}

void TriangleRulerTool::onPaintOverlay(QPainter* painter, const QRectF&)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::TextAntialiasing);
    drawTriangleRuler(painter);
    painter->restore();
}

void TriangleRulerTool::drawTriangleRuler(QPainter* painter)
{
    // ── 三角形路径 ──────────────────────────────────────────
    QPainterPath triPath;
    triPath.moveTo(m_v[0]);
    triPath.lineTo(m_v[1]);
    triPath.lineTo(m_v[2]);
    triPath.closeSubpath();

    // ── 金属渐变填充 ────────────────────────────────────────
    QLinearGradient metalGrad(m_v[0], m_v[2]);
    metalGrad.setColorAt(0.00, QColor(235, 238, 242, 230));
    metalGrad.setColorAt(0.20, QColor(250, 252, 255, 220));
    metalGrad.setColorAt(0.45, QColor(210, 215, 225, 215));
    metalGrad.setColorAt(0.70, QColor(228, 232, 240, 215));
    metalGrad.setColorAt(1.00, QColor(200, 205, 218, 220));

    painter->setPen(Qt::NoPen);
    painter->setBrush(metalGrad);
    painter->drawPath(triPath);

    // ── 内部镂空三角形（展示真实三角板透明区域）────────────
    // 缩小版三角形（边距约 12px）
    auto shrinkPt = [&](const QPointF& v, const QPointF& centroid, qreal margin) -> QPointF {
        QPointF dir = centroid - v;
        qreal len = QLineF(v, centroid).length();
        if (len < 1) return v;
        return v + dir / len * margin;
    };
    QPointF centroid = (m_v[0] + m_v[1] + m_v[2]) / 3.0;
    QPointF inner[3];
    for (int i = 0; i < 3; ++i) {
        inner[i] = shrinkPt(m_v[i], centroid, 22.0);
    }
    QPainterPath innerPath;
    innerPath.moveTo(inner[0]);
    innerPath.lineTo(inner[1]);
    innerPath.lineTo(inner[2]);
    innerPath.closeSubpath();

    // 镂空（半透明白色 = 玻璃效果）
    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(255, 255, 255, 60));
    painter->drawPath(innerPath);

    // ── 外边框（金属暗边）──────────────────────────────────
    painter->setPen(QPen(QColor(140, 148, 165, 220), 1.5));
    painter->setBrush(Qt::NoBrush);
    painter->drawPath(triPath);

    // ── 高光边（上/左边缘）─────────────────────────────────
    painter->setPen(QPen(QColor(255, 255, 255, 160), 1.0));
    painter->drawLine(m_v[0], m_v[2]);  // 直角两边高光

    // ── 刻度线（沿长直角边 v0→v1）──────────────────────────
    {
        QLineF edge0(m_v[0], m_v[1]);
        qreal edgeLen = edge0.length();
        int   totalCm = int(edgeLen / TRI_PX_PER_CM);

        painter->setPen(QPen(QColor(50, 55, 70), 1.0));
        QPointF edgeDir = (m_v[1] - m_v[0]) / edgeLen;
        // 向内垂直方向（三角形内部）
        QPointF inward = (centroid - m_v[0]);
        qreal inLen = QLineF({0,0}, inward).length();
        QPointF inDir = inLen > 0 ? inward / inLen : QPointF(0, 1);

        for (int mm = 0; mm <= totalCm * 10; ++mm) {
            qreal x = mm * TRI_PX_PER_CM / 10.0;
            if (x > edgeLen) break;

            bool isCm   = (mm % 10 == 0);
            bool isHalf = (mm %  5 == 0);

            qreal tickLen = isCm ? 10.0 : (isHalf ? 7.0 : 4.0);
            qreal tPen    = isCm ? 1.1  : 0.7;

            QPointF p0 = m_v[0] + edgeDir * x;
            QPointF p1 = p0 + inDir * tickLen;

            painter->setPen(QPen(QColor(50, 55, 70), tPen));
            painter->drawLine(p0, p1);
        }

        // cm 数字
        QFont numFont; numFont.setFamily("Arial"); numFont.setPointSize(7);
        painter->setFont(numFont);
        for (int cm = 0; cm <= totalCm; ++cm) {
            qreal x = cm * TRI_PX_PER_CM;
            if (x > edgeLen + 1) break;
            QPointF p0 = m_v[0] + edgeDir * x;
            QPointF numPos = p0 + inDir * 14.0;
            QFontMetrics fm(numFont);
            qreal tw = fm.horizontalAdvance(QString::number(cm));
            painter->setPen(QPen(QColor(40, 45, 60), 1));
            painter->drawText(numPos - QPointF(tw / 2, 0), QString::number(cm));
        }
    }

    // ── 刻度线（沿短直角边 v0→v2）──────────────────────────
    {
        QLineF edge2(m_v[0], m_v[2]);
        qreal edgeLen = edge2.length();
        int   totalCm = int(edgeLen / TRI_PX_PER_CM);

        QPointF edgeDir = (m_v[2] - m_v[0]) / edgeLen;
        QPointF inward  = (centroid - m_v[0]);
        qreal inLen = QLineF({0,0}, inward).length();
        QPointF inDir = inLen > 0 ? inward / inLen : QPointF(1, 0);

        for (int mm = 0; mm <= totalCm * 10; ++mm) {
            qreal x = mm * TRI_PX_PER_CM / 10.0;
            if (x > edgeLen) break;

            bool isCm   = (mm % 10 == 0);
            bool isHalf = (mm %  5 == 0);
            qreal tickLen = isCm ? 10.0 : (isHalf ? 7.0 : 4.0);

            QPointF p0 = m_v[0] + edgeDir * x;
            QPointF p1 = p0 + inDir * tickLen;
            painter->setPen(QPen(QColor(50, 55, 70), isCm ? 1.1 : 0.7));
            painter->drawLine(p0, p1);
        }

        // cm 数字（沿短边）
        QFont numFont; numFont.setFamily("Arial"); numFont.setPointSize(7);
        painter->setFont(numFont);
        for (int cm = 0; cm <= totalCm; ++cm) {
            qreal x = cm * TRI_PX_PER_CM;
            if (x > edgeLen + 1) break;
            QPointF p0 = m_v[0] + edgeDir * x + inDir * 14.0;
            painter->setPen(QPen(QColor(40, 45, 60), 1));
            painter->drawText(p0, QString::number(cm));
        }
    }

    // ── 角度标注 ────────────────────────────────────────────
    {
        QFont aFont; aFont.setFamily("Arial"); aFont.setPointSize(8); aFont.setBold(true);
        painter->setFont(aFont);
        painter->setPen(QPen(QColor(40, 50, 120), 1));

        // v0 = 90°
        QPointF p0 = m_v[0] + (centroid - m_v[0]) * 0.15;
        painter->drawText(p0 + QPointF(-8, 4), "90°");

        // v1 的角度（长边对角，约30°或45°）
        qreal angleV1 = qRadiansToDegrees(qAtan2(
            (m_v[2].y() - m_v[1].y()), (m_v[2].x() - m_v[1].x())) -
            qAtan2((m_v[0].y() - m_v[1].y()), (m_v[0].x() - m_v[1].x())));
        angleV1 = qAbs(angleV1);
        while (angleV1 > 180) angleV1 -= 180;
        QPointF p1 = m_v[1] + (centroid - m_v[1]) * 0.2;
        painter->drawText(p1 + QPointF(-14, 4), QString("%1°").arg(int(qRound(angleV1))));

        // v2 的角度
        qreal angleV2 = 90.0 - angleV1;
        QPointF p2 = m_v[2] + (centroid - m_v[2]) * 0.2;
        painter->drawText(p2 + QPointF(-8, 12), QString("%1°").arg(int(qRound(angleV2))));
    }

    // ── 顶点拉伸手柄 ────────────────────────────────────────
    // v1 (长边端) 和 v2 (短边端) 有拉伸手柄
    auto drawVertexHandle = [&](const QPointF& v, bool highlight) {
        QRadialGradient rg(v - QPointF(3, 3), 8);
        rg.setColorAt(0, highlight ? QColor(120, 180, 255) : QColor(220, 225, 235));
        rg.setColorAt(1, highlight ? QColor(50, 100, 200)  : QColor(160, 168, 185));
        painter->setPen(QPen(QColor(100, 108, 125), 1.2));
        painter->setBrush(rg);
        painter->drawEllipse(v, 7, 7);
    };

    drawVertexHandle(m_v[1], m_dragMode == ScalingA);
    drawVertexHandle(m_v[2], m_dragMode == ScalingB);

    // ── 操作提示 ────────────────────────────────────────────
    {
        QString hint;
        switch (m_dragMode) {
        case Moving:   hint = "移动中"; break;
        case ScalingA: hint = QString("长边: %1 cm").arg(m_legA, 0, 'f', 1); break;
        case ScalingB: hint = QString("短边: %1 cm").arg(m_legB, 0, 'f', 1); break;
        case Rotating: hint = QString("旋转: %1°").arg(int(m_angleDeg) % 360); break;
        default:
            hint = "拖动顶点拉伸 | 拖动边缘旋转 | 拖动内部移动";
            break;
        }
        if (!hint.isEmpty()) {
            QPointF hintPos = centroid + QPointF(20, 20);
            QFont hf; hf.setPointSize(8);
            painter->setFont(hf);
            painter->setPen(QColor(80, 80, 160, 200));
            painter->drawText(hintPos, hint);
        }
    }
}
