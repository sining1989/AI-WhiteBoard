#pragma once
#include "DrawingTool.h"
#include <QList>
#include <QPointF>

// ============================================================
// 毛笔工具
// 手写字转毛笔字效果：速度感应笔宽、墨迹晕染、连笔优化
// ============================================================
class BrushTool : public DrawingTool
{
    Q_OBJECT
public:
    explicit BrushTool(WhiteboardScene* scene, QObject* parent = nullptr);

    QString name() const override { return "毛笔"; }
    void activate() override;
    void deactivate() override;

    void onMousePress(const QPointF& pos, Qt::MouseButton btn) override;
    void onMouseMove(const QPointF& pos) override;
    void onMouseRelease(const QPointF& pos, Qt::MouseButton btn) override;
    void onPaintOverlay(QPainter* painter, const QRectF& rect) override;

    // 毛笔参数
    void setInkColor(const QColor& c) { m_inkColor = c; }
    void setBaseWidth(qreal w) { m_baseWidth = w; }
    void setInkWetness(qreal wet) { m_inkWetness = qBound(0.0, wet, 1.0); }

private:
    struct BrushPoint {
        QPointF pos;
        qreal   width;      // 该点的笔宽
        qreal   pressure;   // 压力（0-1）
        qreal   opacity;    // 透明度
    };

    void buildBrushStroke();
    QColor inkColorAt(qreal t) const; // 沿笔画的墨色变化

    QColor      m_inkColor;
    qreal       m_baseWidth;
    qreal       m_inkWetness;   // 墨水湿度（影响晕染）

    bool        m_drawing;
    QList<BrushPoint> m_currentStroke;
    QPointF     m_lastPos;
    qreal       m_lastVelocity;

    // 已完成笔画（用于实时预览重绘）
    QList<QList<BrushPoint>> m_completedStrokes;
};
