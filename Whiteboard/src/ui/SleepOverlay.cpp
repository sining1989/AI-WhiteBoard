#include "SleepOverlay.h"
#include <QPainter>
#include <QLinearGradient>
#include <QDateTime>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QVBoxLayout>
#include <QApplication>
#include <QScreen>
#include <QFont>

SleepOverlay::SleepOverlay(QWidget* parent)
    : QWidget(parent)
    , m_sleeping(false)
{
    // 全屏、无边框、置顶
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground, false);
    setAttribute(Qt::WA_ShowWithoutActivating, false);
    setFocusPolicy(Qt::StrongFocus);

    // 深色背景（通过 paintEvent 实现）
    setStyleSheet("background: transparent;");

    // 时间标签（大号字体）
    m_timeLabel = new QLabel(this);
    m_timeLabel->setAlignment(Qt::AlignCenter);
    m_timeLabel->setStyleSheet(
        "QLabel {"
        "  color: rgba(255,255,255,230);"
        "  font-size: 96px;"
        "  font-weight: 300;"
        "  font-family: 'Segoe UI', 'Microsoft YaHei', sans-serif;"
        "  background: transparent;"
        "  letter-spacing: 8px;"
        "}"
    );

    // 日期标签
    m_dateLabel = new QLabel(this);
    m_dateLabel->setAlignment(Qt::AlignCenter);
    m_dateLabel->setStyleSheet(
        "QLabel {"
        "  color: rgba(200,220,255,200);"
        "  font-size: 28px;"
        "  font-weight: 300;"
        "  font-family: 'Segoe UI', 'Microsoft YaHei', sans-serif;"
        "  background: transparent;"
        "  letter-spacing: 3px;"
        "}"
    );

    // 提示标签
    m_hintLabel = new QLabel("点击任意位置或按任意键唤醒", this);
    m_hintLabel->setAlignment(Qt::AlignCenter);
    m_hintLabel->setStyleSheet(
        "QLabel {"
        "  color: rgba(150,160,200,140);"
        "  font-size: 14px;"
        "  font-family: 'Microsoft YaHei', sans-serif;"
        "  background: transparent;"
        "}"
    );

    // 初始化计时器（每秒更新一次）
    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, &SleepOverlay::updateTime);

    hide();
}

void SleepOverlay::enterSleep()
{
    m_sleeping = true;

    // 铺满全屏
    QScreen* screen = QApplication::primaryScreen();
    if (screen) {
        setGeometry(screen->geometry());
    }

    updateTime();   // 立即更新时间
    updateLayout(); // 计算布局

    m_timer->start();
    show();
    raise();
    activateWindow();
    setFocus();
}

void SleepOverlay::exitSleep()
{
    m_sleeping = false;
    m_timer->stop();
    hide();
    emit wakeUpRequested();
}

void SleepOverlay::updateTime()
{
    QDateTime now = QDateTime::currentDateTime();

    // 大号时间：HH:MM（不显示秒，更简洁）
    m_timeLabel->setText(now.toString("HH:mm"));

    // 日期：带星期
    static const QString weekDays[] = {
        "星期日", "星期一", "星期二", "星期三", "星期四", "星期五", "星期六"
    };
    QString dayOfWeek = weekDays[now.date().dayOfWeek() % 7];
    m_dateLabel->setText(now.toString("yyyy年MM月dd日") + "  " + dayOfWeek);

    update();
}

void SleepOverlay::updateLayout()
{
    if (!isVisible() && width() <= 0) return;

    int w = width();
    int h = height();

    // 时间标签 - 垂直居中偏上
    QSize timeSz = m_timeLabel->sizeHint();
    int timeW = qMax(timeSz.width() + 40, 500);
    int timeH = qMax(timeSz.height() + 20, 140);
    m_timeLabel->setGeometry((w - timeW) / 2, h / 2 - timeH - 20, timeW, timeH);

    // 日期标签 - 时间下方
    QSize dateSz = m_dateLabel->sizeHint();
    int dateW = qMax(dateSz.width() + 40, 400);
    int dateH = qMax(dateSz.height() + 10, 50);
    m_dateLabel->setGeometry((w - dateW) / 2, h / 2 + 10, dateW, dateH);

    // 提示标签 - 屏幕底部
    QSize hintSz = m_hintLabel->sizeHint();
    int hintW = qMax(hintSz.width() + 40, 300);
    int hintH = 30;
    m_hintLabel->setGeometry((w - hintW) / 2, h - 80, hintW, hintH);
}

void SleepOverlay::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // 深色渐变背景（仿锁屏效果）
    QLinearGradient grad(0, 0, 0, height());
    grad.setColorAt(0.0, QColor(10, 15, 35));
    grad.setColorAt(0.5, QColor(15, 20, 50));
    grad.setColorAt(1.0, QColor(5, 10, 25));
    p.fillRect(rect(), grad);

    // 微弱星光粒子效果（静态装饰）
    p.setPen(Qt::NoPen);
    // 使用固定种子确保星星位置稳定
    unsigned int seed = 42;
    for (int i = 0; i < 60; ++i) {
        seed = seed * 1664525 + 1013904223;
        int x = static_cast<int>(seed % static_cast<unsigned int>(width()));
        seed = seed * 1664525 + 1013904223;
        int y = static_cast<int>(seed % static_cast<unsigned int>(height()));
        seed = seed * 1664525 + 1013904223;
        int sz = 1 + (seed % 2);
        seed = seed * 1664525 + 1013904223;
        int alpha = 60 + (seed % 100);
        p.setBrush(QColor(200, 220, 255, alpha));
        p.drawEllipse(x, y, sz, sz);
    }
}

void SleepOverlay::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    updateLayout();
}

void SleepOverlay::mousePressEvent(QMouseEvent* event)
{
    Q_UNUSED(event);
    exitSleep();
}

void SleepOverlay::keyPressEvent(QKeyEvent* event)
{
    Q_UNUSED(event);
    exitSleep();
}
