#pragma once
#include <QWidget>
#include <QString>
#include <QTimer>
#include <QLabel>

// ============================================================
// StatusFloatingWidget - 左下角悬浮状态消息窗口（任务7）
// 风格类似录屏操作界面，半透明背景
// ==========================================================
class StatusFloatingWidget : public QWidget
{
    Q_OBJECT
public:
    explicit StatusFloatingWidget(QWidget* parent = nullptr);
    ~StatusFloatingWidget();

    // 显示消息（自动在指定时间后消失）
    void showMessage(const QString& message, int timeoutMs = 3000);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override { QWidget::mousePressEvent(event); }
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override { QWidget::mouseReleaseEvent(event); }

private:
    QLabel* m_messageLabel = nullptr;
    QTimer* m_hideTimer = nullptr;
    bool m_isDragging = false;
    QPoint m_dragStart;
    QPoint m_winStart;

    void updatePosition();
};