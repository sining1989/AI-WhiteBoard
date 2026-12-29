#pragma once
#include "DrawingTool.h"
#include <QPointF>
#include <QTransform>
#include "../core/WhiteboardScene.h"

// ============================================================
// 三角尺工具（金属质感版）
// - 显示30-60-90三角尺（或45-45-90）
// - 拖动内部：移动
// - 拖动边缘顶角：拉伸缩放
// - 拖动外缘（非顶点）：旋转
// - 右键：重置
// ============================================================
class TriangleRulerTool : public DrawingTool
{
    Q_OBJECT
public:
    explicit TriangleRulerTool(WhiteboardScene* scene, QObject* parent = nullptr);

    QString name() const override { return "三角尺"; }
    bool isOverlayTool() const override { return true; }
    void activate() override;
    void deactivate() override;

    void onMousePress(const QPointF& pos, Qt::MouseButton btn) override;
    void onMouseMove(const QPointF& pos) override;
    void onMouseRelease(const QPointF& pos, Qt::MouseButton btn) override;
    void onPaintOverlay(QPainter* painter, const QRectF& rect) override;

    QCursor cursor() const override { return Qt::SizeAllCursor; }

    // 选择工具接口
    bool hitTestSelect(const QPointF& pos) const override;
    void moveBy(const QPointF& delta) override;
    QRectF selectBoundingRect() const override;

signals:
    void lengthMeasured(qreal length);

private:
    // 三角形3个顶点（场景坐标）
    // v0=直角顶点, v1=长直角边端, v2=短直角边端
    // 使用原点坐标系 + 变换矩阵表达（方便旋转/缩放）
    void rebuildVertices();
    void drawTriangleRuler(QPainter* painter);
    bool pointInTriangle(const QPointF& p) const;
    int  hitTestVertex(const QPointF& p) const;   // -1=未命中, 0/1/2=顶点
    bool hitTestEdge(const QPointF& p) const;     // 命中边缘（旋转）

    // 三角尺原始尺寸（cm），用 PIXELS_PER_CM 换算
    qreal m_legA;   // 长直角边 (cm)
    qreal m_legB;   // 短直角边 (cm)

    // 变换：位置 + 旋转角度 + 缩放
    QPointF m_origin;       // 直角顶点的场景坐标
    qreal   m_angleDeg;     // 旋转角度

    // 当前三顶点（场景坐标，由 rebuildVertices() 更新）
    QPointF m_v[3];

    // 交互状态
    enum DragMode { None, Moving, ScalingA, ScalingB, Rotating } m_dragMode = None;
    QPointF m_dragStart;      // 鼠标按下时场景坐标
    QPointF m_originAtPress;  // 按下时 origin
    qreal   m_angleAtPress;   // 按下时角度
    qreal   m_legAAtPress;
    qreal   m_legBAtPress;
};
