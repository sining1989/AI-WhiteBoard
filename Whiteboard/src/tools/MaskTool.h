#pragma once
#include "DrawingTool.h"
#include <QPointF>
#include <QRectF>
#include "../core/WhiteboardScene.h"

// ============================================================
// 遮罩（聚焦）工具
// 遮罩模式：绘制矩形区域（聚焦区），其余区域变暗
// 双击清除遮罩
// ============================================================
class MaskTool : public DrawingTool
{
    Q_OBJECT
public:
    explicit MaskTool(WhiteboardScene* scene, QObject* parent = nullptr);

    QString name() const override { return "遮罩"; }
    void activate() override;
    void deactivate() override;

    void onMousePress(const QPointF& pos, Qt::MouseButton btn) override;
    void onMouseMove(const QPointF& pos) override;
    void onMouseRelease(const QPointF& pos, Qt::MouseButton btn) override;
    void onPaintOverlay(QPainter* painter, const QRectF& rect) override;

    QCursor cursor() const override { return Qt::CrossCursor; }

    void clearMask() { m_maskRect = QRectF(); m_scene->update(); }

    void setDimOpacity(qreal opacity) { m_dimOpacity = opacity; }

signals:
    void maskRectChanged(const QRectF& rect);

private:
    QRectF  m_maskRect;       // 聚焦区域
    bool    m_drawing;
    QPointF m_startPos;
    qreal   m_dimOpacity;
};
