#include "MagnifierTool.h"
#include "core/WhiteboardScene.h"
#include "../core/WhiteboardView.h"
#include <QPainter>
#include <QFont>
#include <QtMath>
#include <QImage>
#include <QGraphicsView>

MagnifierTool::MagnifierTool(WhiteboardScene* scene, QObject* parent)
    : DrawingTool(scene, parent)
    , m_zoomFactor(2.5)
    , m_lensRadius(80)
    , m_active(false)
{
}

void MagnifierTool::activate()
{
    m_active = true;
    m_lensCenter = m_scene->sceneRect().center();
}

void MagnifierTool::deactivate()
{
    m_active = false;
}

void MagnifierTool::onMousePress(const QPointF& pos, Qt::MouseButton btn)
{
    if (btn == Qt::LeftButton) {
        m_lensCenter = pos;
        m_scene->update();
    }
}

void MagnifierTool::onMouseMove(const QPointF& pos)
{
    m_lensCenter = pos;
    m_scene->update();
}

void MagnifierTool::onMouseRelease(const QPointF&, Qt::MouseButton)
{
}

void MagnifierTool::onPaintOverlay(QPainter* painter, const QRectF&)
{
    if (!m_active) return;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);

    // ---- 放大镜圆区域（镜片框）----
    QRectF lensRect(
        m_lensCenter.x() - m_lensRadius,
        m_lensCenter.y() - m_lensRadius,
        m_lensRadius * 2,
        m_lensRadius * 2);

    // ---- 渲染整个场景到 QImage（包含背景+所有 items）----
    // 要放大的场景区域：以 m_lensCenter 为中心，大小 = lensRect / zoomFactor
    qreal srcHalfW = m_lensRadius / m_zoomFactor;
    qreal srcHalfH = m_lensRadius / m_zoomFactor;
    QRectF srcScene(
        m_lensCenter.x() - srcHalfW,
        m_lensCenter.y() - srcHalfH,
        srcHalfW * 2,
        srcHalfH * 2);

    // 渲染到与 lensRect 等大的图像（像素单位）
    int imgW = static_cast<int>(lensRect.width());
    int imgH = static_cast<int>(lensRect.height());
    if (imgW <= 0 || imgH <= 0) {
        painter->restore();
        return;
    }

    QImage img(imgW, imgH, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::white);  // 防止透明残留
    {
        QPainter imgPainter(&img);
        imgPainter.setRenderHint(QPainter::Antialiasing);
        imgPainter.setRenderHint(QPainter::SmoothPixmapTransform);
        // render() 会同时绘制背景 + items
        m_scene->render(&imgPainter, QRectF(0, 0, imgW, imgH), srcScene);
    }

    // ---- 裁剪为圆形，贴入放大镜 ----
    painter->save();

    // 圆形裁剪路径
    QPainterPath clipPath;
    clipPath.addEllipse(m_lensCenter, m_lensRadius, m_lensRadius);
    painter->setClipPath(clipPath);

    // 先绘制白色底（防止圆形边缘露出背景）
    painter->fillPath(clipPath, Qt::white);

    // 贴入放大后的场景图
    painter->drawImage(lensRect, img);

    painter->restore();

    // ---- 放大圆边框（金属镜框）----
    QColor rimColor(60, 60, 60, 220);
    QPen rimPen(rimColor, 3);
    painter->setPen(rimPen);
    painter->setBrush(Qt::NoBrush);
    painter->drawEllipse(m_lensCenter, m_lensRadius, m_lensRadius);

    // ---- 镜面高光（右上角弧形反光）----
    painter->save();
    QPainterPath hilightPath;
    hilightPath.addEllipse(m_lensCenter - QPointF(m_lensRadius*0.25, m_lensRadius*0.3),
                            m_lensRadius * 0.3, m_lensRadius * 0.2);
    QRadialGradient hilight(m_lensCenter - QPointF(m_lensRadius*0.25, m_lensRadius*0.3),
                             m_lensRadius * 0.3);
    hilight.setColorAt(0, QColor(255, 255, 255, 90));
    hilight.setColorAt(1, QColor(255, 255, 255, 0));
    painter->setPen(Qt::NoPen);
    painter->setBrush(hilight);
    painter->drawPath(hilightPath);
    painter->restore();

    // ---- 放大镜手柄 ----
    QPointF handleStart = m_lensCenter + QPointF(m_lensRadius * 0.6, m_lensRadius * 0.6);
    QPointF handleEnd   = m_lensCenter + QPointF(m_lensRadius * 1.6, m_lensRadius * 1.6);
    painter->setPen(QPen(QColor(80, 50, 20), 6, Qt::SolidLine, Qt::RoundCap));
    painter->setBrush(QColor(139, 90, 43));
    painter->drawLine(handleStart, handleEnd);
    // 手柄圆头
    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(160, 100, 50));
    painter->drawEllipse(handleEnd, 6, 6);

    // ---- 放大倍数标注 ----
    painter->setPen(QPen(QColor(50, 50, 50, 200), 1));
    painter->setBrush(QColor(255, 255, 200, 180));
    QRectF labelRect(m_lensCenter.x() - 22, m_lensCenter.y() - m_lensRadius - 18,
                     44, 18);
    painter->drawRect(labelRect);
    painter->setPen(Qt::black);
    QFont f; f.setPointSize(9); f.setBold(true);
    painter->setFont(f);
    painter->drawText(labelRect, Qt::AlignCenter,
                      QString("x%1").arg(m_zoomFactor, 0, 'f', 1));

    // ---- 中心十字准线 ----
    painter->setPen(QPen(QColor(0, 120, 255, 150), 1));
    painter->drawLine(QPointF(m_lensCenter.x() - 10, m_lensCenter.y()),
                     QPointF(m_lensCenter.x() + 10, m_lensCenter.y()));
    painter->drawLine(QPointF(m_lensCenter.x(), m_lensCenter.y() - 10),
                     QPointF(m_lensCenter.x(), m_lensCenter.y() + 10));

    painter->restore();
}
