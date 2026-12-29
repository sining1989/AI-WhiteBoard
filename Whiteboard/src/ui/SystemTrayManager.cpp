#include "SystemTrayManager.h"
#include <QApplication>
#include <QPixmap>
#include <QPainter>
#include <QIcon>
#include <QWidget>
#include <QStyle>

// ============================================================
// SystemTrayManager 实现
// ============================================================

SystemTrayManager::SystemTrayManager(QWidget* mainWindow, QObject* parent)
    : QObject(parent)
    , m_mainWindow(mainWindow)
{
    setupTray();
}

SystemTrayManager::~SystemTrayManager()
{
    if (m_trayIcon) {
        m_trayIcon->hide();
    }
}

bool SystemTrayManager::isAvailable() const
{
    return QSystemTrayIcon::isSystemTrayAvailable();
}

void SystemTrayManager::setupTray()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) return;

    // 创建托盘图标（使用应用图标，若无则绘制默认图标）
    QIcon trayIcon;
    // 尝试从资源加载
    QPixmap pm(32, 32);
    pm.fill(Qt::transparent);
    {
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        // 绘制白板图标：蓝色圆角矩形 + 白色"W"
        p.setBrush(QColor(66, 133, 244));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(2, 2, 28, 28, 6, 6);
        p.setPen(Qt::white);
        QFont f = p.font();
        f.setBold(true);
        f.setPixelSize(16);
        p.setFont(f);
        p.drawText(QRect(2, 2, 28, 28), Qt::AlignCenter, "W");
    }
    trayIcon = QIcon(pm);

    m_trayIcon = new QSystemTrayIcon(trayIcon, this);
    m_trayIcon->setToolTip("白板工具 - 点击显示/隐藏");

    setupMenu();
    m_trayIcon->setContextMenu(m_trayMenu);

    connect(m_trayIcon, &QSystemTrayIcon::activated,
            this, &SystemTrayManager::onActivated);

    m_trayIcon->show();
}

void SystemTrayManager::setupMenu()
{
    m_trayMenu = new QMenu();
    m_trayMenu->setStyleSheet(
        "QMenu {"
        "  background:#ffffff; border:1px solid #e2e6ea;"
        "  border-radius:8px; padding:4px 0; font-size:13px;"
        "}"
        "QMenu::item {"
        "  padding:8px 24px 8px 16px; color:#333;"
        "}"
        "QMenu::item:selected {"
        "  background:#e8f0fe; color:#1a73e8; border-radius:4px;"
        "}"
        "QMenu::separator {"
        "  height:1px; background:#e2e6ea; margin:4px 8px;"
        "}"
    );

    // ── 主要操作 ────────────────────────────────
    m_actShow = m_trayMenu->addAction("🖥  显示白板");
    m_actShow->setToolTip("将白板窗口显示到前台");
    connect(m_actShow, &QAction::triggered, this, &SystemTrayManager::onShowAction);

    m_actHide = m_trayMenu->addAction("🙈  最小化到托盘");
    connect(m_actHide, &QAction::triggered, this, &SystemTrayManager::onHideAction);

    m_trayMenu->addSeparator();

    // ── 快捷功能 ────────────────────────────────
    m_actNewBoard = m_trayMenu->addAction("📋  新建白板");
    connect(m_actNewBoard, &QAction::triggered, this, &SystemTrayManager::newBoardRequested);

    m_actScreenshot = m_trayMenu->addAction("📸  截图");
    connect(m_actScreenshot, &QAction::triggered, this, &SystemTrayManager::screenshotRequested);

    m_trayMenu->addSeparator();

    // ── 录屏状态（动态更新） ─────────────────────
    m_actRecord = m_trayMenu->addAction("🎬  开始录屏");
    m_actRecord->setEnabled(false);  // 通过 MainWindow 联动

    m_trayMenu->addSeparator();

    // ── 语音唤醒服务 ──────────────────────────
    m_actVoice = m_trayMenu->addAction("🎙  打开语音唤醒服务");
    m_actVoice->setToolTip("重新激活语音唤醒助手");
    connect(m_actVoice, &QAction::triggered, this, &SystemTrayManager::voiceServiceRequested);

    m_trayMenu->addSeparator();

    // ── 退出 ────────────────────────────────────
    m_actQuit = m_trayMenu->addAction("❌  退出");
    connect(m_actQuit, &QAction::triggered, this, &SystemTrayManager::onQuitAction);
}

void SystemTrayManager::onActivated(QSystemTrayIcon::ActivationReason reason)
{
    switch (reason) {
    case QSystemTrayIcon::DoubleClick:
    case QSystemTrayIcon::Trigger:
        // 单击/双击：切换主窗口显示状态
        if (m_mainWindow) {
            if (m_mainWindow->isVisible() && !m_mainWindow->isMinimized()) {
                onHideAction();
            } else {
                onShowAction();
            }
        }
        break;
    case QSystemTrayIcon::MiddleClick:
        // 中键：截图
        emit screenshotRequested();
        break;
    default:
        break;
    }
}

void SystemTrayManager::onShowAction()
{
    emit showRequested();
    if (m_mainWindow) {
        m_mainWindow->showNormal();
        m_mainWindow->raise();
        m_mainWindow->activateWindow();
    }
    if (m_actShow)  m_actShow->setEnabled(false);
    if (m_actHide)  m_actHide->setEnabled(true);
}

void SystemTrayManager::onHideAction()
{
    emit hideRequested();
    if (m_mainWindow) {
        m_mainWindow->hide();
    }
    if (m_actShow)  m_actShow->setEnabled(true);
    if (m_actHide)  m_actHide->setEnabled(false);

    // 显示气泡提示
    showMessage("白板工具",
                "程序已最小化到系统托盘\n双击托盘图标可恢复窗口",
                QSystemTrayIcon::Information, 2000);
}

void SystemTrayManager::onQuitAction()
{
    emit quitRequested();
    qApp->quit();
}

void SystemTrayManager::showMessage(const QString& title,
                                    const QString& message,
                                    QSystemTrayIcon::MessageIcon icon,
                                    int msecs)
{
    if (m_trayIcon && QSystemTrayIcon::supportsMessages()) {
        m_trayIcon->showMessage(title, message, icon, msecs);
    }
}

void SystemTrayManager::updateRecordingState(bool recording)
{
    if (!m_actRecord) return;
    if (recording) {
        m_actRecord->setText("⏹  停止录屏");
        m_actRecord->setEnabled(true);
        m_trayIcon->setToolTip("白板工具 - 🔴 录屏中");
    } else {
        m_actRecord->setText("🎬  开始录屏");
        m_actRecord->setEnabled(false);
        m_trayIcon->setToolTip("白板工具 - 点击显示/隐藏");
    }
}
