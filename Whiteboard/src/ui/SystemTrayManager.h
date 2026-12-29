#pragma once
#include <QObject>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QAction>

// ============================================================
// SystemTrayManager - 系统托盘管理
// 功能：最小化到托盘、右键菜单、双击还原、状态提示
// ============================================================
class SystemTrayManager : public QObject
{
    Q_OBJECT
public:
    explicit SystemTrayManager(QWidget* mainWindow, QObject* parent = nullptr);
    ~SystemTrayManager();

    bool isAvailable() const;
    void showMessage(const QString& title, const QString& message,
                     QSystemTrayIcon::MessageIcon icon = QSystemTrayIcon::Information,
                     int msecs = 3000);
    void updateRecordingState(bool recording);

signals:
    void showRequested();
    void hideRequested();
    void quitRequested();
    void newBoardRequested();
    void screenshotRequested();
    void voiceServiceRequested();  // 托盘菜单请求打开语音唤醒服务

private slots:
    void onActivated(QSystemTrayIcon::ActivationReason reason);
    void onShowAction();
    void onHideAction();
    void onQuitAction();

private:
    void setupTray();
    void setupMenu();

    QWidget*            m_mainWindow;
    QSystemTrayIcon*    m_trayIcon    = nullptr;
    QMenu*              m_trayMenu    = nullptr;

    QAction*            m_actShow     = nullptr;
    QAction*            m_actHide     = nullptr;
    QAction*            m_actNewBoard = nullptr;
    QAction*            m_actScreenshot = nullptr;
    QAction*            m_actQuit     = nullptr;
    QAction*            m_actRecord   = nullptr;  // 录屏状态显示
    QAction*            m_actVoice    = nullptr;  // 打开语音唤醒服务
};
