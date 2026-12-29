#pragma once
#include <QWidget>
#include <QTimer>
#include <QLabel>

// ============================================================
// SleepOverlay - 休眠模式全屏叠加层
// 显示当前系统时间和日期，点击任意位置或按任意键唤醒
// ============================================================
class SleepOverlay : public QWidget
{
    Q_OBJECT
public:
    explicit SleepOverlay(QWidget* parent = nullptr);
    ~SleepOverlay() = default;

    // 进入休眠（显示叠加层）
    void enterSleep();
    // 退出休眠（隐藏叠加层）
    void exitSleep();
    // 是否处于休眠状态
    bool isSleeping() const { return m_sleeping; }

signals:
    void wakeUpRequested();  // 用户请求唤醒

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private slots:
    void updateTime();

private:
    void updateLayout();

    QTimer*  m_timer;
    QLabel*  m_timeLabel;     // 大号时间文字
    QLabel*  m_dateLabel;     // 日期文字
    QLabel*  m_hintLabel;     // 提示文字
    bool     m_sleeping = false;
};
