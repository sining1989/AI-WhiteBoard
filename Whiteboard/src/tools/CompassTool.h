#pragma once
#include "DrawingTool.h"
#include <QPointF>

// ============================================================
// 圆规工具（金属质感版）
// - 显示真实圆规造型（头部 + 两脚 + 铰链）
// - 拖动圆规中心点（针脚）：放置圆心
// - 拖动笔脚端点：调整半径
// - 左键拖动绘制：松开提交圆形
// - 右键重置
// ============================================================
class CompassTool : public DrawingTool
{
    Q_OBJECT
public:
    explicit CompassTool(WhiteboardScene* scene, QObject* parent = nullptr);

    QString name() const override { return "圆规"; }
    bool isOverlayTool() const override { return true; }
    void activate() override;
    void deactivate() override;

    void onMousePress(const QPointF& pos, Qt::MouseButton btn) override;
    void onMouseMove(const QPointF& pos) override;
    void onMouseRelease(const QPointF& pos, Qt::MouseButton btn) override;
    void onPaintOverlay(QPainter* painter, const QRectF& rect) override;

    QCursor cursor() const override { return Qt::CrossCursor; }
    qreal currentRadius() const { return m_radius; }

    // 选择工具接口
    bool hitTestSelect(const QPointF& pos) const override;
    void moveBy(const QPointF& delta) override;
    QRectF selectBoundingRect() const override;

signals:
    void circleDrawn(const QPointF& center, qreal radius);

private:
    void drawCompass(QPainter* painter);
    void drawPreviewCircle(QPainter* painter);

    enum State {
        Idle,
        DraggingCenter,   // 拖动圆心（针脚）
        AdjustingRadius,  // 调整笔脚（改变半径）
        Drawing           // 绘制圆
    } m_state = Idle;

    // 圆规的两脚位置（场景坐标）
    QPointF m_needleTip;    // 针脚（圆心）
    QPointF m_penTip;       // 笔脚（决定半径）
    qreal   m_radius;       // 当前半径

    // 绘制状态
    bool    m_drawing;
    qreal   m_drawRadius;   // 绘制时的半径（提交圆时用）

    QPointF m_dragStart;
    QPointF m_needleAtPress;
    QPointF m_penAtPress;
};
