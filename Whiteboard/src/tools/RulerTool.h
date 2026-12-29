#pragma once
#include "DrawingTool.h"
#include <QLineF>

// ============================================================
// 直尺工具（金属质感版）
// - 拖动尺子本体：移动
// - 拖动端点小圆：拉伸（改变长度）
// - 拖动边缘区域：旋转
// - 在尺子外绘制：贴尺画直线（显示 cm 长度）
// - 右键：重置到屏幕中心
// ============================================================
class RulerTool : public DrawingTool
{
    Q_OBJECT
public:
    explicit RulerTool(WhiteboardScene* scene, QObject* parent = nullptr);

    QString name() const override { return "直尺"; }
    bool isOverlayTool() const override { return true; }
    void activate() override;
    void deactivate() override;

    void onMousePress(const QPointF& pos, Qt::MouseButton btn) override;
    void onMouseMove(const QPointF& pos) override;
    void onMouseRelease(const QPointF& pos, Qt::MouseButton btn) override;
    void onPaintOverlay(QPainter* painter, const QRectF& rect) override;

    QCursor cursor() const override { return Qt::CrossCursor; }

    // 选择工具接口
    bool hitTestSelect(const QPointF& pos) const override;
    void moveBy(const QPointF& delta) override;
    QRectF selectBoundingRect() const override;

    void setAngleSnap(bool snap) { m_angleSnap = snap; }
    void setSnapDegree(qreal deg) { m_snapDegree = deg; }

private:
    enum HitTest {
        HitNone,
        HitBody,
        HitStart,
        HitEnd,
        HitEdge
    };
    HitTest hitTest(const QPointF& pos) const;
    void drawRuler(QPainter* painter);

    enum Mode { Idle, MoveRuler, StretchRuler, RotateRuler, DrawLine } m_mode = Idle;

    bool    m_angleSnap;
    qreal   m_snapDegree;
    QPointF m_rulerStart;
    QPointF m_rulerEnd;
    qreal   m_rulerAngle = 0.0;
    qreal   m_rulerLength;
    HitTest m_hitTest = HitNone;

    QPointF m_dragOffset;     // 移动模式：鼠标相对于起点的偏移
    QPointF m_stretchFixed;   // 拉伸模式：固定不动的端点

    QPointF m_drawStart;
    QPointF m_snappedEnd;
    qreal   m_snappedAngle;
    qreal   m_snappedLength;

    QLineF  m_originalLine;
    qreal   m_rotateStartAngle;
};
