#include "VoiceWakeOverlay.h"

#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QtMath>

// 整体尺寸常量
static const int kOverlayW   = 300;
static const int kOverlayH   = 64;
static const int kIconR      = 22;    // 麦克风圆半径
static const int kRippleMax  = 80;    // 波纹最大半径

VoiceWakeOverlay::VoiceWakeOverlay(QWidget* parent)
    : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint/* | Qt::WindowStaysOnTopHint*/)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_TransparentForMouseEvents);  // 不拦截鼠标
    setAttribute(Qt::WA_NoSystemBackground);
    setFixedSize(kOverlayW + kRippleMax, kOverlayH + kRippleMax);

    m_animTimer = new QTimer(this);
    m_animTimer->setInterval(16);  // ~60fps
    connect(m_animTimer, &QTimer::timeout, this, &VoiceWakeOverlay::onAnimTick);

    m_hideTimer = new QTimer(this);
    m_hideTimer->setSingleShot(true);
    connect(m_hideTimer, &QTimer::timeout, this, &VoiceWakeOverlay::onAutoHide);
}

// ── 状态切换 ──────────────────────────────────────────────────────────────────
void VoiceWakeOverlay::setStateIdle(const QString& tip)
{
    m_state = StateIdle;
    m_tip   = tip;
    stopAnim();
    m_hideTimer->stop();
    show(); raise(); update();
}

void VoiceWakeOverlay::setStateWake(const QString& tip)
{
    m_state = StateWake;
    m_tip   = tip;
    m_hideTimer->stop();
    startAnim();
    show(); raise(); update();
}

void VoiceWakeOverlay::setStateListening(const QString& tip)
{
    m_state = StateListening;
    m_tip   = tip;
    startAnim();
    show(); raise(); update();
}

void VoiceWakeOverlay::setStateResult(const QString& tip)
{
    m_state = StateResult;
    m_tip   = tip;
    stopAnim();
    show(); raise(); update();
    // 3秒后自动回 Idle
    m_hideTimer->start(3000);
}

void VoiceWakeOverlay::setStateHidden()
{
    m_state = StateHidden;
    stopAnim();
    m_hideTimer->stop();
    hide();
}

void VoiceWakeOverlay::reposition(QWidget* mainWin)
{
    if (mainWin) m_mainWin = mainWin;
    QWidget* p = m_mainWin;
    if (!p) return;
    // 左下角，留出 kRippleMax 空间给波纹
    QPoint globalPos = p->mapToGlobal(QPoint(8, p->height() - height() - 8));
    move(globalPos);
}

// ── 动画 ──────────────────────────────────────────────────────────────────────
void VoiceWakeOverlay::startAnim()
{
    m_animPhase = 0.0;
    m_elapsed.start();
    m_animTimer->start();
}

void VoiceWakeOverlay::stopAnim()
{
    m_animTimer->stop();
    m_animPhase = 0.0;
    update();
}

void VoiceWakeOverlay::onAnimTick()
{
    // 波纹周期 1.2s
    m_animPhase = qreal(m_elapsed.elapsed() % 1200) / 1200.0;
    update();
}

void VoiceWakeOverlay::onAutoHide()
{
    // Result 超时 → 回 Idle
    if (m_state == StateResult) {
        setStateIdle(QString::fromUtf8("🎙 请说[你好，小白]唤醒"));
    }
}

// ── 绘制 ──────────────────────────────────────────────────────────────────────
void VoiceWakeOverlay::paintEvent(QPaintEvent*)
{
    if (m_state == StateHidden) return;

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    // 图标圆心位置（左侧，垂直居中）
    QPointF center(kRippleMax + kIconR + 6, height() * 0.5);

    // ── 波纹圆（唤醒/监听状态）────────────────────────────────────────────
    if (m_state == StateWake || m_state == StateListening) {
        // 双层波纹，相位错开 0.5
        for (int ring = 0; ring < 2; ++ring) {
            qreal phase = qreal(int(m_animPhase * 100 + ring * 50) % 100) / 100.0;
            qreal r     = kIconR + phase * (kRippleMax - kIconR);
            qreal alpha = (1.0 - phase) * (m_state == StateWake ? 0.55 : 0.35);

            QColor rippleColor = (m_state == StateWake)
                                 ? QColor(60, 180, 80, int(alpha * 255))
                                 : QColor(80, 140, 220, int(alpha * 255));

            p.setPen(QPen(rippleColor, 2.0));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(center, r, r);
        }
    }

    // ── 图标底圆 ──────────────────────────────────────────────────────────
    QColor bgColor;
    switch (m_state) {
    case StateWake:      bgColor = QColor(40, 160, 60,  230); break;
    case StateListening: bgColor = QColor(30, 100, 200, 220); break;
    case StateResult:    bgColor = QColor(30, 30,  30,  200); break;
    default:             bgColor = QColor(30, 30,  30,  160); break;
    }

    p.setPen(Qt::NoPen);
    p.setBrush(bgColor);
    p.drawEllipse(center, qreal(kIconR), qreal(kIconR));

    // ── 麦克风图标（简化几何）────────────────────────────────────────────
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 230));

    // 麦克风主体（圆角矩形）
    QRectF micBody(center.x() - 5, center.y() - 11, 10, 15);
    p.drawRoundedRect(micBody, 5, 5);

    // 麦克风弧形支架
    p.setPen(QPen(QColor(255, 255, 255, 200), 1.6));
    p.setBrush(Qt::NoBrush);
    QPainterPath arc;
    arc.moveTo(center.x() - 9, center.y() + 3);
    arc.arcTo(center.x() - 9, center.y() - 6, 18, 18, 180, -180);
    p.drawPath(arc);
    // 竖线
    p.drawLine(QPointF(center.x(), center.y() + 12), QPointF(center.x(), center.y() + 16));
    // 横线
    p.drawLine(QPointF(center.x() - 5, center.y() + 16), QPointF(center.x() + 5, center.y() + 16));

    // ── 文字气泡 ──────────────────────────────────────────────────────────
    if (!m_tip.isEmpty()) {
        p.setFont(QFont("Microsoft YaHei", 10));
        QFontMetrics fm(p.font());
        int tw = fm.horizontalAdvance(m_tip);
        int th = fm.height();

        int bubbleX = int(center.x()) + kIconR + 8;
        int bubbleY = int(center.y()) - th / 2 - 8;
        int bubbleW = tw + 20;
        int bubbleH = th + 16;

        // 气泡背景
        QColor bubbleBg = (m_state == StateWake)
                          ? QColor(40, 160, 60,  210)
                          : QColor(30, 30,  30,  190);
        p.setPen(Qt::NoPen);
        p.setBrush(bubbleBg);
        p.drawRoundedRect(bubbleX, bubbleY, bubbleW, bubbleH, 12, 12);

        // 气泡箭头（小三角）
        QPolygonF arrow;
        arrow << QPointF(bubbleX - 6, center.y())
              << QPointF(bubbleX,     center.y() - 6)
              << QPointF(bubbleX,     center.y() + 6);
        p.setBrush(bubbleBg);
        p.drawPolygon(arrow);

        // 文字
        p.setPen(QColor(255, 255, 255, 240));
        p.drawText(bubbleX + 10, bubbleY + (bubbleH + th) / 2 - 2, m_tip);
    }
}
