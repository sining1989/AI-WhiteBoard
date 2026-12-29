#pragma once
#include <QObject>
#include <QPointF>
#include <QPainter>
#include <QGraphicsItem>
#include <QCursor>
#include <QRectF>

class WhiteboardScene;

// ============================================================
// DrawingTool 基类
// ============================================================
class DrawingTool : public QObject
{
    Q_OBJECT
public:
    explicit DrawingTool(WhiteboardScene* scene, QObject* parent = nullptr);
    virtual ~DrawingTool() = default;

    virtual QString name() const = 0;
    virtual void activate() {}
    virtual void deactivate() {}
    virtual void onMousePress(const QPointF& pos, Qt::MouseButton) = 0;
    virtual void onMouseMove(const QPointF& pos) = 0;
    virtual void onMouseRelease(const QPointF& pos, Qt::MouseButton) = 0;
    virtual void onPaintOverlay(QPainter* painter, const QRectF&) { Q_UNUSED(painter); }
    virtual QCursor cursor() const { return Qt::CrossCursor; }

    // 是否为"overlay 型"工具（直尺/量角器/圆规/三角尺）
    // overlay 工具在切换到其他工具后仍然可见，可同时显示多个
    virtual bool isOverlayTool() const { return false; }

    // 工具可见性（overlay 工具专用）
    bool isVisible() const { return m_toolVisible; }
    void setVisible(bool visible) { m_toolVisible = visible; }


    // 选择工具支持：点击测试（overlay 工具实现，返回 true 表示命中）
    virtual bool hitTestSelect(const QPointF&) const { return false; }
    // 选择工具支持：整体平移（overlay 工具实现）
    virtual void moveBy(const QPointF&) {}
    // 选择工具支持：获取包围盒（用于高亮框）
    virtual QRectF selectBoundingRect() const { return QRectF(); }

    // 选中状态（由 SelectTool 管理）
    bool isSelected() const { return m_selected; }
    void setSelected(bool selected) { m_selected = selected; }

protected:
    WhiteboardScene* m_scene;
    bool             m_toolVisible = true;
    bool             m_selected    = false;
};
