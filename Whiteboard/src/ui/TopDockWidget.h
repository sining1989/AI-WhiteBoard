#pragma once
#include <QWidget>
#include <QPropertyAnimation>
#include <QPoint>

// ============================================================
// TopDockWidget - 顶部悬浮工具栏
// 特性：可拖拽、悬浮、边缘吸附
// ============================================================
class TopDockWidget : public QWidget
{
    Q_OBJECT

public:
    explicit TopDockWidget(QWidget* parent = nullptr);
    ~TopDockWidget();

    // 设置内容 widget
    void setContent(QWidget* content);
    QWidget* content() const { return m_content; }

signals:
    void snapedToEdge(bool snapped);

protected:
    // 拖拽相关
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

    // 边缘吸附
    void checkEdgeSnap();

private:
    // 拖拽状态
    QPoint m_dragStartPos;
    QPoint m_windowStartPos;
    bool m_isDragging;

    // 吸附参数
    int m_snapMargin;

    // 内容
    QWidget* m_content;
};
