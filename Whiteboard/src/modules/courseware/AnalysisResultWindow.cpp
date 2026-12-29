#include "AnalysisResultWindow.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QScrollBar>
#include <QPushButton>
#include <QSizeGrip>
#include <QApplication>
#include <QClipboard>
#include <QGuiApplication>
#include <QScreen>
#include <QTextDocument>

#include "core/Logger.h"

// ============================================================
// AnalysisResultWindow 实现
// ============================================================
AnalysisResultWindow::AnalysisResultWindow(QWidget* parent)
    : QWidget(parent)
{
    // ── 顶层工具窗口：系统标题栏（拖动 + 关闭）+ 可拖边框缩放 ──
    setWindowFlags(Qt::Tool |
                   Qt::WindowTitleHint |
                   Qt::WindowSystemMenuHint |
                   Qt::WindowCloseButtonHint);
    setWindowTitle(QStringLiteral("解析结果"));
    // 关闭窗口不能触发整个程序退出（主窗口仍在）
    setAttribute(Qt::WA_QuitOnClose, false);
    setMinimumSize(320, 240);
    resize(430, 520);

    QVBoxLayout* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 10, 12, 10);
    root->setSpacing(8);

    // ── 标题行 ──────────────────────────────────────────────
    m_titleLabel = new QLabel(QStringLiteral("🧮 解析结果"), this);
    m_titleLabel->setStyleSheet(
        "color:#1a73e8; font-size:14px; font-weight:bold; background:transparent;");
    root->addWidget(m_titleLabel);

    // ── 状态行 ──────────────────────────────────────────────
    m_statusLabel = new QLabel(QStringLiteral("等待解析"), this);
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setStyleSheet("color:#5f6368; font-size:12px; background:transparent;");
    root->addWidget(m_statusLabel);

    // ── 正文（滚动区：长内容不再顶出屏幕）────────────────────
    m_bodyLabel = new QLabel(this);
    m_bodyLabel->setWordWrap(true);
    m_bodyLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_bodyLabel->setTextInteractionFlags(
        Qt::TextSelectableByMouse | Qt::LinksAccessibleByMouse);
    m_bodyLabel->setOpenExternalLinks(true);   // http(s) 外链走系统浏览器
    m_bodyLabel->setStyleSheet(
        "QLabel { color:#333; font-size:13px; padding:12px; background:#ffffff;"
        "border:1px solid #e2e6ea; border-radius:8px; }");

    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setStyleSheet("QScrollArea { background:transparent; }");
    m_scroll->setWidget(m_bodyLabel);
    root->addWidget(m_scroll, 1);

    // ── 底部按钮行 + 右下角缩放手柄 ─────────────────────────
    QHBoxLayout* bottom = new QHBoxLayout();
    bottom->setSpacing(8);

    m_copyBtn = new QPushButton(QStringLiteral("📋 复制结果"), this);
    m_copyBtn->setCursor(Qt::PointingHandCursor);
    m_copyBtn->setToolTip(QStringLiteral("把当前结果正文复制到剪贴板"));
    m_copyBtn->setStyleSheet(
        "QPushButton { background:#ffffff; color:#1a73e8; border:1px solid #d2e3fc;"
        "border-radius:6px; padding:6px 14px; font-size:12px; }"
        "QPushButton:hover { background:#f1f6ff; }");
    connect(m_copyBtn, &QPushButton::clicked, this, &AnalysisResultWindow::onCopyClicked);
    bottom->addWidget(m_copyBtn);

    bottom->addStretch(1);

    m_closeBtn = new QPushButton(QStringLiteral("关闭"), this);
    m_closeBtn->setCursor(Qt::PointingHandCursor);
    m_closeBtn->setStyleSheet(
        "QPushButton { background:#1a73e8; color:#ffffff; border:none;"
        "border-radius:6px; padding:6px 18px; font-size:12px; font-weight:bold; }"
        "QPushButton:hover { background:#1765cc; }");
    connect(m_closeBtn, &QPushButton::clicked, this, &QWidget::close);
    bottom->addWidget(m_closeBtn);

    // 右下角缩放手柄（顶层窗口 → QSizeGrip 正常工作）
    m_grip = new QSizeGrip(this);
    m_grip->setFixedSize(16, 16);
    m_grip->setToolTip(QStringLiteral("拖动可缩放窗口"));
    bottom->addWidget(m_grip, 0, Qt::AlignBottom | Qt::AlignRight);

    root->addLayout(bottom);
}

void AnalysisResultWindow::setResult(const QString& title,
                                     const QString& text,
                                     bool richText)
{
    if (!title.isEmpty()) {
        m_titleLabel->setText(title);
        setWindowTitle(title);          // 同步到系统标题栏
    }
    m_bodyLabel->setTextFormat(richText ? Qt::RichText : Qt::AutoText);
    m_bodyLabel->setText(text);

    // 每次换内容把滚动条拉回顶部
    if (m_scroll && m_scroll->verticalScrollBar()) {
        m_scroll->verticalScrollBar()->setValue(0);
    }

    LOG_INFO(QString("解析浮窗：更新结果（%1 字符，%2）")
             .arg(text.length())
             .arg(richText ? "富文本" : "纯文本"));
}

void AnalysisResultWindow::setStatusText(const QString& text, const QString& color)
{
    m_statusLabel->setText(text);
    m_statusLabel->setStyleSheet(
        QString("color:%1; font-size:12px; background:transparent;").arg(color));
}

void AnalysisResultWindow::popupAtRightOf(QWidget* anchor)
{
    // 首次弹出给一个舒服的默认尺寸；用户调过大小后尊重用户的选择
    QSize sz = size();
    if (!isVisible() || sz.width() < minimumWidth()) {
        sz = QSize(430, 520);
    }

    if (anchor) {
        const QRect a(anchor->mapToGlobal(QPoint(0, 0)), anchor->size());

        // 高度不超过 anchor 的可视高度（留出上下边距）
        const int maxH = qMax(minimumHeight(), a.height() - 120);
        if (sz.height() > maxH) sz.setHeight(maxH);

        int x = a.right() - sz.width() - 24;          // 靠右侧，留 24px 边距
        int y = a.top() + 60;

        // 屏幕范围内约束（多显示器时用 anchor 所在屏幕）
        QScreen* scr = QGuiApplication::screenAt(a.center());
        if (!scr) scr = QGuiApplication::primaryScreen();
        if (scr) {
            const QRect av = scr->availableGeometry();
            x = qBound(av.left() + 8, x, qMax(av.left() + 8, av.right() - sz.width() - 8));
            y = qBound(av.top()  + 8, y, qMax(av.top()  + 8, av.bottom() - sz.height() - 8));
        }
        setGeometry(x, y, sz.width(), sz.height());
    }

    show();
    raise();
    activateWindow();
}

void AnalysisResultWindow::onCopyClicked()
{
    QString text = m_bodyLabel->text();
    // 富文本 → 转成纯文本再进剪贴板（粘贴到聊天窗口时不会带一堆标签）
    if (m_bodyLabel->textFormat() == Qt::RichText) {
        QTextDocument doc;
        doc.setHtml(text);
        text = doc.toPlainText();
    }
    QApplication::clipboard()->setText(text);
    setStatusText(QStringLiteral("📋 已复制到剪贴板"), "#188038");
}
