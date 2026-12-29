#include "StatusFloatingWidget.h"
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPainter>
#include <QPainterPath>
#include <QGraphicsDropShadowEffect>
#include <QMouseEvent>
#include <QTimer>
#include <QScreen>
#include <QGuiApplication>

StatusFloatingWidget::StatusFloatingWidget(QWidget* parent)
    : QWidget(parent, Qt::FramelessWindowHint | Qt::Tool)
    , m_isDragging(false)
{
    // 半透明背景
    setAttribute(Qt::WA_TranslucentBackground, false);
    setAttribute(Qt::WA_DeleteOnClose, false);

    // 窗口样式
    setStyleSheet(R"(
        QWidget {
            background: rgba(50, 50, 50, 220);
            border-radius: 8px;
            border: 1px solid rgba(100, 100, 100, 100);
        }
        QLabel {
            color: rgba(255, 255, 255, 240);
            font-family: Microsoft YaHei UI;
            font-size: 12px;
        }
    )");

    // 布局
    QVBoxLayout* vl = new QVBoxLayout(this);
    vl->setContentsMargins(12, 8, 12, 8);
    vl->setSpacing(0);

    m_messageLabel = new QLabel(this);
    m_messageLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    vl->addWidget(m_messageLabel);

    // 自动隐藏计时器
    m_hideTimer = new QTimer(this);
    m_hideTimer->setSingleShot(true);
    connect(m_hideTimer, &QTimer::timeout, this, [this]() {
        hide();
    });

    // 设置初始大小
    setFixedHeight(36);
    setMinimumWidth(100);
    setMaximumWidth(400);

    // 默认隐藏
    hide();
}

StatusFloatingWidget::~StatusFloatingWidget()
{
}

void StatusFloatingWidget::showMessage(const QString& message, int timeoutMs)
{
    m_messageLabel->setText(message);

    // 调整宽度以适应文字
    QFontMetrics fm(m_messageLabel->font());
    int textWidth = fm.horizontalAdvance(message);
    int newWidth = qMin(400, qMax(100, textWidth + 40));
    setFixedWidth(newWidth);

    // 停止之前的计时器
    m_hideTimer->stop();

    // 更新位置到左下角
    updatePosition();

    // 显示
    show();
    raise();
    activateWindow();

    // 启动自动隐藏计时器
    if (timeoutMs > 0) {
        m_hideTimer->start(timeoutMs);
    }
}

void StatusFloatingWidget::updatePosition()
{
    // 定位到桌面左下角
    QScreen* screen = QGuiApplication::primaryScreen();
    if (screen) {
        QRect screenGeo = screen->geometry();
        int x = screenGeo.left() + 20;
        int y = screenGeo.bottom() - height() - 20;
        move(x, y);
    }
}

void StatusFloatingWidget::paintEvent(QPaintEvent* event)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    // 绘制圆角背景
    QPainterPath path;
    path.addRoundedRect(rect(), 8, 8);
    p.fillPath(path, QColor(50, 50, 50, 220));

    QWidget::paintEvent(event);
}

void StatusFloatingWidget::mouseMoveEvent(QMouseEvent* event)
{
    if (m_isDragging && (event->buttons() & Qt::LeftButton)) {
        move(m_winStart + (event->globalPos() - m_dragStart));
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}