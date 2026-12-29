#pragma once
#include <QWidget>
#include <QLabel>
#include <QTimer>
#include <QPoint>
class QToolButton;  // 前向声明

// ============================================================
// RecordingFloatingWidget - 录屏悬浮控制窗
//   样式类似 FloatingToolBar，显示在桌面右下角，支持拖拽
// ============================================================
class RecordingFloatingWidget : public QWidget
{
    Q_OBJECT
public:
    explicit RecordingFloatingWidget(QWidget* parent = nullptr);
    ~RecordingFloatingWidget();

    // 设置录制时间（毫秒）
    void setDuration(qint64 ms);
    // 设置状态文本
    void setStatusText(const QString& text, const QString& color);

signals:
    void pauseRequested();     // 暂停/继续
    void stopRequested();      // 停止

protected:
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void paintEvent(QPaintEvent*) override;

private:
    void updatePosition();  // 移动到桌面右下角

public:
    // 更新暂停按钮状态（RecordingFloatingWidget调用）
    void updatePauseButton(bool isPaused);

private:
    QLabel*       m_timeLabel;
    QLabel*       m_statusLabel;
    QToolButton*  m_pauseBtn;   // 暂停按钮指针
    bool          m_dragging;
    QPoint        m_dragStart;
    QPoint        m_winStart;
};
