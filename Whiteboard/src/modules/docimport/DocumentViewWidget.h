#pragma once
#include <QWidget>
#include <QLabel>
#include <QScrollBar>
#include <QScrollArea>
#include <QToolBar>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QAction>
#include <QApplication>
#include <QWheelEvent>
#include <QPixmap>
#include <QList>
#include <QPainter>
#include <QPainterPath>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QSplitter>
#include <QMenu>
#include <QInputDialog>
#include <QFileDialog>
#include <QMessageBox>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QPropertyAnimation>
#include <QDateTime>
#include <QSpinBox>
#include <QLineEdit>
#include <QTabWidget>
#include <QToolButton>
#include <QStackedWidget>
#include <QColorDialog>
#include <QColor>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QPointer>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
// 视频
#include <QMediaPlayer>
#include <QVideoWidget>
#include <QSlider>
// WebEngine（保留以兼容潜在使用，PDF 渲染已改为 Poppler pdftoppm）
#include <QWebEngineView>
#include <QWebEngineSettings>
#include <QCoreApplication>
#include <QTemporaryDir>
// FFmpeg 视频播放 widget
#include "FfmpegVideoWidget.h"
// 进程（用于 PPT 转换）
#include <QProcess>
// 系统文件图标（任务9 Round2 任务7：PDF 列表使用系统图标）
#include <QFileIconProvider>
// FlatButton 统一风格按钮（任务9 Round2 任务8：文档/课件视图缩放按钮统一样式）
#include "ui/ToolBar.h"

// ============================================================
// 统一工具栏样式常量（与主工具栏 ToolBar 风格完全一致）
// ============================================================
namespace DocViewStyle {
    // 主工具栏样式：白底、Google Blue accent #4285f4
    static const char* TOOLBAR_QSS =
        "QToolBar { background:#ffffff; border-bottom:1px solid #e2e6ea; spacing:2px; padding:3px 8px; }"
        "QToolButton { border-radius:5px; padding:4px 8px; font-size:13px; color:#3c4146; "
        "border:none; background:transparent; min-height:32px; }"
        "QToolButton:hover { background:#f1f3f4; color:#4285f4; }"
        "QToolButton:checked { background:#e8f0fe; color:#1a73e8; }"
        "QToolButton:pressed { background:#d2e3fc; }"
        "QToolBar::separator { width:1px; background:#e2e6ea; margin:4px 2px; }";

    // 左侧面板背景
    static const char* LEFT_PANEL_BG = "background:#fafafa;";
    // 头部栏
    static const char* HEADER_BG =
        "background:#f0f2f5; border-bottom:1px solid #e0e0e0;";
    // 小图标按钮（头部）
    static const char* SMALL_BTN_QSS =
        "QPushButton { border:none; background:transparent; font-size:14px; border-radius:4px; "
        "min-width:28px; min-height:28px; }"
        "QPushButton:hover { background:#e3f2fd; }"
        "QPushButton:pressed { background:#bbdefb; }";
    // 收缩按钮
    static const char* COLLAPSE_BTN_QSS =
        "QToolButton { border:none; background:rgba(66,133,244,12); border-radius:0; }"
        "QToolButton:hover { background:rgba(66,133,244,25); }"
        "QToolButton:pressed { background:rgba(66,133,244,50); }";
    // 翻页按钮（内嵌在预览区）
    static const char* NAV_BTN_QSS =
        "QPushButton { background:rgba(66,133,244,200); color:white; border:none; border-radius:20px; "
        "font-size:16px; font-weight:bold; }"
        "QPushButton:hover { background:rgba(66,133,244,240); }"
        "QPushButton:disabled { background:rgba(180,180,180,120); }";
    // 视频控制按钮
    static const char* VIDEO_BTN_QSS =
        "QPushButton { background:rgba(30,30,30,180); color:white; border:none; border-radius:5px; "
        "font-size:13px; padding:4px 10px; }"
        "QPushButton:hover { background:rgba(66,133,244,200); }"
        "QPushButton:disabled { background:rgba(80,80,80,120); color:#aaa; }";
}

// ============================================================
// DocAnnotationOverlay - 文档标注覆盖层（复用网页标注逻辑）
// ============================================================
class DocAnnotationOverlay : public QWidget
{
    Q_OBJECT
public:
    enum AnnotationMode {
        Mode_None,
        Mode_Pen,
        Mode_Highlight,
        Mode_Arrow,
        Mode_Eraser
    };

    explicit DocAnnotationOverlay(QWidget* parent = nullptr);

    void setMode(AnnotationMode mode);
    AnnotationMode mode() const { return m_mode; }
    void setColor(const QColor& c) { m_color = c; update(); }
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

    AnnotationMode      m_mode   = Mode_None;
    QColor              m_color  = QColor(255, 60, 60);
    qreal               m_penWidth = 3.0;
    bool                m_drawing = false;
    QList<Stroke>       m_strokes;
    Stroke              m_currentStroke;

    // 绘制底图：所有笔画和橡皮擦都先画到这个 pixmap，paintEvent 只负责呈现
    // 橡皮擦用 CompositionMode_Clear 直接清除像素，实现真正的擦除效果
    QPixmap m_drawingPixmap;

    // 橡皮擦大小档位（3档，与网页视图标注一致）
    static const int kEraserSizes[3];  // {20, 40, 60}
    int       m_eraserSizeIdx = 1;          // 默认第2档(40px)
    int       eraserSize() const { return kEraserSizes[m_eraserSizeIdx]; }
    void      setEraserSize(int idx) { if (idx >= 0 && idx < 3) m_eraserSizeIdx = idx; }
};

// ============================================================
// ZoomableLabel - 支持滚轮缩放的页面显示标签
// ============================================================
class ZoomableLabel : public QLabel
{
    Q_OBJECT
public:
    explicit ZoomableLabel(QWidget* parent = nullptr)
        : QLabel(parent), m_zoomFactor(1.0), m_panning(false) {
        setAlignment(Qt::AlignCenter);
        setScaledContents(false);
        setMinimumSize(100, 100);
        setMouseTracking(true);
    }

    void setPixmapScaled(const QPixmap& pixmap) {
        m_originalPixmap = pixmap;
        updateScaledPixmap();
    }

    qreal zoomFactor() const { return m_zoomFactor; }

    void setZoom(qreal factor) {
        m_zoomFactor = qBound(0.1, factor, 5.0);
        updateScaledPixmap();
    }

    void zoomIn()    { setZoom(m_zoomFactor * 1.2); }
    void zoomOut()   { setZoom(m_zoomFactor / 1.2); }
    void zoomReset() { setZoom(1.0); }

    // 拖拽支持：导出当前 pixmap为拖拽数据
    void enableDragOut(bool enable) { m_dragEnabled = enable; }
    bool dragOutEnabled() const { return m_dragEnabled; }

signals:
    void dragPageRequested(const QPixmap& page);  // 请求将当前页拖入白板

protected:
    void wheelEvent(QWheelEvent* event) override {
        if (event->modifiers() & Qt::ControlModifier) {
            if (event->angleDelta().y() > 0) zoomIn();
            else zoomOut();
            event->accept();
        } else {
            QLabel::wheelEvent(event);
        }
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() == Qt::MiddleButton) {
            // 中键拖拽平移
            m_panning = true;
            m_panStartPos = event->pos();
            setCursor(Qt::ClosedHandCursor);
            event->accept();
        } else if (event->button() == Qt::LeftButton && m_dragEnabled) {
            // 左键拖拽：导出图片到白板
            if (!m_originalPixmap.isNull()) {
                event->accept();
                emit dragPageRequested(m_originalPixmap);
            }
        } else {
            QLabel::mousePressEvent(event);
        }
    }

    void mouseMoveEvent(QMouseEvent* event) override {
        if (m_panning) {
            QPoint delta = event->pos() - m_panStartPos;
            m_panStartPos = event->pos();
            if (parentWidget() && parentWidget()->inherits("QScrollArea")) {
                QScrollArea* sa = qobject_cast<QScrollArea*>(parentWidget());
                if (sa) {
                    sa->horizontalScrollBar()->setValue(sa->horizontalScrollBar()->value() - delta.x());
                    sa->verticalScrollBar()->setValue(sa->verticalScrollBar()->value() - delta.y());
                }
            }
            event->accept();
        } else {
            QLabel::mouseMoveEvent(event);
        }
    }

    void mouseReleaseEvent(QMouseEvent* event) override {
        if (event->button() == Qt::MiddleButton) {
            m_panning = false;
            setCursor(Qt::ArrowCursor);
            event->accept();
        } else {
            QLabel::mouseReleaseEvent(event);
        }
    }

private:
    void updateScaledPixmap() {
        if (m_originalPixmap.isNull()) {
            QLabel::setPixmap(QPixmap());
            return;
        }
        QSize scaledSize = m_originalPixmap.size() * m_zoomFactor;
        QLabel::setPixmap(m_originalPixmap.scaled(scaledSize, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        setFixedSize(scaledSize);
    }

    QPixmap m_originalPixmap;
    qreal   m_zoomFactor;
    bool     m_panning;
    QPoint   m_panStartPos;
    bool     m_dragEnabled = false;
};

// ============================================================
// DocumentViewWidget - 文档/视频/PDF 查看组件
// 左侧文件管理面板（可收缩）+ 右侧预览区（图片/视频/PDF）
// 支持：标注层、时间排序、删除列表、内嵌翻页按钮、收缩动画
// ============================================================
class DocumentViewWidget : public QWidget
{
    Q_OBJECT
public:
    explicit DocumentViewWidget(QWidget* parent = nullptr);

    // 加载文档页面图像
    void loadPages(const QList<QPixmap>& pages);

    // 加载指定文件到文件树并预览
    void openFile(const QString& filePath);

    // 获取当前页面索引
    int currentPageIndex() const { return m_currentPage; }

    // 获取总页数
    int totalPages() const { return m_pages.size(); }

signals:
    void returnToWhiteboardRequested();
    void openInWhiteboardRequested(const QString& filePath);
    void insertPageToWhiteboardRequested(const QPixmap& page);
    void screenshotRequested();  // 截图请求（与 FloatingToolBar 截图行为一致）

public slots:
    void prevPage();
    void nextPage();
    void goToPage(int page);
    void zoomIn();
    void zoomOut();
    void zoomReset();
    void toggleLeftPanel();

private slots:
    void onTreeItemSelectionChanged();
    void onTreeContextMenu(const QPoint& pos);
    void onDeletedTreeContextMenu(const QPoint& pos);

    void onNewDocument();
    void onNewFolder();
    void onImportFile();
    void onRenameItem();
    void onDeleteItem();
    void onRestoreItem();
    void onPermanentDeleteItem();
    void onOpenInWhiteboard();
    void onAddFiles();
    void onSortByTime();
    void onSortByName();

    // 标注工具槽
    void toggleAnnotationMode(bool enabled);
    void onAnnotateColor();
    void onAnnotatePen();
    void onAnnotateHighlight();
    void onAnnotateArrow();
    void onAnnotateUndo();
    void onAnnotateClear();
    void onAnnotateScreenshot();

    // 检查作业槽
    void onCheckHomework();
    void onCheckHomeworkResult(const QString& result, bool success);

    // 视频控制
    void onVideoPositionChanged(qint64 pos);
    void onVideoDurationChanged(qint64 dur);
    void onVideoStateChanged(QMediaPlayer::State state);

private:
    void setupUI();
    void setupTopBar();
    void setupAnnotationTools();    // 顶部工具栏标注工具段
    void setupLeftPanel();

protected:
    bool eventFilter(QObject* obj, QEvent* event) override;
    void setupRightPanel();
    void updatePageDisplay();
    void updateNavButtons();

    // 显示模式切换
    void showImageMode();
    void showVideoMode(const QString& filePath);
    void showPdfMode(const QString& filePath);
    void showPptMode(const QString& filePath);   // PPT/PPTX 展示（任务8）

    QTreeWidgetItem* addFileToTree(const QString& filePath,
                                   QTreeWidgetItem* parent = nullptr,
                                   const QDateTime& addTime = QDateTime::currentDateTime());
    QString selectedFilePath() const;
    void    loadItemFile(QTreeWidgetItem* item);
    void    resortFileTree(bool byTime);

    // 工具函数
    static QPushButton* makeSmallBtn(const QString& icon, const QString& tip, QWidget* parent);
    static QPushButton* makeNavBtn(const QString& text, QWidget* parent);

    // ---- UI 组件 ----
    QToolBar*      m_toolbar;

    // 标注工具 actions
    QAction*       m_actAnnotateToggle    = nullptr;  // 标注模式切换（与网页视图一致）
    QAction*       m_actAnnotatePen       = nullptr;
    QAction*       m_actAnnotateHighlight = nullptr;
    QAction*       m_actAnnotateArrow     = nullptr;
    bool           m_annotating           = false;    // 当前是否处于标注模式

    // 左侧可收缩面板
    QWidget*       m_leftPanel;
    int            m_leftPanelWidth;
    bool           m_leftCollapsed;
    QPropertyAnimation* m_collapseAnim;

    // 左侧内容
    QTabWidget*    m_leftTabs;
    QTreeWidget*   m_fileTree;
    QTreeWidget*   m_deletedTree;
    QLabel*        m_sortLabel;

    // 收缩按钮
    QToolButton*   m_collapseBtn;

    // 右侧预览面板（QStackedWidget：图片/视频/PDF三种模式）
    QWidget*       m_rightPanel = nullptr;
    QStackedWidget* m_previewStack = nullptr;

    // ---- 图片模式 ----
    QWidget*       m_imageMode = nullptr;
    QScrollArea*   m_scrollArea = nullptr;
    ZoomableLabel* m_pageLabel = nullptr;
    QPushButton*   m_prevBtn = nullptr;
    QPushButton*   m_nextBtn = nullptr;
    // 标注覆盖层
    DocAnnotationOverlay* m_annotOverlay = nullptr;

    // ---- 视频模式 ----
    QWidget*       m_videoMode = nullptr;
    FfmpegVideoWidget* m_ffmpegPlayer = nullptr;  // FFmpeg 视频播放 widget
    // 保留 QMediaPlayer 作为备用（格式兜底）
    QWidget*       m_videoContainer = nullptr;  // 兼容旧代码（实际不再使用 ffplay）
    QVideoWidget*  m_videoWidget = nullptr;
    QMediaPlayer*  m_mediaPlayer = nullptr;
    QPushButton*   m_playPauseBtn = nullptr;
    QPushButton*   m_stopBtn = nullptr;
    QSlider*       m_videoSlider = nullptr;
    QLabel*        m_videoTimeLabel = nullptr;
    QString        m_currentVideoPath;
    bool           m_usingFfplay = false;   // 保留字段，值恒为 false
    QProcess*      m_ffplayProcess = nullptr;
    void*          m_ffplayHwnd = nullptr;

    // 查找 ffplay 可执行文件路径（保留以兼容 DocumentImporter）
    static QString findFfplay();
    // ffplay 相关方法（保留声明，实现为空或直接 return）
    void startFfplayEmbed(const QString& videoPath);
    void tryEmbedFfplayWindow();
    void killFfplayProcess();
    void seekFfplay(qint64 positionMs);
    void onFfplayPosTick();
    QTimer*  m_ffplayPosTimer = nullptr;
    qint64   m_ffplayStartTime = 0;
    qint64   m_ffplaySeekOffset = 0;
    qint64   m_ffplayDuration = 0;

    // ---- PDF 模式 ----
    QWidget*       m_pdfMode = nullptr;
    QWebEngineView* m_pdfView = nullptr;

    // ---- PPT 异步转换 ----
    QProcess*      m_pptConvertProcess = nullptr;   // PPT 转换进程（异步）
    QString        m_pptOutputDir;                   // PPT 转换输出目录
    QString        m_pptFileName;                    // 当前转换的文件名
    QString        m_pptAbsPath;                     // 当前转换的绝对路径
    void startPptLibreOfficeFallback();              // LibreOffice 备选方案
    void showPptFallbackPage();                      // 两种方案都失败时的回退页面

    // ---- 页码等 ----
    QLabel*        m_pageInfoLabel;

    // ---- 数据 ----
    QList<QPixmap> m_pages;
    int            m_currentPage;
    qreal          m_zoomFactor;
    QString        m_currentFilePath;
    bool           m_sortByTime;

    QTreeWidgetItem* m_rootItem;
    QTreeWidgetItem* m_deletedRootItem;

    // ---- 检查作业相关 ----
    QNetworkAccessManager* m_netManager = nullptr;
    QString                m_aiApiKey;     // 大模型 API Key
    QString                m_aiBaseUrl;    // API Base URL
    QString                m_aiModelId = "kimi";  // 选中的模型: kimi/deepseek/qwen/doubao
    bool                   m_checkingHomework = false;
    QDialog*               m_homeworkDialog = nullptr;  // 结果对话框引用（弱）
    void submitHomeworkToAI(const QPixmap& snapshot, const QString& subject);
    QPixmap captureCurrentPage() const;
};
