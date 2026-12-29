#pragma once
#include "DrawingTool.h"
#include <QPointF>
#include <QString>
#include <QFont>
#include <QColor>

// ============================================================
// 文字输入工具
// 在白板上点击输入文字，支持字体/大小/颜色设置
// ============================================================
class TextTool : public DrawingTool
{
    Q_OBJECT
public:
    explicit TextTool(WhiteboardScene* scene, QObject* parent = nullptr);

    QString name() const override { return "文字"; }
    void activate() override;
    void deactivate() override;

    void onMousePress(const QPointF& pos, Qt::MouseButton btn) override;
    void onMouseMove(const QPointF& pos) override;
    void onMouseRelease(const QPointF& pos, Qt::MouseButton btn) override;
    void onPaintOverlay(QPainter* painter, const QRectF& rect) override;

    QCursor cursor() const override;

    void setFont(const QFont& font) { m_font = font; }
    void setTextColor(const QColor& c) { m_textColor = c; }
    QFont textFont() const { return m_font; }

private:
    void showTextInputDialog(const QPointF& pos);

    QFont   m_font;
    QColor  m_textColor;
    QPointF m_pendingPos;
};
