#pragma once
#include <QWidget>
#include <QTimer>
#include <QElapsedTimer>
#include <QString>

// ============================================================
// VoiceWakeOverlay
// 语音唤醒提示悬浮层
// - 平时显示小麦克风图标气泡（左下角）
// - 唤醒时展示波纹动画 + 大气泡提示
// - 始终置于顶层，不遮挡鼠标事件
// ============================================================
class VoiceWakeOverlay : public QWidget
{
    Q_OBJECT
public:
    enum State {
        StateHidden,    // 隐藏（语音不可用）
        StateIdle,      // 待命（显示小气泡）
        StateWake,      // 唤醒！（波纹动画）
        StateListening, // 正在识别命令
        StateResult     // 识别结果短暂显示
    };

    explicit VoiceWakeOverlay(QWidget* parent = nullptr);

    // 切换状态（由 MainWindow 调用）
    void setStateIdle(const QString& tip);
    void setStateWake(const QString& tip);
    void setStateListening(const QString& tip);
    void setStateResult(const QString& tip);
    void setStateHidden();

    // 重新定位到指定窗口的左下角（mainWin 是 MainWindow 指针）
    void reposition(QWidget* mainWin = nullptr);

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override { /* 透传 */ }

private slots:
    void onAnimTick();
    void onAutoHide();

private:
    void startAnim();
    void stopAnim();

    State   m_state  = StateHidden;
    QString m_tip;
    QWidget* m_mainWin = nullptr;  // 宿主主窗口（定位用）

    // 动画
    QTimer*       m_animTimer = nullptr;
    QElapsedTimer m_elapsed;
    qreal         m_animPhase = 0.0;  // 0..1 波纹扩散进度

    // 自动隐藏（Result 状态 3s 后回 Idle）
    QTimer*       m_hideTimer = nullptr;
};
