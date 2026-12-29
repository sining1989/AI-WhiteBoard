#include "WebPageWidget.h"
#include <QWebEngineView>
#include <QLineEdit>
#include <QToolBar>
#include <QToolButton>
#include <QTabWidget>
#include <QTabBar>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QAction>
#include <QColorDialog>
#include <QLabel>
#include <QPushButton>
#include <QApplication>
#include <QtMath>
#include <QKeyEvent>
#include <QFont>
#include <QTimer>

static void drawStrokeHelper(QPainter& painter,
    const WebAnnotationOverlay::Stroke& stroke);

// ============================================================
// WebScreenshotSelectOverlay
// ============================================================
WebScreenshotSelectOverlay::WebScreenshotSelectOverlay(QWidget* parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_TransparentForMouseEvents, false);
    setCursor(Qt::CrossCursor);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
}

void WebScreenshotSelectOverlay::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), QColor(0, 0, 0, 80));

    if (m_selecting || m_startPos != m_currentPos) {
        QRect sel = QRect(m_startPos, m_currentPos).normalized();
        if (sel.width() > 2 && sel.height() > 2) {
            p.setCompositionMode(QPainter::CompositionMode_Clear);
            p.fillRect(sel, Qt::transparent);
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);

            QPen borderPen(QColor(66, 133, 244), 2.0);
            p.setPen(borderPen);
            p.drawRect(sel);

            QPen handlePen(QColor(66, 133, 244), 3.0);
            p.setPen(handlePen);
            int hs = 10;
            p.drawLine(sel.topLeft(),     sel.topLeft()     + QPoint(hs, 0));
            p.drawLine(sel.topLeft(),     sel.topLeft()     + QPoint(0, hs));
            p.drawLine(sel.topRight(),    sel.topRight()    + QPoint(-hs, 0));
            p.drawLine(sel.topRight(),    sel.topRight()    + QPoint(0, hs));
            p.drawLine(sel.bottomLeft(),  sel.bottomLeft()  + QPoint(hs, 0));
            p.drawLine(sel.bottomLeft(),  sel.bottomLeft()  + QPoint(0, -hs));
            p.drawLine(sel.bottomRight(), sel.bottomRight() + QPoint(-hs, 0));
            p.drawLine(sel.bottomRight(), sel.bottomRight() + QPoint(0, -hs));

            QString sizeStr = QString("%1 x %2").arg(sel.width()).arg(sel.height());
            QFont font("Microsoft YaHei", 9);
            p.setFont(font);
            QRect labelRect(sel.left(), sel.top() - 22, 120, 18);
            if (labelRect.top() < 4) labelRect.moveTop(sel.bottom() + 4);
            p.fillRect(labelRect, QColor(66, 133, 244, 200));
            p.setPen(Qt::white);
            p.drawText(labelRect, Qt::AlignCenter, sizeStr);
        }
    }

    if (!m_selecting) {
        p.setPen(Qt::white);
        QFont hintFont("Microsoft YaHei", 12);
        p.setFont(hintFont);
        p.drawText(rect(), Qt::AlignTop | Qt::AlignHCenter | Qt::TextWordWrap,
                   "\n拖拽选取截图区域  |  ESC 取消");
    }
}

void WebScreenshotSelectOverlay::mousePressEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton) {
        m_selecting = true;
        m_startPos  = e->pos();
        m_currentPos = e->pos();
        update();
    }
}

void WebScreenshotSelectOverlay::mouseMoveEvent(QMouseEvent* e)
{
    if (m_selecting) {
        m_currentPos = e->pos();
        update();
    }
}

void WebScreenshotSelectOverlay::mouseReleaseEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton && m_selecting) {
        m_selecting = false;
        QRect sel = QRect(m_startPos, e->pos()).normalized();
        hide();
        if (sel.width() > 5 && sel.height() > 5) {
            emit regionSelected(sel);
        } else {
            emit cancelled();
        }
    }
}

void WebScreenshotSelectOverlay::keyPressEvent(QKeyEvent* e)
{
    if (e->key() == Qt::Key_Escape) {
        hide();
        m_selecting = false;
        emit cancelled();
    }
}

// ============================================================
// WebAnnotationOverlay
// ============================================================
WebAnnotationOverlay::WebAnnotationOverlay(QWidget* parent)
    : QWidget(parent)
    , m_mode(Mode_None)
    , m_color(Qt::red)
    , m_penWidth(3.0)
    , m_drawing(false)
{
    setAttribute(Qt::WA_TransparentForMouseEvents, false);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setMouseTracking(true);
}

void WebAnnotationOverlay::setMode(AnnotationMode mode)
{
    m_mode = mode;
    setAttribute(Qt::WA_TransparentForMouseEvents, mode == Mode_None);
    setCursor(mode == Mode_None ? Qt::ArrowCursor : Qt::CrossCursor);
}

void WebAnnotationOverlay::clearAnnotations()
{
    m_strokes.clear();
    update();
}

void WebAnnotationOverlay::undo()
{
    if (!m_strokes.isEmpty()) {
        m_strokes.removeLast();
        update();
    }
}

void WebAnnotationOverlay::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    for (const Stroke& stroke : m_strokes) {
        drawStrokeHelper(painter, stroke);
    }
    if (m_drawing) {
        drawStrokeHelper(painter, m_currentStroke);
    }
}

static void drawStrokeHelper(QPainter& painter,
    const WebAnnotationOverlay::Stroke& stroke)
{
    if (stroke.points.size() < 2) return;

    QPen pen(stroke.color, stroke.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    if (stroke.mode == WebAnnotationOverlay::Mode_Highlight) {
        QColor hc = stroke.color;
        hc.setAlpha(80);
        pen = QPen(hc, stroke.width * 3, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin);
    }
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    if (stroke.mode == WebAnnotationOverlay::Mode_Arrow && stroke.points.size() >= 2) {
        QPointF p1 = stroke.points.first();
        QPointF p2 = stroke.points.last();
        painter.drawLine(p1, p2);
        qreal angle = qAtan2(p2.y() - p1.y(), p2.x() - p1.x());
        qreal arrowLen = 15.0;
        qreal arrowAngle = 0.5;
        QPointF arrow1(p2.x() - arrowLen * qCos(angle - arrowAngle),
                       p2.y() - arrowLen * qSin(angle - arrowAngle));
        QPointF arrow2(p2.x() - arrowLen * qCos(angle + arrowAngle),
                       p2.y() - arrowLen * qSin(angle + arrowAngle));
        painter.drawLine(p2, arrow1);
        painter.drawLine(p2, arrow2);
        return;
    }

    QPainterPath path;
    path.moveTo(stroke.points.first());
    for (int i = 1; i < stroke.points.size(); ++i) {
        path.lineTo(stroke.points[i]);
    }
    painter.drawPath(path);
}

void WebAnnotationOverlay::mousePressEvent(QMouseEvent* event)
{
    if (m_mode == Mode_None) return;
    m_drawing = true;
    m_currentStroke.points.clear();
    m_currentStroke.points.append(event->pos());
    m_currentStroke.color = m_color;
    m_currentStroke.width = m_penWidth;
    m_currentStroke.mode  = m_mode;
}

void WebAnnotationOverlay::mouseMoveEvent(QMouseEvent* event)
{
    if (!m_drawing) return;
    m_currentStroke.points.append(event->pos());
    update();
}

void WebAnnotationOverlay::mouseReleaseEvent(QMouseEvent* event)
{
    if (!m_drawing) return;
    m_currentStroke.points.append(event->pos());
    m_strokes.append(m_currentStroke);
    m_currentStroke.points.clear();
    m_drawing = false;
    update();
}

// ============================================================
// WebTabPage - 懒加载 WebView
// ============================================================
WebTabPage::WebTabPage(QWidget* parent)
    : QWidget(parent)
{
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // URL 地址栏
    QWidget* urlRow = new QWidget(this);
    urlRow->setFixedHeight(38);
    urlRow->setStyleSheet("background:#f1f3f4;");
    QHBoxLayout* urlLayout = new QHBoxLayout(urlRow);
    urlLayout->setContentsMargins(6, 4, 6, 4);
    urlLayout->setSpacing(4);

    QPushButton* btnBack = new QPushButton("◀", urlRow);
    btnBack->setFixedSize(28, 28);
    btnBack->setStyleSheet("border:none;background:transparent;font-size:12px;");
    urlLayout->addWidget(btnBack);

    QPushButton* btnFwd = new QPushButton("▶", urlRow);
    btnFwd->setFixedSize(28, 28);
    btnFwd->setStyleSheet("border:none;background:transparent;font-size:12px;");
    urlLayout->addWidget(btnFwd);

    QPushButton* btnRefresh = new QPushButton("⟳", urlRow);
    btnRefresh->setFixedSize(28, 28);
    btnRefresh->setStyleSheet("border:none;background:transparent;font-size:14px;");
    urlLayout->addWidget(btnRefresh);

    m_urlBar = new QLineEdit(urlRow);
    m_urlBar->setPlaceholderText("输入网址，例如：https://www.baidu.com");
    m_urlBar->setStyleSheet(
        "border:1px solid #ddd;border-radius:14px;padding:2px 12px;"
        "background:white;font-size:13px;");
    urlLayout->addWidget(m_urlBar, 1);
    mainLayout->addWidget(urlRow);

    // 轻量占位 widget，延迟创建 QWebEngineView
    m_placeholder = new QWidget(this);
    m_placeholder->setStyleSheet("background:#ffffff;");
    m_placeholder->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    mainLayout->addWidget(m_placeholder, 1);

    // 导航按钮
    connect(btnBack, &QPushButton::clicked, [this]() {
        if (m_webView) m_webView->back();
    });
    connect(btnFwd, &QPushButton::clicked, [this]() {
        if (m_webView) m_webView->forward();
    });
    connect(btnRefresh, &QPushButton::clicked, [this]() {
        if (m_webView) m_webView->reload();
        else if (!m_pendingUrl.isEmpty()) loadUrl(m_pendingUrl);
    });
    connect(m_urlBar, &QLineEdit::returnPressed, this, &WebTabPage::onNavigate);
}

void WebTabPage::ensureWebView()
{
    if (m_webView) return;

    QVBoxLayout* mainLayout = qobject_cast<QVBoxLayout*>(layout());
    if (!mainLayout) return;

    // 替换占位 widget 为真正的 WebView + 标注层
    mainLayout->removeWidget(m_placeholder);
    delete m_placeholder;
    m_placeholder = nullptr;

    // ★ 用布局管理 WebView 确保自动撑满父容器
    QWidget* webContainer = new QWidget(this);
    webContainer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    // 容器使用无 margin 的布局管理 WebView
    QVBoxLayout* containerLayout = new QVBoxLayout(webContainer);
    containerLayout->setContentsMargins(0, 0, 0, 0);
    containerLayout->setSpacing(0);

    m_webView = new QWebEngineView(webContainer);
    m_webView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    // ★ overlay 不参与布局流，浮动叠加在 WebView 上方（由 resizeEvent 定位）
    m_overlay = new WebAnnotationOverlay(webContainer);
    m_overlay->setAttribute(Qt::WA_TransparentForMouseEvents, true);

    containerLayout->addWidget(m_webView, 1);   // 只有 WebView 参与布局

    mainLayout->addWidget(webContainer, 1);

    connect(m_webView, &QWebEngineView::loadFinished,
            this, &WebTabPage::onPageLoaded);
    connect(m_webView, &QWebEngineView::titleChanged,
            this, &WebTabPage::titleChanged);
    connect(m_webView, &QWebEngineView::urlChanged,
            this, [this](const QUrl& url) {
                m_urlBar->setText(url.toString());
                emit urlChanged(url.toString());
            });
}

QWebEngineView* WebTabPage::webView()
{
    ensureWebView();
    return m_webView;
}

void WebTabPage::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    // ★ WebView 已由布局自动撑满，这里只需定位浮动叠加的 overlay
    if (m_webView && m_overlay) {
        m_overlay->setGeometry(m_webView->geometry());
    }
}


void WebTabPage::loadUrl(const QString& url)
{
    QString full = url.trimmed();
    if (full.isEmpty()) full = "https://www.baidu.com";
    if (!full.startsWith("http://") && !full.startsWith("https://")
        && !full.startsWith("file://")) {
        full = "https://" + full;
    }
    m_pendingUrl = full;
    m_urlBar->setText(full);

    ensureWebView();
    m_webView->load(QUrl(full));
}

QString WebTabPage::currentUrl() const
{
    return m_webView ? m_webView->url().toString() : m_pendingUrl;
}

QString WebTabPage::pageTitle() const
{
    if (!m_webView) return m_pendingUrl.isEmpty() ? "新标签页" : "加载中...";
    QString t = m_webView->title();
    return t.isEmpty() ? "新标签页" : t;
}

void WebTabPage::onNavigate()
{
    loadUrl(m_urlBar->text());
}

void WebTabPage::onPageLoaded(bool ok)
{
    Q_UNUSED(ok);
    if (m_webView)
        m_urlBar->setText(m_webView->url().toString());
    if (m_overlay && m_webView)
        m_overlay->setGeometry(m_webView->geometry());
}

// ============================================================
// WebPageWidget
// ============================================================
WebPageWidget::WebPageWidget(QWidget* parent)
    : QWidget(parent)
    , m_annotating(false)
{
    // ★ 关键修复：让 WebPageWidget 在 QStackedWidget 中自动填满可用空间
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    setupUI();
    // 延迟创建首个标签页，让 UI 先显示出来再加载 WebView
    QTimer::singleShot(0, this, [this]() {
        addNewTab("https://www.baidu.com");
    });
}

void WebPageWidget::setupUI()
{
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    setupTopBar();
    mainLayout->addWidget(m_toolbar);

    m_tabWidget = new QTabWidget(this);
    m_tabWidget->setTabsClosable(true);
    m_tabWidget->setMovable(true);
    m_tabWidget->setDocumentMode(true);
    m_tabWidget->setStyleSheet(
        "QTabWidget::pane { border: none; margin: 0; }"
        "QTabBar::tab { min-width: 120px; max-width: 220px; height: 32px;"
        "  padding: 0 12px; padding-right: 4px;"
        "  border: none; border-right: 1px solid #ddd;"
        "  background: #f1f3f4; font-size: 12px; }"
        "QTabBar::tab:selected { background: #ffffff; border-bottom: 2px solid #1a73e8; }"
        "QTabBar::tab:hover { background: #e8eaed; }"
        "QTabBar::close-button { border: none; width: 16px; height: 16px; margin: 2px; }"
        "QTabBar::close-button:hover { background: rgba(0,0,0,0.1); border-radius: 8px; }"
    );

    // 新建标签按钮
    QWidget* cornerContainer = new QWidget(this);
    QHBoxLayout* cornerLayout = new QHBoxLayout(cornerContainer);
    cornerLayout->setContentsMargins(0, 0, 0, 0);
    cornerLayout->setSpacing(0);
    cornerLayout->addSpacing(40);
    QPushButton* newTabBtn = new QPushButton("+", this);
    newTabBtn->setFixedSize(36, 36);
    newTabBtn->setToolTip("新建标签页 (Ctrl+T)");
    newTabBtn->setStyleSheet(
        "QPushButton {"
        "  border: none;"
        "  background: transparent;"
        "  font-size: 22px;"
        "  font-weight: 900;"
        "  color: #4285f4;"
        "}"
        "QPushButton:hover {"
        "  background: rgba(66,133,244,0.12);"
        "  border-radius: 6px;"
        "  color: #1a73e8;"
        "}"
        "QPushButton:pressed {"
        "  background: rgba(66,133,244,0.25);"
        "  border-radius: 6px;"
        "}");
    cornerLayout->addWidget(newTabBtn);
    cornerLayout->addStretch();
    m_tabWidget->setCornerWidget(cornerContainer, Qt::TopRightCorner);
    connect(newTabBtn, &QPushButton::clicked, [this]() { addNewTab(); });

    connect(m_tabWidget, &QTabWidget::tabCloseRequested,
            this, &WebPageWidget::closeTab);
    connect(m_tabWidget, &QTabWidget::currentChanged,
            this, &WebPageWidget::onCurrentTabChanged);

    mainLayout->addWidget(m_tabWidget, 1);
}

void WebPageWidget::setupTopBar()
{
    m_toolbar = new QToolBar("网页标注", this);
    m_toolbar->setIconSize(QSize(22, 22));
    m_toolbar->setFixedHeight(50);
    m_toolbar->setStyleSheet(
        "QToolBar { background:#ffffff; border-bottom:1px solid #e2e6ea; spacing:4px; padding:4px 8px; }"
        "QToolButton { border-radius:5px; padding:4px 10px; font-size:13px; color:#3c4146; "
        "border:none; background:transparent; }"
        "QToolButton:hover { background:#f1f3f4; color:#4285f4; }"
        "QToolButton:checked { background:#e8f0fe; color:#1a73e8; }"
        "QToolButton:pressed { background:#d2e3fc; }"
        "QToolBar::separator { width:1px; background:#e2e6ea; margin:4px 2px; }");

    QAction* actBackWb = m_toolbar->addAction("⬅ 白板");
    actBackWb->setToolTip("返回白板视图");
    connect(actBackWb, &QAction::triggered, this, &WebPageWidget::returnToWhiteboardRequested);

    m_toolbar->addSeparator();

    // 缩放按钮组
    QWidget* zoomPanel = new QWidget(m_toolbar);
    zoomPanel->setStyleSheet("background: transparent;");
    QHBoxLayout* zl = new QHBoxLayout(zoomPanel);
    zl->setContentsMargins(0, 0, 0, 0);
    zl->setSpacing(2);

    auto makeZoomBtn = [&](const QString& icon, const QString& label, const QString& tip) -> QToolButton* {
        QToolButton* btn = new QToolButton(zoomPanel);
        btn->setText(QString("%1 %2").arg(icon, label));
        btn->setToolTip(tip);
        btn->setToolButtonStyle(Qt::ToolButtonTextOnly);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(
            "QToolButton { background:white; font-size:13px; "
            "color:#3c4146; padding:4px 10px; border-radius:4px; }"
            "QToolButton:hover { background:#f1f3f4; color:#4285f4; border-color:#4285f4; }"
            "QToolButton:pressed { background:#d2e3fc; border-color:#4285f4; }");
        return btn;
    };

    QToolButton* btnZoomIn = makeZoomBtn("+", "放大", "放大页面");
    connect(btnZoomIn, &QToolButton::clicked, this, &WebPageWidget::zoomIn);
    zl->addWidget(btnZoomIn);

    QToolButton* btnZoomOut = makeZoomBtn("−", "缩小", "缩小页面");
    connect(btnZoomOut, &QToolButton::clicked, this, &WebPageWidget::zoomOut);
    zl->addWidget(btnZoomOut);

    QToolButton* btnZoomReset = makeZoomBtn("⇲", "重置", "重置缩放");
    connect(btnZoomReset, &QToolButton::clicked, this, &WebPageWidget::zoomReset);
    zl->addWidget(btnZoomReset);

    m_toolbar->addWidget(zoomPanel);
    m_toolbar->addSeparator();

    QAction* actAnnotate = m_toolbar->addAction("✏️ 标注");
    actAnnotate->setCheckable(true);
    actAnnotate->setToolTip("切换标注模式");
    connect(actAnnotate, &QAction::toggled, this, &WebPageWidget::toggleAnnotationMode);

    QAction* actColor = m_toolbar->addAction("🎨 颜色");
    connect(actColor, &QAction::triggered, [this]() {
        WebTabPage* page = currentPage();
        if (!page) return;
        QColor c = QColorDialog::getColor(page->overlay()->m_color, this, "选择标注颜色");
        if (c.isValid()) setAnnotationColor(c);
    });

    m_toolbar->addSeparator();

    QAction* actPen = m_toolbar->addAction("📝 画笔");
    connect(actPen, &QAction::triggered, [this]() {
        WebTabPage* page = currentPage();
        if (page) page->overlay()->setMode(WebAnnotationOverlay::Mode_Pen);
    });

    QAction* actHighlight = m_toolbar->addAction("🖍 荧光笔");
    connect(actHighlight, &QAction::triggered, [this]() {
        WebTabPage* page = currentPage();
        if (page) page->overlay()->setMode(WebAnnotationOverlay::Mode_Highlight);
    });

    QAction* actArrow = m_toolbar->addAction("➡️ 箭头");
    connect(actArrow, &QAction::triggered, [this]() {
        WebTabPage* page = currentPage();
        if (page) page->overlay()->setMode(WebAnnotationOverlay::Mode_Arrow);
    });

    m_toolbar->addSeparator();

    QAction* actUndo = m_toolbar->addAction("↩️ 撤销");
    connect(actUndo, &QAction::triggered, this, &WebPageWidget::undoAnnotation);

    QAction* actClear = m_toolbar->addAction("🗑️ 清除");
    connect(actClear, &QAction::triggered, this, &WebPageWidget::clearAnnotations);

    QAction* actCapture = m_toolbar->addAction("📷 截图");
    connect(actCapture, &QAction::triggered, this, &WebPageWidget::startWebCapture);
}

void WebPageWidget::startWebCapture()
{
    WebTabPage* page = currentPage();
    if (!page) return;

    QWidget* webContainer = page->webView()->parentWidget();
    if (!webContainer) return;

    if (!m_captureOverlay) {
        m_captureOverlay = new WebScreenshotSelectOverlay(webContainer);
        connect(m_captureOverlay, &WebScreenshotSelectOverlay::regionSelected,
                this, &WebPageWidget::onWebRegionSelected);
        connect(m_captureOverlay, &WebScreenshotSelectOverlay::cancelled, this, [this]() {
            if (m_captureOverlay) m_captureOverlay->hide();
        });
    }

    m_captureOverlay->setParent(webContainer);
    m_captureOverlay->setGeometry(webContainer->rect());
    m_captureOverlay->raise();
    m_captureOverlay->show();
    m_captureOverlay->setFocus();
}

void WebPageWidget::onWebRegionSelected(const QRect& region)
{
    WebTabPage* page = currentPage();
    if (!page) return;

    QWidget* webContainer = page->webView()->parentWidget();
    if (!webContainer) return;

    if (m_captureOverlay) m_captureOverlay->hide();

    QPixmap webPixmap    = page->webView()->grab(region);
    QPixmap overlayPixmap = page->overlay()->grab(region);

    QPixmap combined(region.size());
    combined.fill(Qt::transparent);
    QPainter p(&combined);
    p.drawPixmap(0, 0, webPixmap);
    p.drawPixmap(0, 0, overlayPixmap);
    p.end();

    emit webpageScreenshotRequested(combined);
}

void WebPageWidget::addNewTab(const QString& url)
{
    WebTabPage* page = new WebTabPage(this);
    QString tabTitle = url.isEmpty() ? "新标签页" : "加载中...";
    int idx = m_tabWidget->addTab(page, tabTitle);
    m_tabWidget->setCurrentIndex(idx);

    connect(page, &WebTabPage::titleChanged, [this, page](const QString& title) {
        int i = m_tabWidget->indexOf(page);
        if (i >= 0) {
            QString t = title.left(20) + (title.length() > 20 ? "…" : "");
            m_tabWidget->setTabText(i, t.isEmpty() ? "新标签页" : t);
        }
    });

    if (!url.isEmpty()) {
        page->loadUrl(url);
    }
}

void WebPageWidget::closeTab(int index)
{
    if (m_tabWidget->count() <= 1) {
        WebTabPage* page = qobject_cast<WebTabPage*>(m_tabWidget->widget(0));
        if (page) page->loadUrl("about:blank");
        return;
    }
    QWidget* w = m_tabWidget->widget(index);
    m_tabWidget->removeTab(index);
    w->deleteLater();
}

void WebPageWidget::onCurrentTabChanged(int /*index*/)
{
    m_annotating = false;
}

void WebPageWidget::loadUrl(const QString& url)
{
    WebTabPage* page = currentPage();
    if (page) page->loadUrl(url);
}

void WebPageWidget::openInNewTab(const QString& url)
{
    addNewTab(url);
}

void WebPageWidget::toggleAnnotationMode(bool enabled)
{
    m_annotating = enabled;
    WebTabPage* page = currentPage();
    if (page) {
        page->overlay()->setMode(
            enabled ? WebAnnotationOverlay::Mode_Pen
                    : WebAnnotationOverlay::Mode_None);
    }
}

void WebPageWidget::setAnnotationColor(const QColor& color)
{
    WebTabPage* page = currentPage();
    if (page) page->overlay()->setColor(color);
}

void WebPageWidget::clearAnnotations()
{
    WebTabPage* page = currentPage();
    if (page) page->overlay()->clearAnnotations();
}

void WebPageWidget::undoAnnotation()
{
    WebTabPage* page = currentPage();
    if (page) page->overlay()->undo();
}

WebTabPage* WebPageWidget::currentPage() const
{
    return qobject_cast<WebTabPage*>(m_tabWidget->currentWidget());
}

static const qreal ZOOM_STEP = 1.2;
static const qreal ZOOM_MIN  = 0.25;
static const qreal ZOOM_MAX  = 4.0;

void WebPageWidget::zoomIn()
{
    WebTabPage* page = currentPage();
    if (!page) return;
    qreal factor = page->webView()->zoomFactor();
    factor = qBound(ZOOM_MIN, factor * ZOOM_STEP, ZOOM_MAX);
    page->webView()->setZoomFactor(factor);
}

void WebPageWidget::zoomOut()
{
    WebTabPage* page = currentPage();
    if (!page) return;
    qreal factor = page->webView()->zoomFactor();
    factor = qBound(ZOOM_MIN, factor / ZOOM_STEP, ZOOM_MAX);
    page->webView()->setZoomFactor(factor);
}

void WebPageWidget::zoomReset()
{
    WebTabPage* page = currentPage();
    if (!page) return;
    page->webView()->setZoomFactor(1.0);
}
