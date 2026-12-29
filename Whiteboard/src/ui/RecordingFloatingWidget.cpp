#include "RecordingFloatingWidget.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QToolButton>
#include <QPainter>
#include <QPainterPath>
#include <QGraphicsDropShadowEffect>
#include <QScreen>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QDateTime>

RecordingFloatingWidget::RecordingFloatingWidget(QWidget* parent)
    : QWidget(parent)
    , m_pauseBtn(nullptr)
    , m_dragging(false)
{
    // 修复点击录屏窗口隐藏问题
    // 使用 Qt::SubWindow 而不是 Qt::Tool，后者会因失去焦点而隐藏
    setWindowFlags(Qt::FramelessWindowHint | Qt::SubWindow | Qt::WindowStaysOnTopHint);
    setAttribute(Qt::WA_TranslucentBackground);
    // 确保窗口不会因为点击而意外隐藏
    setAttribute(Qt::WA_NoMousePropagation, false);

    // 统一半透明玻璃效果背景
    setStyleSheet(R"(
        QWidget {
            background: rgba(255, 255, 255, 240);
            border-radius: 10px;
            border: 1px solid rgba(200, 200, 220, 150);
        }
    )");

    // 投影效果
    QGraphicsDropShadowEffect* shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(16);
    shadow->setColor(QColor(0, 0, 0, 60));
    shadow->setOffset(0, 2);
    setGraphicsEffect(shadow);

    // 主布局
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(12, 10, 12, 10);
    mainLayout->setSpacing(6);

    // 状态 + 时间 行
    QHBoxLayout* topLayout = new QHBoxLayout();
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(8);

    m_statusLabel = new QLabel("● 录制中", this);
    m_statusLabel->setStyleSheet("color: #e74c3c; font-size: 12px; font-weight: bold;");
    m_statusLabel->setFixedWidth(70);

    m_timeLabel = new QLabel("00:00", this);
    m_timeLabel->setStyleSheet("color: #333; font-size: 14px; font-family: Consolas, monospace; font-weight: bold;");
    m_timeLabel->setAlignment(Qt::AlignCenter);

    topLayout->addWidget(m_statusLabel);
    topLayout->addStretch();
    topLayout->addWidget(m_timeLabel);

    // 按钮行
    QHBoxLayout* btnLayout = new QHBoxLayout();
    btnLayout->setContentsMargins(0, 0, 0, 0);
    btnLayout->setSpacing(6);

    auto makeBtn = [this](const QString& text, const QString& tip) -> QToolButton* {
        QToolButton* btn = new QToolButton(this);
        btn->setText(text);
        btn->setToolTip(tip);
        btn->setFixedSize(36, 30);
        btn->setStyleSheet(R"(
            QToolButton {
                background: rgba(245,245,245,250); color: #555;
                border: 1px solid #ddd; border-radius: 4px;
                font-size: 11px; font-weight: bold;
            }
            QToolButton:hover { background: rgba(66,133,244,200); border-color: #90caf9; color: white; }
            QToolButton:pressed { background: rgba(25,118,210,230); color: white; }
        )");
        return btn;
    };

    // 保存pauseBtn指针，支持暂停/恢复状态切换
    m_pauseBtn = makeBtn("⏸", "暂停");
    QToolButton* stopBtn  = makeBtn("⏹", "停止录制");

    connect(m_pauseBtn, &QToolButton::clicked, this, &RecordingFloatingWidget::pauseRequested);
    connect(stopBtn,  &QToolButton::clicked, this, &RecordingFloatingWidget::stopRequested);

    btnLayout->addWidget(m_pauseBtn);
    btnLayout->addWidget(stopBtn);

    mainLayout->addLayout(topLayout);
    mainLayout->addLayout(btnLayout);

    setFixedSize(220, 80);
    updatePosition();
}

RecordingFloatingWidget::~RecordingFloatingWidget()
{
}

void RecordingFloatingWidget::setDuration(qint64 ms)
{
    int totalSec = static_cast<int>(ms / 1000);
    int hh = totalSec / 3600;
    int mm = (totalSec % 3600) / 60;
    int ss = totalSec % 60;
    QString timeStr;
    if (hh > 0)
        timeStr = QString("%1:%2:%3")
                    .arg(hh, 2, 10, QChar('0'))
                    .arg(mm, 2, 10, QChar('0'))
                    .arg(ss, 2, 10, QChar('0'));
    else
        timeStr = QString("%1:%2")
                    .arg(mm, 2, 10, QChar('0'))
                    .arg(ss, 2, 10, QChar('0'));
    m_timeLabel->setText(timeStr);
}

void RecordingFloatingWidget::setStatusText(const QString& text, const QString& color)
{
    m_statusLabel->setText(text);
    m_statusLabel->setStyleSheet(QString("color: %1; font-size: 12px; font-weight: bold;").arg(color));
}

void RecordingFloatingWidget::updatePosition()
{
    QScreen* screen = QGuiApplication::primaryScreen();
    if (!screen) return;
    QRect screenGeom = screen->availableGeometry();
    int x = screenGeom.x() + screenGeom.width() - width() - 20;
    int y = screenGeom.y() + screenGeom.height() - height() - 60;
    move(x, y);
}

void RecordingFloatingWidget::mousePressEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton) {
        m_dragging = true;
        m_dragStart = e->globalPos();
        m_winStart  = pos();
        e->accept();
    }
}

void RecordingFloatingWidget::mouseMoveEvent(QMouseEvent* e)
{
    if (m_dragging && (e->buttons() & Qt::LeftButton)) {
        move(m_winStart + (e->globalPos() - m_dragStart));
        e->accept();
    }
}

void RecordingFloatingWidget::mouseReleaseEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton) {
        m_dragging = false;
        e->accept();
    }
}

void RecordingFloatingWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    QPainterPath path;
    path.addRoundedRect(rect().adjusted(3, 3, -3, -3), 10, 10);

    // 白色背景
    p.fillPath(path, QColor(255, 255, 255, 252));
    p.setPen(QPen(QColor(200, 200, 200, 180), 1.0));
    p.drawPath(path);
}

// 更新暂停按钮状态（暂停时显示▶恢复图标，非暂停时显示⏸暂停图标）
void RecordingFloatingWidget::updatePauseButton(bool isPaused)
{
    if (!m_pauseBtn) return;

    if (isPaused) {
        // 已暂停状态：显示恢复图标
        m_pauseBtn->setText("▶");
        m_pauseBtn->setToolTip("继续录制");
    } else {
        // 录制状态：显示暂停图标
        m_pauseBtn->setText("⏸");
        m_pauseBtn->setToolTip("暂停录制");
    }
}
