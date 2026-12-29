#include "MaskTool.h"
#include "core/WhiteboardScene.h"
#include <QPainter>
#include <QFont>

MaskTool::MaskTool(WhiteboardScene* scene, QObject* parent)
    : DrawingTool(scene, parent)
    , m_drawing(false)
    , m_dimOpacity(0.75)
{
}

void MaskTool::activate()
{
    m_drawing = false;
    m_maskRect = QRectF();
}

void MaskTool::deactivate()
{
    m_drawing = false;
}

void MaskTool::onMousePress(const QPointF& pos, Qt::MouseButton btn)
{
    if (btn == Qt::LeftButton) {
        m_startPos = pos;
        m_drawing = true;
        m_maskRect = QRectF(pos, pos);
    } else if (btn == Qt::RightButton) {
        // 右键清除遮罩
        clearMask();
    }
}

void MaskTool::onMouseMove(const QPointF& pos)
{
    if (m_drawing) {
        // 清除旧区域并绘制新区域
        QRectF oldRect = m_maskRect;
        m_maskRect = QRectF(m_startPos, pos).normalized();
        // 只更新变化的区域，避免整屏重绘
        m_scene->update(oldRect);
        m_scene->update(m_maskRect);
    }
}

void MaskTool::onMouseRelease(const QPointF&, Qt::MouseButton)
{
    if (m_drawing && m_maskRect.width() > 5 && m_maskRect.height() > 5) {
        m_drawing = false;
        emit maskRectChanged(m_maskRect);
        m_scene->update();
    } else {
        m_drawing = false;
    }
}

void MaskTool::onPaintOverlay(QPainter* painter, const QRectF&)
{
    QRectF sceneRect = m_scene->sceneRect();

    // 没有遮罩时只显示提示
    if (m_maskRect.isNull() || m_maskRect.isEmpty()) {
        painter->save();
        painter->setPen(QPen(QColor(100, 140, 200, 150), 1, Qt::DashLine));
        QFont f; f.setPointSize(10);
        painter->setFont(f);
        painter->drawText(sceneRect.center() + QPointF(-60, -10),
                         "拖拽绘制聚焦区域，右键清除");
        painter->restore();
        return;
    }

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);

    // 确保完全清除旧内容，使用覆盖绘制
    // 聚焦区域边框（蓝色高亮）- 先绘制边框
    QRectF expandedRect = m_maskRect.adjusted(-2, -2, 2, 2);
    painter->setPen(QPen(QColor(66, 133, 244, 220), 2));
    painter->setBrush(Qt::NoBrush);
    painter->drawRect(m_maskRect);

    // 聚焦区域角标
    const int cornerSize = 10;
    painter->setPen(QPen(QColor(66, 133, 244), 3));
    // 左上角
    painter->drawLine(m_maskRect.topLeft(),
                     m_maskRect.topLeft() + QPointF(cornerSize, 0));
    painter->drawLine(m_maskRect.topLeft(),
                     m_maskRect.topLeft() + QPointF(0, cornerSize));
    // 右上角
    painter->drawLine(m_maskRect.topRight(),
                     m_maskRect.topRight() + QPointF(-cornerSize, 0));
    painter->drawLine(m_maskRect.topRight(),
                     m_maskRect.topRight() + QPointF(0, cornerSize));
    // 左下角
    painter->drawLine(m_maskRect.bottomLeft(),
                     m_maskRect.bottomLeft() + QPointF(cornerSize, 0));
    painter->drawLine(m_maskRect.bottomLeft(),
                     m_maskRect.bottomLeft() + QPointF(0, -cornerSize));
    // 右下角
    painter->drawLine(m_maskRect.bottomRight(),
                     m_maskRect.bottomRight() + QPointF(-cornerSize, 0));
    painter->drawLine(m_maskRect.bottomRight(),
                     m_maskRect.bottomRight() + QPointF(0, -cornerSize));

    // 尺寸标注
    painter->setPen(Qt::black);
    QFont f; f.setPointSize(9);
    painter->setFont(f);
    painter->drawText(
        QRectF(m_maskRect.center() + QPointF(5, 5), QSizeF(100, 20)),
        Qt::AlignLeft,
        QString("%1×%2").arg(int(m_maskRect.width()))
                          .arg(int(m_maskRect.height())));

    painter->restore();

    // 绘制暗色遮罩（聚焦区外）- 使用单独的区域绘制避免拖影
    painter->save();
    QColor dimColor(0, 0, 0, int(m_dimOpacity * 255));
    painter->setPen(Qt::NoPen);
    painter->setBrush(dimColor);

    // 绘制四个暗色矩形区域（聚焦区外的四个角落）
    // 上方
    painter->drawRect(QRectF(sceneRect.left(), sceneRect.top(),
                            sceneRect.width(), m_maskRect.top() - sceneRect.top()));
    // 下方
    painter->drawRect(QRectF(sceneRect.left(), m_maskRect.bottom(),
                            sceneRect.width(), sceneRect.bottom() - m_maskRect.bottom()));
    // 左侧（排除上下已绘制的区域）
    painter->drawRect(QRectF(sceneRect.left(), m_maskRect.top(),
                            m_maskRect.left() - sceneRect.left(),
                            m_maskRect.height()));
    // 右侧（排除上下已绘制的区域）
    painter->drawRect(QRectF(m_maskRect.right(), m_maskRect.top(),
                            sceneRect.right() - m_maskRect.right(),
                            m_maskRect.height()));

    painter->restore();
}
