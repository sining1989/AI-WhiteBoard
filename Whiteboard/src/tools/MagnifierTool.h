#pragma once
#include "DrawingTool.h"
#include <QPointF>
#include "../core/WhiteboardScene.h"

// ============================================================
// 放大镜工具
// 在鼠标位置显示一个放大圆，实时放大显示下方内容
// ============================================================
class MagnifierTool : public DrawingTool
{
    Q_OBJECT
public:
    explicit MagnifierTool(WhiteboardScene* scene, QObject* parent = nullptr);

    QString name() const override { return "放大镜"; }
    void activate() override;
    void deactivate() override;

    void onMousePress(const QPointF& pos, Qt::MouseButton btn) override;
    void onMouseMove(const QPointF& pos) override;
    void onMouseRelease(const QPointF& pos, Qt::MouseButton btn) override;
    void onPaintOverlay(QPainter* painter, const QRectF& rect) override;

    QCursor cursor() const override { return Qt::BlankCursor; }

    void setZoomFactor(qreal factor) { m_zoomFactor = factor; }
    qreal zoomFactor() const { return m_zoomFactor; }

    void setLensRadius(int radius) { m_lensRadius = radius; }
    int lensRadius() const { return m_lensRadius; }

signals:
    void zoomChanged(qreal factor);

private:
    QPointF m_lensCenter;
    qreal   m_zoomFactor;
    int     m_lensRadius;
    bool    m_active;
};
