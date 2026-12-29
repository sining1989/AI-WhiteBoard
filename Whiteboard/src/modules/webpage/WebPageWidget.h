#pragma once
#include <QWidget>
#include <QColor>
#include <QPointF>
#include <QList>
#include <QPainterPath>

class QWebEngineView;
class QLineEdit;
class QToolBar;
class QTabWidget;
class QVBoxLayout;
class QPushButton;

// ============================================================
// 网页打开 + 标注层（多标签浏览）
// ============================================================

// 标注覆盖层 - 透明浮层，捕捉鼠标进行标注
class WebAnnotationOverlay : public QWidget
{
    Q_OBJECT
public:
    enum AnnotationMode {
        Mode_None,
        Mode_Pen,
        Mode_Highlight,
        Mode_Arrow,
        Mode_Text
    };

    explicit WebAnnotationOverlay(QWidget* parent = nullptr);

    void setMode(AnnotationMode mode);
    AnnotationMode mode() const { return m_mode; }
    void setColor(const QColor& c) { m_color = c; }
    void setPenWidth(qreal w) { m_penWidth = w; }
    void clearAnnotations();
    void undo();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

public:
    struct Stroke {
        QList<QPointF> points;
        QColor         color;
        qreal          width;
        AnnotationMode mode;
    };

    AnnotationMode      m_mode;
    QColor              m_color;
    qreal               m_penWidth;
    bool                m_drawing;
    QList<Stroke>       m_strokes;
    Stroke              m_currentStroke;
};

// 单个标签页内容（WebView + URL栏 + 标注层）
class WebTabPage : public QWidget
{
    Q_OBJECT
public:
    explicit WebTabPage(QWidget* parent = nullptr);

    QWebEngineView*       webView();
    WebAnnotationOverlay* overlay()   const { return m_overlay; }
    QLineEdit*            urlBar()    const { return m_urlBar; }

    void loadUrl(const QString& url);
    QString currentUrl() const;
    QString pageTitle() const;

signals:
    void titleChanged(const QString& title);
    void urlChanged(const QString& url);

private slots:
    void onNavigate();
    void onPageLoaded(bool ok);

protected:
    void resizeEvent(QResizeEvent* e) override;

private:
    void ensureWebView();

    QWebEngineView*         m_webView     = nullptr;
    WebAnnotationOverlay*   m_overlay     = nullptr;
    QLineEdit*              m_urlBar      = nullptr;
    QWidget*                m_placeholder = nullptr;
    QString                 m_pendingUrl;
};

// 网页截图框选覆盖层
class WebScreenshotSelectOverlay : public QWidget
{
    Q_OBJECT
public:
    explicit WebScreenshotSelectOverlay(QWidget* parent = nullptr);

signals:
    void regionSelected(const QRect& region);
    void cancelled();

protected:
    void paintEvent(QPaintEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;

private:
    bool   m_selecting = false;
    QPoint m_startPos;
    QPoint m_currentPos;
};

// 主网页标注窗口（多标签浏览器）
class WebPageWidget : public QWidget
{
    Q_OBJECT
public:
    explicit WebPageWidget(QWidget* parent = nullptr);

    void loadUrl(const QString& url);
    void openInNewTab(const QString& url);

signals:
    void returnToWhiteboardRequested();
    void webpageScreenshotRequested(const QPixmap& combinedPixmap);

public slots:
    void addNewTab(const QString& url = QString());
    void closeTab(int index);
    void toggleAnnotationMode(bool enabled);
    void setAnnotationColor(const QColor& color);
    void clearAnnotations();
    void undoAnnotation();
    void startWebCapture();
    void zoomIn();
    void zoomOut();
    void zoomReset();

private slots:
    void onCurrentTabChanged(int index);
    void onWebRegionSelected(const QRect& region);

private:
    void setupUI();
    void setupTopBar();

    QTabWidget*   m_tabWidget;
    QToolBar*     m_toolbar;
    bool          m_annotating;
    WebScreenshotSelectOverlay* m_captureOverlay = nullptr;

    WebTabPage* currentPage() const;
};
