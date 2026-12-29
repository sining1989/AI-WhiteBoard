#pragma once
#include <QGraphicsView>
#include <QWheelEvent>
#include <QPainterPath>
#include <QTimer>

class WhiteboardScene;

// ============================================================
// 背景样式枚举
// ============================================================
enum class BackgroundStyle {
    Grid,           // 灰白网格（默认）
    SolidWhite,     // 纯白
    SolidGray,      // 纯灰
    Blackboard,     // 黑板
    DotGrid,        // 点阵网格
    MiZiGe,         // 米字格（用于书法）
    // ---- 新增：黑白系背景 ----
    BlackWhite,     // 黑色背景 + 白色网格
    BlackWhiteRuled // 黑色背景 + 白色横线（ruled）
};

// ============================================================
// WhiteboardView - 白板视图，支持缩放、平移、背景切换
// ============================================================
class WhiteboardView : public QGraphicsView
{
    Q_OBJECT
public:
    explicit WhiteboardView(WhiteboardScene* scene, QWidget* parent = nullptr);

    // 缩放功能
    void zoomIn();
    void zoomOut();
    void resetZoom();
    void fitToWindow();
    qreal currentScale() const { return m_scale; }

    // 背景样式
    void setBackgroundStyle(BackgroundStyle style);
    BackgroundStyle backgroundStyle() const { return m_backgroundStyle; }
    void setGridVisible(bool visible);
    bool isGridVisible() const { return m_showGrid; }

    // 网格尺寸控制（单位：像素）
    void setGridSize(int size);
    int gridSize() const { return m_gridSize; }

signals:
    void zoomChanged(qreal scale);         // 缩放比例变化
    void backgroundStyleChanged(BackgroundStyle style);  // 背景样式变化

protected:
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void drawBackground(QPainter* painter, const QRectF& rect) override;
    void drawForeground(QPainter* painter, const QRectF& rect) override;

    // 橡皮擦光标绘制
    void drawEraserCursor(QPainter* painter, WhiteboardScene* scene);

private:
    void scaleView(qreal factor);
    void drawGridBackground(QPainter* painter, const QRectF& rect);
    void drawDotGridBackground(QPainter* painter, const QRectF& rect);
    void drawMiZiGeBackground(QPainter* painter, const QRectF& rect);
    void drawBlackboardBackground(QPainter* painter, const QRectF& rect);
    // 黑白系背景
    void drawBlackWhiteGridBackground(QPainter* painter, const QRectF& rect);
    void drawBlackWhiteRuledBackground(QPainter* painter, const QRectF& rect);
    // 书法练习区叠加绘制（米字格 + 范字底图 + 笔画提示）
    void drawCalligraphyOverlay(QPainter* painter);

    WhiteboardScene* m_scene;
    qreal   m_scale;
    bool    m_panning;
    QPoint  m_panStart;
    bool    m_showGrid;
    int     m_gridSize;          // 网格尺寸（像素）
    BackgroundStyle m_backgroundStyle;

    // 书法模式动画计时器（笔画提示呼吸效果）
    QTimer* m_calligraphyTimer;
    int     m_calligraphyAnimPhase;  // 动画相位 [0, 100)
};

