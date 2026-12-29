#pragma once
#include "DrawingTool.h"
#include <QPointF>

// ============================================================
// 量角器工具（金属质感版）
// - 拖动底边中点：移动整体
// - 拖动量角器外弧：旋转量角器朝向
// - 拖动底边端点：缩放大小
// - 在量角器上测量角度：拖动测量线
// - 右键：重置
// ============================================================
class ProtractorTool : public DrawingTool
{
    Q_OBJECT
public:
    explicit ProtractorTool(WhiteboardScene* scene, QObject* parent = nullptr);

    QString name() const override { return "量角器"; }
    bool isOverlayTool() const override { return true; }
    void activate() override;
    void deactivate() override;

    void onMousePress(const QPointF& pos, Qt::MouseButton btn) override;
    void onMouseMove(const QPointF& pos) override;
    void onMouseRelease(const QPointF& pos, Qt::MouseButton btn) override;
    void onPaintOverlay(QPainter* painter, const QRectF& rect) override;

    QCursor cursor() const override { return Qt::SizeAllCursor; }
    qreal measuredAngle() const { return m_measuredAngle; }

    // 选择工具接口
    bool hitTestSelect(const QPointF& pos) const override;
    void moveBy(const QPointF& delta) override;
    QRectF selectBoundingRect() const override;

signals:
    void angleMeasured(qreal degrees);

private:
    void drawProtractor(QPainter* painter);

    // 量角器参数
    QPointF m_center;       // 圆心（即底边中点的上方）
    qreal   m_radius;       // 半径（px）
    qreal   m_baseDeg;      // 量角器整体旋转角度（底边方向，0=水平）

    // 测量线
    QPointF m_measLine;     // 测量线的末端（场景坐标）
    qreal   m_measuredAngle;

    // 交互模式
    enum Mode {
        Idle,
        Moving,         // 移动量角器
        Rotating,       // 旋转量角器整体朝向
        Scaling,        // 缩放（拖动底边端点）
        Measuring       // 拖动测量线
    } m_mode = Idle;

    QPointF m_dragStart;
    QPointF m_centerAtPress;
    qreal   m_baseAtPress;
    qreal   m_radiusAtPress;

    // 判断点是否在量角器内
    bool hitCenter(const QPointF& p) const;
    bool hitArc(const QPointF& p) const;
    bool hitBase(const QPointF& p, bool* leftEnd = nullptr) const;
    bool hitMeasureLine(const QPointF& p) const;
};
