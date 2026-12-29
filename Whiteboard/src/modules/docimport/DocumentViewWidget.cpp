#include "DocumentViewWidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QToolBar>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <windows.h>  // ffplay 窗口嵌入需要 SetParent/EnumWindows
#include <QBuffer>
#include <QComboBox>
#include <QWheelEvent>
#include <QPainter>
#include <QFileInfo>
#include <QDir>
#include <QMimeData>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QInputDialog>
#include <QFileDialog>
#include <QMessageBox>
#include <QStandardPaths>
#include <QMenu>
#include <QToolButton>
#include <QTimer>
#include <QTextEdit>
#include <QGridLayout>
#include <QLineEdit>
#include <QResizeEvent>
#include <QSortFilterProxyModel>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QTextCodec>
#include <QHash>
// 任务18：豆包（火山方舟）调用统一走 WBSettings 配置 + WinHTTP 后端（无需 OpenSSL）
#include "core/WBSettings.h"
#include "core/HttpClient.h"
#include "core/Logger.h"
#include <cmath>
#include <QtMath>
#include <QTime>

// ============================================================
// DocAnnotationOverlay 橡皮擦大小档位定义（3档）
// ============================================================
const int DocAnnotationOverlay::kEraserSizes[3] = {20, 40, 60};

// Poppler C++ API 头文件已移除（vcpkg Release CRT 与 Debug 应用不兼容）
// PDF 渲染改用 pdftoppm.exe 外部进程，无 CRT 混用风险

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include <QHeaderView>
#include <QFrame>

// ============================================================
// 辅助：创建小图标按钮
// ============================================================
QPushButton* DocumentViewWidget::makeSmallBtn(const QString& icon,
                                               const QString& tip,
                                               QWidget* parent)
{
    QPushButton* btn = new QPushButton(icon, parent);
    btn->setFixedSize(28, 28);
    btn->setToolTip(tip);
    btn->setStyleSheet(DocViewStyle::SMALL_BTN_QSS);
    return btn;
}

QPushButton* DocumentViewWidget::makeNavBtn(const QString& text, QWidget* parent)
{
    QPushButton* btn = new QPushButton(text, parent);
    btn->setFixedSize(40, 40);
    btn->setStyleSheet(DocViewStyle::NAV_BTN_QSS);
    btn->setCursor(Qt::PointingHandCursor);
    return btn;
}

// ============================================================
// DocumentViewWidget
// ============================================================
DocumentViewWidget::DocumentViewWidget(QWidget* parent)
    : QWidget(parent)
    , m_currentPage(0)
    , m_zoomFactor(1.0)
    , m_rootItem(nullptr)
    , m_deletedRootItem(nullptr)
    , m_leftCollapsed(false)
    , m_leftPanelWidth(260)
    , m_sortByTime(true)
    , m_collapseAnim(nullptr)
    , m_collapseBtn(nullptr)
{
    setupUI();
}

void DocumentViewWidget::setupUI()
{
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // 顶部工具栏
    setupTopBar();
    mainLayout->addWidget(m_toolbar);

    // 主体：左侧面板 + 收缩按钮 + 右侧预览（用 QHBoxLayout 而非 QSplitter，方便动画）
    QWidget* bodyWidget = new QWidget(this);
    bodyWidget->setStyleSheet("background:#fff;");
    QHBoxLayout* bodyLayout = new QHBoxLayout(bodyWidget);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    // 左侧面板
    setupLeftPanel();
    bodyLayout->addWidget(m_leftPanel);

    // 收缩按钮（竖条，位于左右面板之间）
    m_collapseBtn = new QToolButton(bodyWidget);
    m_collapseBtn->setFixedWidth(14);
    m_collapseBtn->setMinimumHeight(60);
    m_collapseBtn->setText("◀");
    m_collapseBtn->setToolTip("收起/展开文档面板");
    m_collapseBtn->setStyleSheet(DocViewStyle::COLLAPSE_BTN_QSS);
    m_collapseBtn->setCursor(Qt::PointingHandCursor);
    m_collapseBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    connect(m_collapseBtn, &QToolButton::clicked, this, &DocumentViewWidget::toggleLeftPanel);
    bodyLayout->addWidget(m_collapseBtn);

    // 右侧预览
    setupRightPanel();
    bodyLayout->addWidget(m_rightPanel, 1);

    mainLayout->addWidget(bodyWidget, 1);

    // 初始化收缩动画
    m_collapseAnim = new QPropertyAnimation(m_leftPanel, "maximumWidth", this);
    m_collapseAnim->setDuration(250);
    m_collapseAnim->setEasingCurve(QEasingCurve::OutCubic);

    updatePageDisplay();
}

void DocumentViewWidget::setupTopBar()
{
    m_toolbar = new QToolBar("文档查看", this);
    m_toolbar->setIconSize(QSize(22, 22));
    m_toolbar->setFixedHeight(50);
    m_toolbar->setStyleSheet(DocViewStyle::TOOLBAR_QSS);
    m_toolbar->setMovable(false);

    // 返回白板按钮
    QAction* actBackWb = m_toolbar->addAction("⬅ 白板");
    actBackWb->setToolTip("返回白板视图");
    connect(actBackWb, &QAction::triggered, this, &DocumentViewWidget::returnToWhiteboardRequested);

    m_toolbar->addSeparator();

    // ── 缩放按钮组（与网页视图风格一致）────────────
    QWidget* zoomPanel = new QWidget(m_toolbar);
    zoomPanel->setStyleSheet("background: transparent;");
    QHBoxLayout* zl = new QHBoxLayout(zoomPanel);
    zl->setContentsMargins(0, 0, 0, 0);
    zl->setSpacing(2);

    // 图标+文字左右结构（与其他QToolButton按钮风格一致）
    auto makeDocZoomBtn = [&](const QString& icon, const QString& label, const QString& tip, void (DocumentViewWidget::*slot)()) -> QToolButton* {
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
        connect(btn, &QToolButton::clicked, this, slot);
        return btn;
    };
	
    zl->addWidget(makeDocZoomBtn("+", "放大", "放大预览", &DocumentViewWidget::zoomIn));
    zl->addWidget(makeDocZoomBtn("−", "缩小", "缩小预览", &DocumentViewWidget::zoomOut));
    zl->addWidget(makeDocZoomBtn("⇲", "重置", "重置缩放", &DocumentViewWidget::zoomReset));

    m_toolbar->addWidget(zoomPanel);
    m_toolbar->addSeparator();

    // ── 检查作业按钮（文档模式独有）──────────────────
    QAction* actCheck = m_toolbar->addAction("📝 检查作业");
    actCheck->setToolTip("截取当前页面，调用AI大模型检查作业批改");
    connect(actCheck, &QAction::triggered, this, &DocumentViewWidget::onCheckHomework);

    // 标注工具栏段（与网页视图统一布局：标注切换+颜色+画笔/荧光笔/箭头+撤销/清除/截图）
    setupAnnotationTools();

    m_toolbar->addSeparator();

    // 在白板打开（移到工具栏末尾）
    QAction* actOpenWb = m_toolbar->addAction("📌 插入白板");
    actOpenWb->setToolTip("将当前页面插入白板");
    connect(actOpenWb, &QAction::triggered, this, &DocumentViewWidget::onOpenInWhiteboard);

    // 页码信息标签（居中弹性）
    QWidget* spacer1 = new QWidget(this);
    spacer1->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_toolbar->addWidget(spacer1);

    m_pageInfoLabel = new QLabel("无文档", this);
    m_pageInfoLabel->setStyleSheet("color:#666; font-size:13px; padding:0 12px;");
    m_toolbar->addWidget(m_pageInfoLabel);

    QWidget* spacer2 = new QWidget(this);
    spacer2->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_toolbar->addWidget(spacer2);
}

void DocumentViewWidget::setupLeftPanel()
{
    m_leftPanel = new QWidget(this);
    m_leftPanel->setMinimumWidth(0);
    m_leftPanel->setMaximumWidth(m_leftPanelWidth);
    m_leftPanel->setFixedWidth(m_leftPanelWidth);
    m_leftPanel->setStyleSheet(DocViewStyle::LEFT_PANEL_BG);

    QVBoxLayout* leftLayout = new QVBoxLayout(m_leftPanel);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(0);

    // 头部：标题 + 操作按钮
    QWidget* headerBar = new QWidget(m_leftPanel);
    headerBar->setFixedHeight(44);
    headerBar->setStyleSheet(DocViewStyle::HEADER_BG);
    QHBoxLayout* headerLayout = new QHBoxLayout(headerBar);
    headerLayout->setContentsMargins(10, 6, 6, 6);
    headerLayout->setSpacing(3);

    QLabel* titleLabel = new QLabel("📁 文档管理", headerBar);
    titleLabel->setStyleSheet("font-size:13px; font-weight:bold; color:#333;");
    headerLayout->addWidget(titleLabel, 1);

    QPushButton* btnNewDoc    = makeSmallBtn("📄", "新建文档", headerBar);
    QPushButton* btnNewFolder = makeSmallBtn("📂", "新建文件夹", headerBar);
    QPushButton* btnImport    = makeSmallBtn("📥", "导入文件", headerBar);
    QPushButton* btnAdd       = makeSmallBtn("➕", "添加文件", headerBar);

    connect(btnNewDoc,    &QPushButton::clicked, this, &DocumentViewWidget::onNewDocument);
    connect(btnNewFolder, &QPushButton::clicked, this, &DocumentViewWidget::onNewFolder);
    connect(btnImport,    &QPushButton::clicked, this, &DocumentViewWidget::onImportFile);
    connect(btnAdd,       &QPushButton::clicked, this, &DocumentViewWidget::onAddFiles);

    headerLayout->addWidget(btnNewDoc);
    headerLayout->addWidget(btnNewFolder);
    headerLayout->addWidget(btnImport);
    headerLayout->addWidget(btnAdd);

    leftLayout->addWidget(headerBar);

    // 排序栏
    QWidget* sortBar = new QWidget(m_leftPanel);
    sortBar->setFixedHeight(32);
    sortBar->setStyleSheet("background:#f8f9fa; border-bottom:1px solid #e8eaed;");
    QHBoxLayout* sortLayout = new QHBoxLayout(sortBar);
    sortLayout->setContentsMargins(10, 0, 8, 0);
    sortLayout->setSpacing(4);

    m_sortLabel = new QLabel("按时间排序", sortBar);
    m_sortLabel->setStyleSheet("font-size:11px; color:#888;");
    sortLayout->addWidget(m_sortLabel, 1);

    QPushButton* btnSortTime = new QPushButton("⏱ 时间", sortBar);
    btnSortTime->setFixedHeight(22);
    btnSortTime->setStyleSheet(
        "QPushButton { border:1px solid #ddd; background:#fff; border-radius:3px; "
        "font-size:11px; padding:0 6px; color:#555; }"
        "QPushButton:hover { background:#e8f0fe; border-color:#4285f4; color:#4285f4; }");
    connect(btnSortTime, &QPushButton::clicked, this, &DocumentViewWidget::onSortByTime);
    sortLayout->addWidget(btnSortTime);

    QPushButton* btnSortName = new QPushButton("🔤 名称", sortBar);
    btnSortName->setFixedHeight(22);
    btnSortName->setStyleSheet(
        "QPushButton { border:1px solid #ddd; background:#fff; border-radius:3px; "
        "font-size:11px; padding:0 6px; color:#555; }"
        "QPushButton:hover { background:#e8f0fe; border-color:#4285f4; color:#4285f4; }");
    connect(btnSortName, &QPushButton::clicked, this, &DocumentViewWidget::onSortByName);
    sortLayout->addWidget(btnSortName);

    leftLayout->addWidget(sortBar);

    // Tab 切换：我的文档 / 删除列表
    m_leftTabs = new QTabWidget(m_leftPanel);
    m_leftTabs->setDocumentMode(true);
    m_leftTabs->setStyleSheet(
        "QTabWidget::pane { border:none; }"
        "QTabBar::tab { height:30px; padding:0 14px; font-size:12px; color:#666; "
        "background:#f0f2f5; border:none; border-right:1px solid #e0e0e0; }"
        "QTabBar::tab:selected { color:#1a73e8; background:#fff; "
        "border-bottom:2px solid #4285f4; }"
        "QTabBar::tab:hover { color:#4285f4; background:#e8f0fe; }");

    // ── 我的文档文件树 ────────────────────────────────────
    m_fileTree = new QTreeWidget(m_leftTabs);
    m_fileTree->setHeaderHidden(true);
    m_fileTree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_fileTree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_fileTree->setAnimated(true);
    m_fileTree->setStyleSheet(R"(
        QTreeWidget {
            border: none;
            background: #fafafa;
            font-size: 13px;
            outline: none;
        }
        QTreeWidget::item {
            height: 34px;
            padding-left: 4px;
            border-radius: 4px;
        }
        QTreeWidget::item:hover {
            background: #e8f0fe;
        }
        QTreeWidget::item:selected {
            background: #d2e3fc;
            color: #1a73e8;
        }
    )");

    m_rootItem = new QTreeWidgetItem(m_fileTree);
    m_rootItem->setText(0, "我的文档");
    m_rootItem->setData(0, Qt::UserRole, QString("folder:root"));
    m_rootItem->setData(0, Qt::UserRole + 1, QDateTime::currentDateTime().toString(Qt::ISODate));
    m_rootItem->setFlags(m_rootItem->flags() | Qt::ItemIsDropEnabled);
    m_fileTree->addTopLevelItem(m_rootItem);
    m_rootItem->setExpanded(true);

    connect(m_fileTree, &QTreeWidget::itemSelectionChanged,
            this, &DocumentViewWidget::onTreeItemSelectionChanged);
    connect(m_fileTree, &QTreeWidget::customContextMenuRequested,
            this, &DocumentViewWidget::onTreeContextMenu);
    connect(m_fileTree, &QTreeWidget::itemDoubleClicked,
            this, [this](QTreeWidgetItem* item, int) { loadItemFile(item); });

    // ── 删除列表树 ────────────────────────────────────────
    m_deletedTree = new QTreeWidget(m_leftTabs);
    m_deletedTree->setHeaderHidden(true);
    m_deletedTree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_deletedTree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_deletedTree->setAnimated(true);
    m_deletedTree->setStyleSheet(m_fileTree->styleSheet());

    m_deletedRootItem = new QTreeWidgetItem(m_deletedTree);
    m_deletedRootItem->setText(0, "已删除");
    m_deletedRootItem->setData(0, Qt::UserRole, QString("folder:deleted"));
    m_deletedRootItem->setFlags(m_deletedRootItem->flags() & ~Qt::ItemIsDragEnabled);
    m_deletedTree->addTopLevelItem(m_deletedRootItem);
    m_deletedRootItem->setExpanded(true);

    connect(m_deletedTree, &QTreeWidget::customContextMenuRequested,
            this, &DocumentViewWidget::onDeletedTreeContextMenu);

    m_leftTabs->addTab(m_fileTree,    "📁 我的文档");
    m_leftTabs->addTab(m_deletedTree, "🗑 删除列表");

    leftLayout->addWidget(m_leftTabs, 1);
}

void DocumentViewWidget::setupRightPanel()
{
    m_rightPanel = new QWidget(this);
    QVBoxLayout* rightLayout = new QVBoxLayout(m_rightPanel);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(0);

    // 预览容器（左右布局，翻页按钮悬浮在两侧）
    QWidget* previewContainer = new QWidget(m_rightPanel);
    previewContainer->setStyleSheet("background:#404040;");
    QHBoxLayout* previewLayout = new QHBoxLayout(previewContainer);
    previewLayout->setContentsMargins(0, 0, 0, 0);
    previewLayout->setSpacing(0);

    // 左翻页按钮
    m_prevBtn = makeNavBtn("◀", previewContainer);
    m_prevBtn->setToolTip("上一页");
    connect(m_prevBtn, &QPushButton::clicked, this, &DocumentViewWidget::prevPage);
    previewLayout->addWidget(m_prevBtn, 0, Qt::AlignVCenter);

    // 堆叠窗口（图片模式 / 视频模式 / PDF 模式）
    m_previewStack = new QStackedWidget(previewContainer);

    // ── 图片模式 ───────────────────────────────────────
    m_imageMode = new QWidget(m_previewStack);
    m_imageMode->setStyleSheet("background:#404040;");
    QVBoxLayout* imgLayout = new QVBoxLayout(m_imageMode);
    imgLayout->setContentsMargins(0, 0, 0, 0);

    m_scrollArea = new QScrollArea(m_imageMode);
    m_scrollArea->setWidgetResizable(false);
    m_scrollArea->setAlignment(Qt::AlignCenter);
    m_scrollArea->setBackgroundRole(QPalette::Dark);
    m_scrollArea->setStyleSheet(
        "QScrollArea { border: none; background: #404040; }"
        "QScrollBar:vertical { width: 10px; background:#555; border-radius:5px; }"
        "QScrollBar::handle:vertical { background:#888; border-radius:5px; min-height:20px; }"
        "QScrollBar:horizontal { height: 10px; background:#555; border-radius:5px; }"
        "QScrollBar::handle:horizontal { background:#888; border-radius:5px; min-width:20px; }");

    m_pageLabel = new ZoomableLabel(m_scrollArea);
    m_scrollArea->setWidget(m_pageLabel);
    imgLayout->addWidget(m_scrollArea, 1);

    m_previewStack->addWidget(m_imageMode);
    // 视频/PDF 模式动态添加（见 showVideoMode / showPdfMode）

    previewLayout->addWidget(m_previewStack, 1);

    // 右翻页按钮
    m_nextBtn = makeNavBtn("▶", previewContainer);
    m_nextBtn->setToolTip("下一页");
    connect(m_nextBtn, &QPushButton::clicked, this, &DocumentViewWidget::nextPage);
    previewLayout->addWidget(m_nextBtn, 0, Qt::AlignVCenter);

    rightLayout->addWidget(previewContainer, 1);
}

// ============================================================
// 左侧面板收缩/展开（带动画）
// ============================================================
void DocumentViewWidget::toggleLeftPanel()
{
    if (!m_collapseAnim) return;

    m_collapseAnim->stop();
    if (m_leftCollapsed) {
        // 展开
        m_leftCollapsed = false;
        m_collapseBtn->setText("◀");
        m_collapseBtn->setToolTip("收起文档面板");

        m_collapseAnim->setStartValue(0);
        m_collapseAnim->setEndValue(m_leftPanelWidth);
        // 展开时同时恢复 minimumWidth
        m_leftPanel->setMinimumWidth(0);
        // 展开完成后恢复固定宽度
        QObject* ctx = new QObject(this);
        connect(m_collapseAnim, &QPropertyAnimation::finished,
                ctx, [this, ctx]() {
            m_leftPanel->setFixedWidth(m_leftPanelWidth);
            ctx->deleteLater();
        });
    } else {
        // 折叠
        m_leftCollapsed = true;
        m_collapseBtn->setText("▶");
        m_collapseBtn->setToolTip("展开文档面板");
        m_leftPanelWidth = m_leftPanel->width() > 10 ? m_leftPanel->width() : m_leftPanelWidth;

        m_leftPanel->setMinimumWidth(0);
        m_collapseAnim->setStartValue(m_leftPanel->width());
        m_collapseAnim->setEndValue(0);
    }
    m_collapseAnim->start();
}

// ============================================================
// 文件树操作实现
// ============================================================
QTreeWidgetItem* DocumentViewWidget::addFileToTree(const QString& filePath,
                                                    QTreeWidgetItem* parent,
                                                    const QDateTime& addTime)
{
    QFileInfo fi(filePath);
    QTreeWidgetItem* item = new QTreeWidgetItem();

    // 使用 Windows 系统文件图标（任务9 Round2 任务7：PDF 改为系统图标）
    static QFileIconProvider iconProvider;
    QIcon fileIcon = iconProvider.icon(fi);
    item->setIcon(0, fileIcon);

    item->setText(0, fi.fileName());
    item->setData(0, Qt::UserRole,     filePath);
    item->setData(0, Qt::UserRole + 1, addTime.toString(Qt::ISODate));
    item->setToolTip(0, filePath + "\n添加时间: " + addTime.toString("yyyy-MM-dd hh:mm:ss"));

    QTreeWidgetItem* parentItem = parent ? parent : m_rootItem;
    parentItem->addChild(item);
    parentItem->setExpanded(true);

    // 排序
    resortFileTree(m_sortByTime);

    return item;
}

QString DocumentViewWidget::selectedFilePath() const
{
    QList<QTreeWidgetItem*> selected = m_fileTree->selectedItems();
    if (selected.isEmpty()) return QString();

    QTreeWidgetItem* item = selected.first();
    QString data = item->data(0, Qt::UserRole).toString();
    if (data.startsWith("folder:")) return QString();
    return data;
}

void DocumentViewWidget::loadItemFile(QTreeWidgetItem* item)
{
    if (!item) return;
    QString data = item->data(0, Qt::UserRole).toString();
    if (data.startsWith("folder:") || data.isEmpty()) return;

    QString ext = QFileInfo(data).suffix().toLower();
    m_currentFilePath = data;
    QString fileName = QFileInfo(data).fileName();

    // 停止视频
    if (m_mediaPlayer)
        m_mediaPlayer->stop();

    // 根据扩展名选择模式
    bool isVideo = ext == "mp4" || ext == "avi" || ext == "mkv" ||
                   ext == "mov" || ext == "wmv" || ext == "flv" ||
                   ext == "webm" || ext == "m4v";
    bool isPdf   = ext == "pdf";
    bool isPpt   = ext == "ppt" || ext == "pptx";
    bool isImage = ext == "png" || ext == "jpg" || ext == "jpeg" ||
                   ext == "bmp" || ext == "gif";

    // ── 加载前显示等待提示 ──────────────────────────────────
    m_pageInfoLabel->setText(QString("⏳ 正在加载：%1 ...").arg(fileName));
    // 让界面立即刷新（避免等待感）
    QApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 50);

    if (isVideo) {
        m_pageInfoLabel->setText(QString("▶ 正在准备视频：%1 ...").arg(fileName));
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 50);
        showVideoMode(data);
        // 加载成功后（无错误），在下一事件循环设置成功提示
        // 错误由 showVideoMode 内部的 error() 信号处理（会覆盖此提示）
        QTimer::singleShot(500, this, [this, fileName]() {
            if (m_pageInfoLabel && !m_pageInfoLabel->text().contains("❌")) {
                m_pageInfoLabel->setText(QString("🎬 %1").arg(QFileInfo(fileName).fileName()));
            }
        });
    } else if (isPdf) {
        m_pageInfoLabel->setText(QString("📄 正在加载 PDF：%1 ...").arg(fileName));
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 50);
        showPdfMode(data);
        m_pageInfoLabel->setText(QString("📄 %1").arg(fileName));
    } else if (isPpt) {
        m_pageInfoLabel->setText(QString("📊 正在加载演示文稿：%1 ...").arg(fileName));
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 50);
        showPptMode(data);
    } else if (isImage) {
        m_pageInfoLabel->setText(QString("🖼 正在加载图片：%1 ...").arg(fileName));
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 50);
        // 图片模式：直接加载像素图
        QPixmap pix(data);
        if (!pix.isNull()) {
            QList<QPixmap> pages;
            pages.append(pix);
            loadPages(pages);
            showImageMode();
            m_pageInfoLabel->setText(QString("🖼 %1  (%2×%3px)")
                .arg(fileName).arg(pix.width()).arg(pix.height()));
        } else {
            m_pageInfoLabel->setText(QString("❌ 图片加载失败：%1").arg(fileName));
        }
    } else {
        // 其他文件：发出白板打开请求
        m_pageInfoLabel->setText(QString("📂 正在处理：%1 ...").arg(fileName));
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 50);
        emit openInWhiteboardRequested(data);
        m_pageInfoLabel->setText(fileName);
    }
}

// 按时间/名称重新排序根目录下的子项（仅第一层）
void DocumentViewWidget::resortFileTree(bool byTime)
{
    if (!m_rootItem || m_rootItem->childCount() == 0) return;

    // 收集所有子项
    QList<QTreeWidgetItem*> items;
    while (m_rootItem->childCount() > 0) {
        items.append(m_rootItem->takeChild(0));
    }

    // 排序
    if (byTime) {
        std::sort(items.begin(), items.end(), [](QTreeWidgetItem* a, QTreeWidgetItem* b) {
            QDateTime ta = QDateTime::fromString(
                a->data(0, Qt::UserRole + 1).toString(), Qt::ISODate);
            QDateTime tb = QDateTime::fromString(
                b->data(0, Qt::UserRole + 1).toString(), Qt::ISODate);
            return ta > tb;  // 新的在前
        });
    } else {
        std::sort(items.begin(), items.end(), [](QTreeWidgetItem* a, QTreeWidgetItem* b) {
            return a->text(0).toLower() < b->text(0).toLower();
        });
    }

    for (auto* item : items) {
        m_rootItem->addChild(item);
    }
    m_rootItem->setExpanded(true);
}

// ============================================================
// 排序槽
// ============================================================
void DocumentViewWidget::onSortByTime()
{
    m_sortByTime = true;
    m_sortLabel->setText("按时间排序 ↓");
    resortFileTree(true);
}

void DocumentViewWidget::onSortByName()
{
    m_sortByTime = false;
    m_sortLabel->setText("按名称排序 ↑");
    resortFileTree(false);
}

// ============================================================
// 槽函数
// ============================================================
void DocumentViewWidget::onTreeItemSelectionChanged()
{
    // 单击选中不自动加载，需双击或点击工具栏按钮
}

void DocumentViewWidget::onTreeContextMenu(const QPoint& pos)
{
    QTreeWidgetItem* item = m_fileTree->itemAt(pos);

    QMenu menu(this);
    menu.setStyleSheet(
        "QMenu { background:white; border:1px solid #e0e0e0; border-radius:6px; padding:4px; }"
        "QMenu::item { padding:6px 24px; font-size:13px; border-radius:4px; }"
        "QMenu::item:selected { background:#e8f0fe; color:#1a73e8; }"
        "QMenu::separator { height:1px; background:#e0e0e0; margin:4px 0; }");

    QAction* actPreview   = menu.addAction("👁 预览");
    QAction* actOpenWb    = menu.addAction("📌 插入白板");
    menu.addSeparator();
    QAction* actAdd       = menu.addAction("➕ 添加文件");
    QAction* actImport    = menu.addAction("📥 导入");
    menu.addSeparator();
    QAction* actNewDoc    = menu.addAction("📄 新建文档");
    QAction* actNewFolder = menu.addAction("📂 新建文件夹");
    QAction* actRename    = menu.addAction("✏ 重命名");
    menu.addSeparator();
    QAction* actDelete    = menu.addAction("🗑 移到删除列表");

    bool hasFile = item && !item->data(0, Qt::UserRole).toString().startsWith("folder:");
    bool hasItem = item != nullptr && item != m_rootItem;
    actPreview->setEnabled(hasFile);
    actOpenWb->setEnabled(hasFile);
    actRename->setEnabled(hasItem);
    actDelete->setEnabled(hasItem);

    QAction* chosen = menu.exec(m_fileTree->viewport()->mapToGlobal(pos));
    if (!chosen) return;

    if      (chosen == actPreview)   loadItemFile(item);
    else if (chosen == actOpenWb)    onOpenInWhiteboard();
    else if (chosen == actAdd)       onAddFiles();
    else if (chosen == actImport)    onImportFile();
    else if (chosen == actNewDoc)    onNewDocument();
    else if (chosen == actNewFolder) onNewFolder();
    else if (chosen == actRename)    onRenameItem();
    else if (chosen == actDelete)    onDeleteItem();
}

void DocumentViewWidget::onDeletedTreeContextMenu(const QPoint& pos)
{
    QTreeWidgetItem* item = m_deletedTree->itemAt(pos);
    if (!item || item == m_deletedRootItem) return;

    QMenu menu(this);
    menu.setStyleSheet(
        "QMenu { background:white; border:1px solid #e0e0e0; border-radius:6px; padding:4px; }"
        "QMenu::item { padding:6px 24px; font-size:13px; border-radius:4px; }"
        "QMenu::item:selected { background:#e8f0fe; color:#1a73e8; }"
        "QMenu::separator { height:1px; background:#e0e0e0; margin:4px 0; }");

    QAction* actRestore = menu.addAction("↩ 恢复到文档列表");
    menu.addSeparator();
    QAction* actPermDel = menu.addAction("❌ 彻底删除");

    QAction* chosen = menu.exec(m_deletedTree->viewport()->mapToGlobal(pos));
    if (!chosen) return;

    if      (chosen == actRestore) onRestoreItem();
    else if (chosen == actPermDel) onPermanentDeleteItem();
}

void DocumentViewWidget::onNewDocument()
{
    bool ok = false;
    QString name = QInputDialog::getText(this, "新建文档",
        "文档名称（不含扩展名）：", QLineEdit::Normal, "新建文档", &ok);
    if (!ok || name.trimmed().isEmpty()) return;

    QString docDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    QString virtPath = docDir + "/" + name.trimmed() + ".wb";

    QTreeWidgetItem* parentItem = m_rootItem;
    QList<QTreeWidgetItem*> selected = m_fileTree->selectedItems();
    if (!selected.isEmpty()) {
        QTreeWidgetItem* sel = selected.first();
        if (sel->data(0, Qt::UserRole).toString().startsWith("folder:"))
            parentItem = sel;
    }

    QTreeWidgetItem* newItem = new QTreeWidgetItem(parentItem);
    newItem->setText(0, "📄 " + name.trimmed() + ".wb");
    newItem->setData(0, Qt::UserRole,     virtPath);
    newItem->setData(0, Qt::UserRole + 1, QDateTime::currentDateTime().toString(Qt::ISODate));
    newItem->setToolTip(0, "虚拟文档（未保存）");
    parentItem->setExpanded(true);

    m_fileTree->clearSelection();
    newItem->setSelected(true);
    m_fileTree->scrollToItem(newItem);
    resortFileTree(m_sortByTime);
}

void DocumentViewWidget::onNewFolder()
{
    bool ok = false;
    QString name = QInputDialog::getText(this, "新建文件夹",
        "文件夹名称：", QLineEdit::Normal, "新建文件夹", &ok);
    if (!ok || name.trimmed().isEmpty()) return;

    QTreeWidgetItem* parentItem = m_rootItem;
    QList<QTreeWidgetItem*> selected = m_fileTree->selectedItems();
    if (!selected.isEmpty()) {
        QTreeWidgetItem* sel = selected.first();
        if (sel->data(0, Qt::UserRole).toString().startsWith("folder:"))
            parentItem = sel;
    }

    QTreeWidgetItem* folderItem = new QTreeWidgetItem(parentItem);
    folderItem->setText(0, "📂 " + name.trimmed());
    folderItem->setData(0, Qt::UserRole,     QString("folder:") + name.trimmed());
    folderItem->setData(0, Qt::UserRole + 1, QDateTime::currentDateTime().toString(Qt::ISODate));
    folderItem->setFlags(folderItem->flags() | Qt::ItemIsDropEnabled);
    parentItem->setExpanded(true);

    m_fileTree->clearSelection();
    folderItem->setSelected(true);
    m_fileTree->scrollToItem(folderItem);
}

void DocumentViewWidget::onImportFile()
{
    QStringList filePaths = QFileDialog::getOpenFileNames(
        this, "导入文档", QString(),
        "所有支持的文件 (*.pdf *.doc *.docx *.ppt *.pptx *.xls *.xlsx "
        "*.png *.jpg *.jpeg *.bmp *.gif "
        "*.mp4 *.avi *.mkv *.mov *.wmv *.flv *.webm *.m4v);;"
        "图片文件 (*.png *.jpg *.jpeg *.bmp *.gif);;"
        "视频文件 (*.mp4 *.avi *.mkv *.mov *.wmv *.flv *.webm *.m4v);;"
        "PDF 文件 (*.pdf);;"
        "Office 文档 (*.doc *.docx *.ppt *.pptx *.xls *.xlsx);;"
        "所有文件 (*.*)");

    if (filePaths.isEmpty()) return;

    QTreeWidgetItem* parentItem = m_rootItem;
    QList<QTreeWidgetItem*> selected = m_fileTree->selectedItems();
    if (!selected.isEmpty()) {
        QTreeWidgetItem* sel = selected.first();
        if (sel->data(0, Qt::UserRole).toString().startsWith("folder:"))
            parentItem = sel;
    }

    QTreeWidgetItem* lastItem = nullptr;
    QDateTime now = QDateTime::currentDateTime();
    for (const QString& fp : filePaths) {
        lastItem = addFileToTree(fp, parentItem, now);
        now = now.addSecs(1);  // 保证时间顺序
    }

    if (lastItem) {
        m_fileTree->clearSelection();
        lastItem->setSelected(true);
        m_fileTree->scrollToItem(lastItem);
        if (filePaths.size() == 1) {
            m_currentFilePath = filePaths.first();
            emit openInWhiteboardRequested(m_currentFilePath);
        }
    }
}

void DocumentViewWidget::onRenameItem()
{
    QList<QTreeWidgetItem*> selected = m_fileTree->selectedItems();
    if (selected.isEmpty()) return;

    QTreeWidgetItem* item = selected.first();
    if (item == m_rootItem) return;

    QString oldText = item->text(0);
    QString displayName = oldText.mid(oldText.indexOf(' ') + 1);

    bool ok = false;
    QString newName = QInputDialog::getText(this, "重命名",
        "新名称：", QLineEdit::Normal, displayName, &ok);
    if (!ok || newName.trimmed().isEmpty()) return;

    QString data = item->data(0, Qt::UserRole).toString();
    if (data.startsWith("folder:")) {
        item->setText(0, "📂 " + newName.trimmed());
        item->setData(0, Qt::UserRole, QString("folder:") + newName.trimmed());
    } else {
        QString emoji = oldText.left(oldText.indexOf(' ') + 1);
        item->setText(0, emoji + newName.trimmed());
    }
    resortFileTree(m_sortByTime);
}

void DocumentViewWidget::onDeleteItem()
{
    QList<QTreeWidgetItem*> selected = m_fileTree->selectedItems();
    if (selected.isEmpty()) return;

    QTreeWidgetItem* item = selected.first();
    if (item == m_rootItem) return;

    // 将 item 从文档树移到删除列表（保留数据）
    QTreeWidgetItem* parent = item->parent();
    if (!parent) parent = m_fileTree->invisibleRootItem();
    int idx = parent->indexOfChild(item);
    if (idx >= 0) parent->takeChild(idx);

    // 记录删除时间
    item->setData(0, Qt::UserRole + 2, QDateTime::currentDateTime().toString(Qt::ISODate));
    item->setToolTip(0, item->toolTip(0) +
        "\n删除时间: " + QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss"));
    m_deletedRootItem->addChild(item);
    m_deletedRootItem->setExpanded(true);

    // 切换到删除列表 tab
    m_leftTabs->setCurrentIndex(1);

    // 清空预览（如果删除的是当前文件）
    if (m_currentFilePath == item->data(0, Qt::UserRole).toString()) {
        m_pages.clear();
        m_currentPage = 0;
        m_currentFilePath.clear();
        updatePageDisplay();
    }
}

void DocumentViewWidget::onRestoreItem()
{
    QList<QTreeWidgetItem*> selected = m_deletedTree->selectedItems();
    if (selected.isEmpty()) return;

    QTreeWidgetItem* item = selected.first();
    if (item == m_deletedRootItem) return;

    QTreeWidgetItem* parent = item->parent();
    if (!parent) parent = m_deletedTree->invisibleRootItem();
    int idx = parent->indexOfChild(item);
    if (idx >= 0) parent->takeChild(idx);

    // 移回文档树
    m_rootItem->addChild(item);
    m_rootItem->setExpanded(true);
    resortFileTree(m_sortByTime);

    // 切换到文档列表 tab
    m_leftTabs->setCurrentIndex(0);
    m_fileTree->clearSelection();
    item->setSelected(true);
    m_fileTree->scrollToItem(item);
}

void DocumentViewWidget::onPermanentDeleteItem()
{
    QList<QTreeWidgetItem*> selected = m_deletedTree->selectedItems();
    if (selected.isEmpty()) return;

    QTreeWidgetItem* item = selected.first();
    if (item == m_deletedRootItem) return;

    auto ret = QMessageBox::question(this, "彻底删除",
        QString("确认彻底删除 \"%1\" ？\n此操作不可恢复，且不会删除磁盘上的原文件。")
            .arg(item->text(0)),
        QMessageBox::Yes | QMessageBox::No);

    if (ret != QMessageBox::Yes) return;

    QTreeWidgetItem* parent = item->parent();
    if (!parent) parent = m_deletedTree->invisibleRootItem();
    int idx = parent->indexOfChild(item);
    if (idx >= 0) parent->takeChild(idx);
    delete item;
}

void DocumentViewWidget::onOpenInWhiteboard()
{
    // 优先使用当前预览页面
    if (!m_pages.isEmpty() && m_currentPage >= 0 && m_currentPage < m_pages.size()) {
        emit insertPageToWhiteboardRequested(m_pages.at(m_currentPage));
        return;
    }
    // 否则加载当前选中文件
    QString filePath = selectedFilePath();
    if (!filePath.isEmpty()) {
        m_currentFilePath = filePath;
        emit openInWhiteboardRequested(filePath);
    }
}

void DocumentViewWidget::onAddFiles()
{
    onImportFile();
}

// ============================================================
// 页面导航与显示
// ============================================================
void DocumentViewWidget::openFile(const QString& filePath)
{
    QFileInfo fi(filePath);
    if (!fi.exists()) return;

    m_currentFilePath = filePath;
    addFileToTree(filePath, m_rootItem);

    // 在文档视图内预览（不在白板打开）：复用 loadItemFile 逻辑
    // 查找刚添加的 item 并选中加载
    if (m_fileTree && m_rootItem) {
        for (int i = 0; i < m_rootItem->childCount(); ++i) {
            QTreeWidgetItem* child = m_rootItem->child(i);
            if (child->data(0, Qt::UserRole).toString() == filePath) {
                m_fileTree->setCurrentItem(child);
                loadItemFile(child);
                break;
            }
        }
    }
}

void DocumentViewWidget::loadPages(const QList<QPixmap>& pages)
{
    m_pages = pages;
    m_currentPage = 0;

    // 自动计算适合视图区的初始缩放比例（"适应宽度"策略）
    qreal initialZoom = 1.0;
    if (!pages.isEmpty() && m_scrollArea && !pages.first().isNull()) {
        const QPixmap& first = pages.first();
        // 可用宽度 = scrollArea 宽度 - 滚动条预留
        int availW = m_scrollArea->viewport()->width()  - 16;
        int availH = m_scrollArea->viewport()->height() - 16;
        if (availW > 10 && availH > 10) {
            qreal zoomW = static_cast<qreal>(availW) / first.width();
            qreal zoomH = static_cast<qreal>(availH) / first.height();
            // 取两者最小值，保证图片完全可见（fit-page）
            initialZoom = qBound(0.05, qMin(zoomW, zoomH), 3.0);
        }
    }
    m_zoomFactor = initialZoom;
    if (m_pageLabel) m_pageLabel->setZoom(initialZoom);
    updatePageDisplay();
}

void DocumentViewWidget::updatePageDisplay()
{
    bool hasPages = !m_pages.isEmpty();
    updateNavButtons();

    if (hasPages) {
        m_pageInfoLabel->setText(
            QString("第 %1 / %2 页").arg(m_currentPage + 1).arg(m_pages.size()));
    } else {
        m_pageInfoLabel->setText("无文档");
    }

    if (hasPages && m_currentPage >= 0 && m_currentPage < m_pages.size()) {
        m_pageLabel->setPixmapScaled(m_pages.at(m_currentPage));
    } else {
        m_pageLabel->setPixmapScaled(QPixmap());
    }
}

void DocumentViewWidget::updateNavButtons()
{
    bool hasPages = !m_pages.isEmpty();
    m_prevBtn->setEnabled(hasPages && m_currentPage > 0);
    m_nextBtn->setEnabled(hasPages && m_currentPage < m_pages.size() - 1);
}

void DocumentViewWidget::prevPage()
{
    if (m_currentPage > 0) {
        m_currentPage--;
        updatePageDisplay();
    }
}

void DocumentViewWidget::nextPage()
{
    if (m_currentPage < m_pages.size() - 1) {
        m_currentPage++;
        updatePageDisplay();
    }
}

void DocumentViewWidget::goToPage(int page)
{
    if (page >= 0 && page < m_pages.size()) {
        m_currentPage = page;
        updatePageDisplay();
    }
}

void DocumentViewWidget::zoomIn()
{
    m_zoomFactor = qMin(5.0, m_zoomFactor * 1.2);
    m_pageLabel->setZoom(m_zoomFactor);
}

void DocumentViewWidget::zoomOut()
{
    m_zoomFactor = qMax(0.1, m_zoomFactor / 1.2);
    m_pageLabel->setZoom(m_zoomFactor);
}

void DocumentViewWidget::zoomReset()
{
    m_zoomFactor = 1.0;
    m_pageLabel->setZoom(1.0);
}

// ============================================================
// DocAnnotationOverlay 实现
// ============================================================
DocAnnotationOverlay::DocAnnotationOverlay(QWidget* parent)
    : QWidget(parent), m_mode(Mode_None)
{
    setAttribute(Qt::WA_TransparentForMouseEvents, true);  // Mode_None → 鼠标穿透，允许下层滚动
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAutoFillBackground(false);
    setMouseTracking(true);

    // ★ 初始化底图，大小与父组件（图片预览区）一致
    if (parent && parent->rect().isValid()) {
        m_drawingPixmap = QPixmap(parent->size());
    } else {
        m_drawingPixmap = QPixmap(1920, 1080);
    }
    m_drawingPixmap.fill(Qt::transparent);
}

void DocAnnotationOverlay::setMode(AnnotationMode mode)
{
    m_mode = mode;
    // 标注关闭时允许鼠标穿透到下层（可滚动/选择），开启时捕获鼠标
    setAttribute(Qt::WA_TransparentForMouseEvents, m_mode == Mode_None);
    setCursor(m_mode == Mode_None ? Qt::ArrowCursor : Qt::CrossCursor);
    update();
}

// ★ 辅助：从 m_strokes 重新渲染整个 m_drawingPixmap
static void rerenderPixmapFromStrokes(QPixmap& pixmap, const QList<DocAnnotationOverlay::Stroke>& strokes)
{
    pixmap.fill(Qt::transparent);
    QPainter pp(&pixmap);
    pp.setRenderHint(QPainter::Antialiasing, true);

    for (const auto& s : strokes) {
        if (s.points.size() < 2) continue;

        // ★ 箭头模式：画直线 + 箭头头部（与网页视图完全一致）
        if (s.mode == DocAnnotationOverlay::Mode_Arrow) {
            pp.setCompositionMode(QPainter::CompositionMode_SourceOver);
            pp.setPen(QPen(s.color, s.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            QPointF p1 = s.points.first();
            QPointF p2 = s.points.last();
            pp.drawLine(p1, p2);
            qreal angle = qAtan2(p2.y() - p1.y(), p2.x() - p1.x());
            qreal arrowLen = 15.0;
            qreal arrowAngle = 0.5;
            QPointF arrow1(p2.x() - arrowLen * qCos(angle - arrowAngle),
                           p2.y() - arrowLen * qSin(angle - arrowAngle));
            QPointF arrow2(p2.x() - arrowLen * qCos(angle + arrowAngle),
                           p2.y() - arrowLen * qSin(angle + arrowAngle));
            pp.drawLine(p2, arrow1);
            pp.drawLine(p2, arrow2);
            continue;
        }

        if (s.mode == DocAnnotationOverlay::Mode_Eraser) {
            pp.setCompositionMode(QPainter::CompositionMode_Clear);
            pp.setPen(QPen(Qt::transparent, s.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        } else {
            pp.setCompositionMode(QPainter::CompositionMode_SourceOver);
            QColor c = s.color;
            if (s.mode == DocAnnotationOverlay::Mode_Highlight) {
                c.setAlpha(80);
            }
            qreal w = (s.mode == DocAnnotationOverlay::Mode_Highlight) ? s.width * 3 : s.width;
            Qt::PenCapStyle cap = (s.mode == DocAnnotationOverlay::Mode_Highlight) ? Qt::FlatCap : Qt::RoundCap;
            pp.setPen(QPen(c, w, Qt::SolidLine, cap, Qt::RoundJoin));
        }

        QPainterPath path;
        path.moveTo(s.points.first());
        for (int i = 1; i < s.points.size(); ++i)
            path.lineTo(s.points.at(i));
        pp.drawPath(path);

        pp.setCompositionMode(QPainter::CompositionMode_SourceOver);
    }
}

void DocAnnotationOverlay::clearAnnotations()
{
    m_strokes.clear();
    m_currentStroke.points.clear();
    m_drawingPixmap.fill(Qt::transparent);
    update();
}

void DocAnnotationOverlay::undo()
{
    if (!m_strokes.isEmpty()) {
        m_strokes.removeLast();
        rerenderPixmapFromStrokes(m_drawingPixmap, m_strokes);
    }
    update();
}

void DocAnnotationOverlay::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    // ★ 直接呈现底图 m_drawingPixmap（所有绘制已提前画入）
    if (!m_drawingPixmap.isNull()) {
        p.drawPixmap(0, 0, m_drawingPixmap);
    }

    // 实时预览当前笔画（只画到屏幕上，不写入底图）
    if (m_drawing && m_currentStroke.points.size() >= 2) {
        QPainterPath path;
        path.moveTo(m_currentStroke.points.first());
        for (int i = 1; i < m_currentStroke.points.size(); ++i)
            path.lineTo(m_currentStroke.points.at(i));

        if (m_currentStroke.mode == Mode_Highlight) {
            QColor hc = m_currentStroke.color;
            hc.setAlpha(80);
            p.setPen(QPen(hc, m_currentStroke.width * 3,
                         Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin));
            p.drawPath(path);
        } else if (m_currentStroke.mode == Mode_Arrow) {
            p.setPen(QPen(m_currentStroke.color, m_currentStroke.width,
                           Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            if (m_currentStroke.points.size() >= 2) {
                QPointF p1 = m_currentStroke.points.first();
                QPointF p2 = m_currentStroke.points.last();
                p.drawLine(p1, p2);
                // ★ 箭头绘制：与网页视图完全一致（qAtan2 + arrowLen=15 + arrowAngle=0.5）
                qreal angle = qAtan2(p2.y() - p1.y(), p2.x() - p1.x());
                qreal arrowLen = 15.0;
                qreal arrowAngle = 0.5;
                QPointF arrow1(p2.x() - arrowLen * qCos(angle - arrowAngle),
                               p2.y() - arrowLen * qSin(angle - arrowAngle));
                QPointF arrow2(p2.x() - arrowLen * qCos(angle + arrowAngle),
                               p2.y() - arrowLen * qSin(angle + arrowAngle));
                p.drawLine(p2, arrow1);
                p.drawLine(p2, arrow2);
            }
        } else if (m_currentStroke.mode == Mode_Eraser) {
            // ★ 橡皮擦实时预览：用半透明灰色虚线表示擦除区域
            p.setPen(QPen(QColor(100, 100, 100, 150), m_currentStroke.width,
                           Qt::DashLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPath(path);
        } else {
            p.setPen(QPen(m_currentStroke.color, m_currentStroke.width,
                           Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPath(path);
        }
    }
}

void DocAnnotationOverlay::mousePressEvent(QMouseEvent* event)
{
    if (m_mode == Mode_None) return;
    if (event->button() != Qt::LeftButton) return;

    m_drawing = true;
    m_currentStroke = Stroke();
    m_currentStroke.color = m_color;
    // ★ 橡皮擦模式使用 eraserSize() 返回的大小（3档：20/40/60）
    m_currentStroke.width = (m_mode == Mode_Eraser) ? eraserSize() : m_penWidth;
    m_currentStroke.mode = m_mode;
    m_currentStroke.points.append(event->pos());
    // Don't update() here - paintEvent will handle rendering
}

void DocAnnotationOverlay::mouseMoveEvent(QMouseEvent* event)
{
    if (!m_drawing) return;
    m_currentStroke.points.append(event->pos());
    update();
}

void DocAnnotationOverlay::mouseReleaseEvent(QMouseEvent*)
{
    if (!m_drawing) return;
    m_drawing = false;

    // ★ 将当前笔画写入底图 m_drawingPixmap
    if (m_currentStroke.points.size() >= 2 && !m_drawingPixmap.isNull()) {
        QPainter pp(&m_drawingPixmap);
        pp.setRenderHint(QPainter::Antialiasing, true);

        QPainterPath path;
        path.moveTo(m_currentStroke.points.first());
        for (int i = 1; i < m_currentStroke.points.size(); ++i)
            path.lineTo(m_currentStroke.points.at(i));

        if (m_currentStroke.mode == Mode_Eraser) {
            // ★ 橡皮擦：用 CompositionMode_Clear 直接清除底图像素
            pp.setCompositionMode(QPainter::CompositionMode_Clear);
            pp.setPen(QPen(Qt::transparent, m_currentStroke.width,
                             Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            pp.drawPath(path);
            pp.setCompositionMode(QPainter::CompositionMode_SourceOver);
        } else if (m_currentStroke.mode == Mode_Highlight) {
            QColor hc = m_currentStroke.color;
            hc.setAlpha(80);
            pp.setPen(QPen(hc, m_currentStroke.width * 3,
                             Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin));
            pp.drawPath(path);
        } else if (m_currentStroke.mode == Mode_Arrow) {
            pp.setPen(QPen(m_currentStroke.color, m_currentStroke.width,
                             Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            if (m_currentStroke.points.size() >= 2) {
                QPointF p1 = m_currentStroke.points.first();
                QPointF p2 = m_currentStroke.points.last();
                pp.drawLine(p1, p2);
                // ★ 箭头绘制：与网页视图完全一致（qAtan2 + arrowLen=15 + arrowAngle=0.5）
                qreal angle = qAtan2(p2.y() - p1.y(), p2.x() - p1.x());
                qreal arrowLen = 15.0;
                qreal arrowAngle = 0.5;
                QPointF arrow1(p2.x() - arrowLen * qCos(angle - arrowAngle),
                               p2.y() - arrowLen * qSin(angle - arrowAngle));
                QPointF arrow2(p2.x() - arrowLen * qCos(angle + arrowAngle),
                               p2.y() - arrowLen * qSin(angle + arrowAngle));
                pp.drawLine(p2, arrow1);
                pp.drawLine(p2, arrow2);
            }
        } else {
            pp.setPen(QPen(m_currentStroke.color, m_currentStroke.width,
                             Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            pp.drawPath(path);
        }
    }

    // ★ 存储笔画到 m_strokes（用于撤销/重绘）
    if (m_currentStroke.points.size() >= 2) {
        m_strokes.append(m_currentStroke);
    }

    m_currentStroke.points.clear();
    update();
}

// ============================================================
// 工具栏标注工具段（与网页视图标注布局统一）
// 布局：✏️标注(toggle) 🎨颜色 | sep | 📝画笔 🖍荧光笔 ➡️箭头 | sep | ↩撤销 🗑清除 📷截图
// ============================================================
void DocumentViewWidget::setupAnnotationTools()
{
    if (!m_toolbar) return;

    // ── 标注模式切换按钮（与网页视图一致：✏️ 标注）──
    m_actAnnotateToggle = m_toolbar->addAction("✏️ 标注");
    m_actAnnotateToggle->setCheckable(true);
    m_actAnnotateToggle->setToolTip("切换标注模式");
    connect(m_actAnnotateToggle, &QAction::toggled, this, &DocumentViewWidget::toggleAnnotationMode);

    // 颜色按钮（与网页视图一致：🎨 颜色）
    QAction* actColor = m_toolbar->addAction("🎨 颜色");
    actColor->setToolTip("选择标注颜色");
    connect(actColor, &QAction::triggered, this, &DocumentViewWidget::onAnnotateColor);

    m_toolbar->addSeparator();

    // 画笔（与网页视图一致：非checkable，点击切换模式）
    m_actAnnotatePen = m_toolbar->addAction("📝 画笔");
    m_actAnnotatePen->setToolTip("画笔（普通钢笔）");
    connect(m_actAnnotatePen, &QAction::triggered, this, &DocumentViewWidget::onAnnotatePen);

    // 荧光笔
    m_actAnnotateHighlight = m_toolbar->addAction("🖍 荧光笔");
    m_actAnnotateHighlight->setToolTip("荧光笔（半透明覆盖）");
    connect(m_actAnnotateHighlight, &QAction::triggered, this, &DocumentViewWidget::onAnnotateHighlight);

    // 箭头
    m_actAnnotateArrow = m_toolbar->addAction("➡️ 箭头");
    m_actAnnotateArrow->setToolTip("画箭头");
    connect(m_actAnnotateArrow, &QAction::triggered, this, &DocumentViewWidget::onAnnotateArrow);

    m_toolbar->addSeparator();

    // 撤销
    QAction* actUndo = m_toolbar->addAction("↩️ 撤销");
    actUndo->setToolTip("撤销上一笔标注");
    connect(actUndo, &QAction::triggered, this, &DocumentViewWidget::onAnnotateUndo);

    // 清除
    QAction* actClear = m_toolbar->addAction("🗑️ 清除");
    actClear->setToolTip("清除所有标注");
    connect(actClear, &QAction::triggered, this, &DocumentViewWidget::onAnnotateClear);

    // 截图
    QAction* actScreenshot = m_toolbar->addAction("📷 截图");
    actScreenshot->setToolTip("对当前文档区域截图");
    connect(actScreenshot, &QAction::triggered, this, &DocumentViewWidget::onAnnotateScreenshot);
}

// 安装事件过滤器（用于 ffplay 窗口 resize）
bool DocumentViewWidget::eventFilter(QObject* obj, QEvent* event)
{
    // 视频容器大小变化时，同步 ffplay 嵌入窗口大小
    if (obj == m_videoContainer && event->type() == QEvent::Resize) {
        if (m_ffplayHwnd && m_usingFfplay) {
            RECT rc;
            HWND containerHwnd = (HWND)m_videoContainer->winId();
            GetClientRect(containerHwnd, &rc);
            SetWindowPos((HWND)m_ffplayHwnd, nullptr, 0, 0,
                         rc.right - rc.left, rc.bottom - rc.top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
    return QWidget::eventFilter(obj, event);
}

// ============================================================
// 标注工具槽函数
// ============================================================
void DocumentViewWidget::toggleAnnotationMode(bool enabled)
{
    m_annotating = enabled;
    if (m_annotOverlay) {
        m_annotOverlay->setMode(
            enabled ? DocAnnotationOverlay::Mode_Pen
                    : DocAnnotationOverlay::Mode_None);
    }
}

void DocumentViewWidget::onAnnotateColor()
{
    QColor color = QColorDialog::getColor(Qt::red, this, "选择标注颜色");
    if (!color.isValid()) return;

    if (m_annotOverlay)
        m_annotOverlay->setColor(color);
}

void DocumentViewWidget::onAnnotatePen()
{
    if (!m_annotOverlay) return;
    // 自动开启标注模式（blockSignals 避免触发 toggleAnnotationMode 重复设置 mode）
    if (!m_annotating && m_actAnnotateToggle) {
        m_actAnnotateToggle->blockSignals(true);
        m_actAnnotateToggle->setChecked(true);
        m_actAnnotateToggle->blockSignals(false);
        m_annotating = true;
    }
    m_annotOverlay->setMode(DocAnnotationOverlay::Mode_Pen);
}

void DocumentViewWidget::onAnnotateHighlight()
{
    if (!m_annotOverlay) return;
    if (!m_annotating && m_actAnnotateToggle) {
        m_actAnnotateToggle->blockSignals(true);
        m_actAnnotateToggle->setChecked(true);
        m_actAnnotateToggle->blockSignals(false);
        m_annotating = true;
    }
    m_annotOverlay->setMode(DocAnnotationOverlay::Mode_Highlight);
}

void DocumentViewWidget::onAnnotateArrow()
{
    if (!m_annotOverlay) return;
    if (!m_annotating && m_actAnnotateToggle) {
        m_actAnnotateToggle->blockSignals(true);
        m_actAnnotateToggle->setChecked(true);
        m_actAnnotateToggle->blockSignals(false);
        m_annotating = true;
    }
    m_annotOverlay->setMode(DocAnnotationOverlay::Mode_Arrow);
}

void DocumentViewWidget::onAnnotateUndo()
{
    if (m_annotOverlay) m_annotOverlay->undo();
}

void DocumentViewWidget::onAnnotateClear()
{
    if (m_annotOverlay) m_annotOverlay->clearAnnotations();
}

void DocumentViewWidget::onAnnotateScreenshot()
{
    // 发出截图请求信号，由 MainWindow 使用 ScreenshotTool 统一处理
    // 与 FloatingToolBar 截图行为完全一致（任务9 Round2 任务4）
    emit screenshotRequested();
}

// ============================================================
// 视频控制槽
// ============================================================
void DocumentViewWidget::onVideoPositionChanged(qint64 pos)
{
    if (!m_videoSlider) return;
    if (!m_videoSlider->isSliderDown())
        m_videoSlider->setValue(static_cast<int>(pos));

    if (!m_videoTimeLabel) return;
    qint64 dur = m_mediaPlayer ? m_mediaPlayer->duration() : 0;
    QString cur = QTime(0, 0, 0).addMSecs(static_cast<int>(pos)).toString("mm:ss");
    QString tol = QTime(0, 0, 0).addMSecs(static_cast<int>(dur)).toString("mm:ss");
    m_videoTimeLabel->setText(cur + " / " + tol);
}

void DocumentViewWidget::onVideoDurationChanged(qint64 dur)
{
    if (!m_videoSlider) return;
    m_videoSlider->setRange(0, static_cast<int>(dur));
    // 加载完成后更新页面信息（显示文件名+时长）
    if (m_pageInfoLabel && m_mediaPlayer && dur > 0) {
        QString fileName = m_mediaPlayer->currentMedia().canonicalUrl().fileName();
        QString durStr = QTime(0, 0, 0).addMSecs(static_cast<int>(dur)).toString("mm:ss");
        m_pageInfoLabel->setText(QString("🎬 %1  时长 %2  — 点击▶播放").arg(fileName).arg(durStr));
    }
}

void DocumentViewWidget::onVideoStateChanged(QMediaPlayer::State state)
{
    if (!m_playPauseBtn) return;
    if (state == QMediaPlayer::PlayingState) {
        m_playPauseBtn->setText("⏸ 暂停");
        // 更新页面信息为文件名
        if (m_pageInfoLabel && m_mediaPlayer) {
            QString url = m_mediaPlayer->currentMedia().canonicalUrl().fileName();
            if (!url.isEmpty())
                m_pageInfoLabel->setText(QString("🎬 %1").arg(url));
        }
    } else {
        m_playPauseBtn->setText("▶ 播放");
    }
}

// ============================================================
// 右侧预览面板（QStackedWidget 支持图片/视频/PDF 三种模式）
// ============================================================
void DocumentViewWidget::showImageMode()
{
    // 初始化标注覆盖层
    if (!m_annotOverlay) {
        m_annotOverlay = new DocAnnotationOverlay(m_imageMode);
        m_annotOverlay->setGeometry(m_imageMode->rect());
        m_annotOverlay->show();
    }

    m_previewStack->setCurrentWidget(m_imageMode);
    // 同步标注层大小
    QTimer::singleShot(0, this, [this]() {
        if (m_annotOverlay && m_imageMode) {
            m_annotOverlay->setGeometry(m_imageMode->rect());
            // ★ 同步底图大小，确保绘图区域正确
            if (m_annotOverlay->m_drawingPixmap.size() != m_imageMode->size()
                && m_imageMode->size().isValid()) {
                QPixmap newPm(m_imageMode->size());
                newPm.fill(Qt::transparent);
                // 将旧内容绘制到新底图上
                if (!m_annotOverlay->m_drawingPixmap.isNull()) {
                    QPainter pp(&newPm);
                    pp.drawPixmap(0, 0, m_annotOverlay->m_drawingPixmap);
                }
                m_annotOverlay->m_drawingPixmap = newPm;
            }
        }
    });

    // 隐藏视频播放器
    if (m_mediaPlayer) {
        m_mediaPlayer->stop();
    }
}

// ============================================================
// ffplay 嵌入辅助方法
// ============================================================
QString DocumentViewWidget::findFfplay()
{
    QStringList candidates;
    QString appDir = QCoreApplication::applicationDirPath();
    candidates << appDir + "/ffplay.exe"
               << appDir + "/ffmpeg/ffplay.exe"
               << "E:/Qt开发/FFMPEG下载/ffmpeg-7.0-full_build-shared/bin/ffplay.exe"
               << "C:/ffmpeg/bin/ffplay.exe"
               << "C:/Program Files/ffmpeg/bin/ffplay.exe";

    QProcess proc;
    proc.start("where", QStringList() << "ffplay");
    proc.waitForFinished(2000);
    QString pathResult = QString::fromLocal8Bit(proc.readAllStandardOutput()).trimmed();
    if (!pathResult.isEmpty()) {
        QStringList lines = pathResult.split('\n');
        if (!lines.isEmpty()) candidates.prepend(lines.first().trimmed());
    }

    for (const QString& p : candidates) {
        if (QFileInfo::exists(p)) return p;
    }
    return QString();
}

void DocumentViewWidget::startFfplayEmbed(const QString& videoPath)
{
    killFfplayProcess();
    m_currentVideoPath = videoPath;

    QString ffplay = findFfplay();
    if (ffplay.isEmpty()) {
        QMessageBox::warning(this, "ffplay 未找到",
            "无法找到 ffplay.exe。\n请将 ffplay.exe 放在程序目录下。");
        return;
    }

    m_usingFfplay = true;

    // 获取视频容器尺寸作为初始窗口大小
    int w = m_videoContainer ? m_videoContainer->width() : 960;
    int h = m_videoContainer ? m_videoContainer->height() : 540;
    if (w < 100) w = 960;
    if (h < 100) h = 540;

    m_ffplayProcess = new QProcess(this);
    QStringList args;
    args << "-noborder"        // 无边框（后续由嵌入容器控制）
         << "-autoexit"        // 播放结束自动退出
         << "-x" << QString::number(w)
         << "-y" << QString::number(h);
    // 如果有 seek 偏移，添加 -ss 参数
    if (m_ffplaySeekOffset > 0) {
        args << "-ss" << QString::number(m_ffplaySeekOffset / 1000.0, 'f', 1);
    }
    args << videoPath;

    // 记录启动时间（用于进度追踪）
    m_ffplayStartTime = QDateTime::currentMSecsSinceEpoch();

    m_ffplayProcess->start(ffplay, args);

    if (!m_ffplayProcess->waitForStarted(3000)) {
        QMessageBox::warning(this, "播放失败", "无法启动 ffplay 进程。");
        m_usingFfplay = false;
        return;
    }

    // 启动进度更新定时器（每250ms更新一次）
    if (!m_ffplayPosTimer) {
        m_ffplayPosTimer = new QTimer(this);
        m_ffplayPosTimer->setInterval(250);
        connect(m_ffplayPosTimer, &QTimer::timeout, this, &DocumentViewWidget::onFfplayPosTick);
    }
    m_ffplayPosTimer->start();

    // 自动收起左侧面板，让视频在文档视图区全屏显示
    if (!m_leftCollapsed) {
        toggleLeftPanel();
    }

    // 给 ffplay 一点时间创建 SDL 窗口，然后尝试嵌入
    QTimer::singleShot(400, this, &DocumentViewWidget::tryEmbedFfplayWindow);
}

void DocumentViewWidget::tryEmbedFfplayWindow()
{
    if (!m_ffplayProcess || !m_videoContainer) {
        killFfplayProcess();
        return;
    }

    DWORD targetPid = (DWORD)m_ffplayProcess->processId();
    HWND foundHwnd = nullptr;

    // 枚举顶层窗口，找到属于 ffplay 进程的 SDL_app 窗口
    struct EnumData { DWORD pid; HWND result; } data = { targetPid, nullptr };

    EnumWindows([](HWND hwnd, LPARAM lparam) -> BOOL {
        EnumData* d = (EnumData*)lparam;
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid == d->pid) {
            wchar_t cls[256] = {};
            GetClassNameW(hwnd, cls, 255);
            if (wcsstr(cls, L"SDL_app") || wcsstr(cls, L"FFplay")) {
                d->result = hwnd;
                return FALSE;  // 找到即停止
            }
        }
        return TRUE;
    }, (LPARAM)&data);

    foundHwnd = data.result;

    if (!foundHwnd) {
        // 窗口还没出现，再等 300ms 重试（最多重试 5 次）
        static int retryCount = 0;
        if (retryCount < 5) {
            retryCount++;
            QTimer::singleShot(300, this, &DocumentViewWidget::tryEmbedFfplayWindow);
            return;
        }
        retryCount = 0;
        QMessageBox::warning(this, "嵌入失败",
            "ffplay 窗口未在预期时间内出现，无法嵌入。");
        killFfplayProcess();
        return;
    }

    m_ffplayHwnd = foundHwnd;

    // ── 嵌入到 Qt 容器 ──────────────────────────────────────
    HWND containerHwnd = (HWND)m_videoContainer->winId();
    SetParent(foundHwnd, containerHwnd);

    // 移除标题栏/边框，变为普通子窗口
    LONG style = GetWindowLongW(foundHwnd, GWL_STYLE);
    style &= ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU | WS_DLGFRAME);
    style |= WS_CHILD;
    SetWindowLongW(foundHwnd, GWL_STYLE, style);

    // 移除扩展样式的边框
    LONG exStyle = GetWindowLongW(foundHwnd, GWL_EXSTYLE);
    exStyle &= ~(WS_EX_DLGMODALFRAME | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE);
    SetWindowLongW(foundHwnd, GWL_EXSTYLE, exStyle);

    // 调整到容器大小
    RECT rc;
    GetClientRect(containerHwnd, &rc);
    SetWindowPos(foundHwnd, HWND_TOP, 0, 0,
                 rc.right - rc.left, rc.bottom - rc.top,
                 SWP_FRAMECHANGED | SWP_SHOWWINDOW);

    // 隐藏 QVideoWidget，显示嵌入容器
    if (m_videoWidget) m_videoWidget->hide();
    m_videoContainer->show();

    // 更新播放按钮状态
    if (m_playPauseBtn) m_playPauseBtn->setText("⏸ 暂停");
    if (m_pageInfoLabel) {
        QString fileName = QFileInfo(m_currentVideoPath).fileName();
        m_pageInfoLabel->setText(QString("🎬 %1  [ffplay 内嵌]").arg(fileName));
    }

    // 监听进程结束
    connect(m_ffplayProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this](int, QProcess::ExitStatus) {
        killFfplayProcess();
    });

    // 安装 resize 事件过滤器（容器大小变化时同步调整 ffplay 窗口）
    m_videoContainer->installEventFilter(this);
}

void DocumentViewWidget::killFfplayProcess()
{
    m_usingFfplay = false;

    // 停止进度定时器
    if (m_ffplayPosTimer) {
        m_ffplayPosTimer->stop();
    }
    m_ffplaySeekOffset = 0;  // 重置 seek 偏移

    if (m_ffplayHwnd) {
        // 恢复为普通窗口（防止父窗口销毁时连带销毁）
        SetParent((HWND)m_ffplayHwnd, nullptr);
        m_ffplayHwnd = nullptr;
    }

    if (m_ffplayProcess) {
        m_ffplayProcess->disconnect();
        if (m_ffplayProcess->state() != QProcess::NotRunning) {
            m_ffplayProcess->terminate();
            if (!m_ffplayProcess->waitForFinished(2000)) {
                m_ffplayProcess->kill();
                m_ffplayProcess->waitForFinished(1000);
            }
        }
        m_ffplayProcess->deleteLater();
        m_ffplayProcess = nullptr;
    }

    // 恢复 QMediaPlayer 视频控件显示
    if (m_videoWidget) m_videoWidget->show();
    if (m_videoContainer) m_videoContainer->hide();

    if (m_playPauseBtn) m_playPauseBtn->setText("▶ 播放");
    if (m_pageInfoLabel && !m_currentVideoPath.isEmpty()) {
        QString fileName = QFileInfo(m_currentVideoPath).fileName();
        m_pageInfoLabel->setText(QString("🎬 %1").arg(fileName));
    }

    // 恢复左侧面板（如果之前被自动收起）
    if (m_leftCollapsed) {
        toggleLeftPanel();
    }
}

void DocumentViewWidget::onFfplayPosTick()
{
    if (!m_usingFfplay || !m_ffplayProcess) return;

    // 计算已播放时间 = (当前时间 - 启动时间) + seek 偏移量
    qint64 elapsed = QDateTime::currentMSecsSinceEpoch() - m_ffplayStartTime;
    qint64 totalPos = elapsed + m_ffplaySeekOffset;

    // 更新滑块（不触发 sliderMoved 信号）
    if (m_videoSlider && !m_videoSlider->isSliderDown()) {
        m_videoSlider->blockSignals(true);
        m_videoSlider->setValue(static_cast<int>(totalPos));
        m_videoSlider->blockSignals(false);
    }

    // 更新时间标签
    if (m_videoTimeLabel) {
        QString cur = QTime(0, 0, 0).addMSecs(static_cast<int>(totalPos)).toString("mm:ss");
        // 估算总时长：如果已知用 m_ffplayDuration，否则用当前滑块最大值
        qint64 dur = m_ffplayDuration > 0 ? m_ffplayDuration : m_videoSlider->maximum();
        QString tol = QTime(0, 0, 0).addMSecs(static_cast<int>(dur)).toString("mm:ss");
        m_videoTimeLabel->setText(cur + " / " + tol);
    }
}

void DocumentViewWidget::seekFfplay(qint64 positionMs)
{
    if (!m_usingFfplay || m_currentVideoPath.isEmpty()) return;

    // 记录新的 seek 位置
    m_ffplaySeekOffset = positionMs;
    QString videoPath = m_currentVideoPath;

    // 暂停进度定时器
    if (m_ffplayPosTimer) {
        m_ffplayPosTimer->stop();
    }

    // 清理当前 ffplay 窗口和进程
    if (m_ffplayHwnd) {
        SetParent((HWND)m_ffplayHwnd, nullptr);
        m_ffplayHwnd = nullptr;
    }
    if (m_ffplayProcess) {
        m_ffplayProcess->disconnect();
        if (m_ffplayProcess->state() != QProcess::NotRunning) {
            m_ffplayProcess->terminate();
            if (!m_ffplayProcess->waitForFinished(2000)) {
                m_ffplayProcess->kill();
                m_ffplayProcess->waitForFinished(1000);
            }
        }
        m_ffplayProcess->deleteLater();
        m_ffplayProcess = nullptr;
    }

    // 直接重启 ffplay，跳过 killFfplayProcess 的面板恢复逻辑
    QString ffplay = findFfplay();
    if (ffplay.isEmpty()) return;

    int w = m_videoContainer ? m_videoContainer->width() : 960;
    int h = m_videoContainer ? m_videoContainer->height() : 540;
    if (w < 100) w = 960;
    if (h < 100) h = 540;

    m_ffplayProcess = new QProcess(this);
    QStringList args;
    args << "-noborder"
         << "-autoexit"
         << "-x" << QString::number(w)
         << "-y" << QString::number(h)
         << "-ss" << QString::number(m_ffplaySeekOffset / 1000.0, 'f', 1)
         << videoPath;

    m_ffplayStartTime = QDateTime::currentMSecsSinceEpoch();

    m_ffplayProcess->start(ffplay, args);
    if (!m_ffplayProcess->waitForStarted(3000)) {
        m_usingFfplay = false;
        return;
    }

    // 重启进度定时器
    m_ffplayPosTimer->start();

    // 重新嵌入
    QTimer::singleShot(400, this, &DocumentViewWidget::tryEmbedFfplayWindow);
}

void DocumentViewWidget::showVideoMode(const QString& filePath)
{
    // 确保 m_previewStack 已初始化
    if (!m_previewStack) return;

    if (!m_videoMode) {
        m_videoMode = new QWidget(m_previewStack);
        m_videoMode->setStyleSheet("background:#1a1a1a;");
        m_previewStack->addWidget(m_videoMode);

        QVBoxLayout* vLayout = new QVBoxLayout(m_videoMode);
        vLayout->setContentsMargins(0, 0, 0, 0);
        vLayout->setSpacing(0);

        // FFmpeg 视频播放 widget（包含画面 + 控制条）
        m_ffmpegPlayer = new FfmpegVideoWidget(m_videoMode);
        m_ffmpegPlayer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        vLayout->addWidget(m_ffmpegPlayer, 1);

        // 转发 ffmpegPlayer 的进度信号到 pageInfoLabel
        connect(m_ffmpegPlayer, &FfmpegVideoWidget::durationChanged,
                this, [this](qint64 durMs) {
            if (m_pageInfoLabel) {
                QString fileName = QFileInfo(m_currentVideoPath).fileName();
                QString dur = QTime(0,0,0).addMSecs(static_cast<int>(durMs)).toString("m:ss");
                m_pageInfoLabel->setText(QString("🎬 %1  时长 %2").arg(fileName).arg(dur));
            }
        });
    }

    // 切换到视频页面
    m_previewStack->setCurrentWidget(m_videoMode);
    m_currentVideoPath = QFileInfo(filePath).absoluteFilePath();

    // 加载并自动播放
    m_ffmpegPlayer->openFile(m_currentVideoPath);
    m_ffmpegPlayer->play();

    QString fileName = QFileInfo(filePath).fileName();
    if (m_pageInfoLabel)
        m_pageInfoLabel->setText(QString("🎬 %1  正在加载...").arg(fileName));
}




// ============================================================
// showPdfMode - 使用 pdftoppm.exe 将 PDF 转为图片后显示
// pdftoppm.exe + 所有依赖 DLL 位于可执行文件同目录
// ============================================================
void DocumentViewWidget::showPdfMode(const QString& filePath)
{
    QString absPath = QFileInfo(filePath).absoluteFilePath();
    QString fileName = QFileInfo(filePath).fileName();

    if (m_pageInfoLabel)
        m_pageInfoLabel->setText(QString("📄 正在渲染 PDF：%1 ...").arg(fileName));
    QApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 50);

    // ── 查找 pdftoppm.exe ─────────────────────────────────────
    // 优先在可执行文件同目录查找（debug\ / release\ 下应已预先拷贝全套 DLL）
    QString appDir = QDir::toNativeSeparators(
        QCoreApplication::applicationDirPath());
    QString pdftoppm = appDir + "\\pdftoppm.exe";
    if (!QFileInfo::exists(pdftoppm)) {
        // 回退：源码目录 third_party（适用于 qmake/cmake 直接构建的情况）
        QStringList candidates;
        candidates << QDir::cleanPath(appDir + "\\..\\third_party\\poppler\\poppler-24.08.0\\Library\\bin\\pdftoppm.exe")
                   << QDir::cleanPath(appDir + "\\..\\..\\third_party\\poppler\\poppler-24.08.0\\Library\\bin\\pdftoppm.exe")
                   << QDir::cleanPath(appDir + "\\..\\..\\..\\third_party\\poppler\\poppler-24.08.0\\Library\\bin\\pdftoppm.exe");
        for (const QString& c : candidates) {
            if (QFileInfo::exists(c)) { pdftoppm = c; break; }
        }
    }

    if (!QFileInfo::exists(pdftoppm)) {
        QMessageBox::critical(this, "PDF 渲染失败",
            QString("找不到 pdftoppm.exe\n\n请将 Poppler bin 目录下所有 DLL 和 pdftoppm.exe\n拷贝到：\n%1").arg(appDir));
        if (m_pageInfoLabel)
            m_pageInfoLabel->setText("❌ 找不到 pdftoppm.exe");
        return;
    }

    // ── 建立临时输出目录 ────────────────────────────────────────
    QTemporaryDir tmpDir;
    tmpDir.setAutoRemove(true);
    if (!tmpDir.isValid()) {
        QMessageBox::critical(this, "PDF 渲染失败", "无法创建临时目录，请检查磁盘空间");
        if (m_pageInfoLabel)
            m_pageInfoLabel->setText("❌ 临时目录创建失败");
        return;
    }
    // 输出前缀，pdftoppm 会生成 prefix-001.png, prefix-002.png ...
    QString outPrefix = QDir::toNativeSeparators(tmpDir.path() + "/p");

    // ── 启动 pdftoppm 进程 ────────────────────────────────────
    // 必须将工作目录设为 appDir，确保 pdftoppm.exe 能从同目录加载所有 DLL
    QProcess proc;
    proc.setWorkingDirectory(appDir);   // ← 关键：让 pdftoppm 能找到 DLL

    QStringList args;
    args << "-r" << "150"                               // 150 DPI
         << "-png"                                       // 输出 PNG
         << QDir::toNativeSeparators(absPath)            // 输入 PDF（原生路径）
         << outPrefix;                                   // 输出前缀
    proc.start(pdftoppm, args);

    if (!proc.waitForStarted(8000)) {
        QString hint = QString("pdftoppm 启动失败（错误码 %1）\n路径：%2")
            .arg(proc.error()).arg(pdftoppm);
        QMessageBox::critical(this, "PDF 渲染失败", hint);
        if (m_pageInfoLabel)
            m_pageInfoLabel->setText("❌ pdftoppm 启动失败");
        return;
    }

    // 等待转换（最长 120 秒），期间保持 UI 响应
    while (!proc.waitForFinished(300)) {
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 100);
        if (proc.state() == QProcess::NotRunning) break;
    }

    // ── 检查退出状态 ──────────────────────────────────────────
    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
        // 同时收集 stdout 和 stderr，pdftoppm 有时把错误写到 stdout
        QString errOut = QString::fromLocal8Bit(proc.readAllStandardError()).trimmed();
        QString stdOut = QString::fromLocal8Bit(proc.readAllStandardOutput()).trimmed();
        QString detail = QString("退出码：%1\nstderr：%2\nstdout：%3\n\nPDF：%4\npdftoppm：%5")
            .arg(proc.exitCode())
            .arg(errOut.isEmpty() ? "(空)" : errOut)
            .arg(stdOut.isEmpty() ? "(空)" : stdOut)
            .arg(absPath)
            .arg(pdftoppm);
        QMessageBox::critical(this, "PDF 转换失败", detail);
        if (m_pageInfoLabel)
            m_pageInfoLabel->setText(QString("❌ PDF 转换失败（exit %1）").arg(proc.exitCode()));
        return;
    }

    // ── 读取生成的 PNG ────────────────────────────────────────
    QDir dir(tmpDir.path());
    QStringList pngFiles = dir.entryList({"*.png"}, QDir::Files, QDir::Name);

    if (pngFiles.isEmpty()) {
        QMessageBox::critical(this, "PDF 渲染失败",
            QString("pdftoppm 运行成功但没有生成 PNG 文件\nPDF：%1").arg(absPath));
        if (m_pageInfoLabel)
            m_pageInfoLabel->setText(QString("❌ PDF 渲染无输出：%1").arg(fileName));
        return;
    }

    // ── 加载图片并切换显示 ─────────────────────────────────────
    QList<QPixmap> pages;
    pages.reserve(pngFiles.size());
    for (const QString& f : pngFiles) {
        QPixmap px(tmpDir.path() + "/" + f);
        if (!px.isNull())
            pages.append(px);
    }

    if (pages.isEmpty()) {
        if (m_pageInfoLabel)
            m_pageInfoLabel->setText(QString("❌ 图片加载失败：%1").arg(fileName));
        return;
    }

    showImageMode();
    loadPages(pages);

    if (m_pageInfoLabel)
        m_pageInfoLabel->setText(
            QString("📄 %1  共 %2 页（Poppler 150 DPI）").arg(fileName).arg(pages.size()));
}



// ============================================================
// PPT 文件展示
// 优先级：PowerPoint COM 静默导出图片 → LibreOffice 转 PDF → 回退提示
// ============================================================
void DocumentViewWidget::showPptMode(const QString& filePath)
{
    if (!m_previewStack) return;

    // ★ 如果有正在进行的转换，先终止
    if (m_pptConvertProcess) {
        m_pptConvertProcess->disconnect();
        if (m_pptConvertProcess->state() != QProcess::NotRunning) {
            m_pptConvertProcess->kill();
            m_pptConvertProcess->waitForFinished(3000);
        }
        m_pptConvertProcess->deleteLater();
        m_pptConvertProcess = nullptr;
    }

    QString fileName = QFileInfo(filePath).fileName();
    m_pageInfoLabel->setText(QString("📊 正在转换 %1 ...请稍候").arg(fileName));

    QString absPath = QFileInfo(filePath).absoluteFilePath();
    // 缓存目录以文件名为子目录（同一文件多次打开可复用）
    QString tempBase = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/wb_ppt";
    QString imgOutDir = tempBase + "/" + QFileInfo(filePath).baseName();
    QDir().mkpath(imgOutDir);

    // 保存到成员变量，供异步回调使用
    m_pptOutputDir = imgOutDir;
    m_pptFileName  = fileName;
    m_pptAbsPath   = absPath;

    // ── 方案1：PowerShell + PowerPoint COM 静默导出为 PNG（异步）─────────
    QString absPathWin  = absPath;  absPathWin.replace("/", "\\");
    QString imgOutDirWin = imgOutDir; imgOutDirWin.replace("/", "\\");

    QString psScript;
    psScript += "$ErrorActionPreference = 'Stop'\n";
    psScript += "Add-Type -AssemblyName Microsoft.Office.Interop.PowerPoint -ErrorAction SilentlyContinue\n";
    psScript += "$pptApp = New-Object -ComObject 'PowerPoint.Application'\n";
    psScript += "$pptApp.Visible = 0\n";
    psScript += QString("$pptPath = '%1'\n").arg(absPathWin);
    psScript += QString("$outDir  = '%1'\n").arg(imgOutDirWin);
    psScript += "New-Item -ItemType Directory -Force -Path $outDir | Out-Null\n";
    psScript += "$ppt = $pptApp.Presentations.Open($pptPath, $true, $true, $false)\n";
    psScript += "$ppt.Export($outDir, 'PNG', 1920, 1080)\n";
    psScript += "$ppt.Close()\n";
    psScript += "$pptApp.Quit()\n";
    psScript += "[System.Runtime.InteropServices.Marshal]::ReleaseComObject($pptApp) | Out-Null\n";
    psScript += "[GC]::Collect()\n";

    QTextCodec* utf16le = QTextCodec::codecForName("UTF-16LE");
    QByteArray psUtf16  = utf16le->fromUnicode(psScript);
    QString    psBase64 = QString::fromLatin1(psUtf16.toBase64());

    m_pptConvertProcess = new QProcess(this);
    m_pptConvertProcess->setProcessChannelMode(QProcess::MergedChannels);
    m_pptConvertProcess->start("powershell", QStringList()
                 << "-NoProfile"
                 << "-ExecutionPolicy" << "Bypass"
                 << "-NonInteractive"
                 << "-WindowStyle" << "Hidden"
                 << "-EncodedCommand" << psBase64);

    // ★ 异步完成回调：不阻塞 UI 线程
    connect(m_pptConvertProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this](int exitCode, QProcess::ExitStatus exitStatus) {
        // 清理进程对象
        m_pptConvertProcess->deleteLater();
        m_pptConvertProcess = nullptr;

        // 检查是否成功
        if (exitStatus == QProcess::NormalExit && exitCode == 0) {
            QDir imgDirObj(m_pptOutputDir);
            QStringList pngFiles = imgDirObj.entryList(
                QStringList() << "*.png" << "*.PNG", QDir::Files, QDir::Name);
            if (!pngFiles.isEmpty()) {
                QList<QPixmap> pages;
                for (const QString& png : pngFiles) {
                    QPixmap pix(m_pptOutputDir + "/" + png);
                    if (!pix.isNull()) pages.append(pix);
                }
                if (!pages.isEmpty()) {
                    loadPages(pages);
                    showImageMode();
                    m_pageInfoLabel->setText(
                        QString("📊 %1  共 %2 页").arg(m_pptFileName).arg(pages.size()));
                    return;
                }
            }
        }

        // 方案1失败，尝试方案2（LibreOffice）
        startPptLibreOfficeFallback();
    });

    // ★ 进程启动失败时也尝试备选方案
    connect(m_pptConvertProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
        m_pptConvertProcess->deleteLater();
        m_pptConvertProcess = nullptr;
        startPptLibreOfficeFallback();
    });
}

// ============================================================
// PPT 方案2：LibreOffice 转 PDF（异步备选）
// ============================================================
void DocumentViewWidget::startPptLibreOfficeFallback()
{
    QString tempBase = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/wb_ppt";
    QString outPdf  = tempBase + "/" + QFileInfo(m_pptAbsPath).baseName() + ".pdf";

    QStringList sofficeCandidates;
    sofficeCandidates << "C:/Program Files/LibreOffice/program/soffice.exe"
                      << "C:/Program Files (x86)/LibreOffice/program/soffice.exe"
                      << "soffice";
    QString sofficePath;
    for (const QString& p : sofficeCandidates) {
        if (p == "soffice" || QFileInfo(p).exists()) {
            sofficePath = p; break;
        }
    }

    if (sofficePath.isEmpty()) {
        showPptFallbackPage();
        return;
    }

    m_pageInfoLabel->setText(QString("📊 正在通过 LibreOffice 转换 %1 ...").arg(m_pptFileName));

    // 清理旧的转换进程
    if (m_pptConvertProcess) {
        m_pptConvertProcess->disconnect();
        if (m_pptConvertProcess->state() != QProcess::NotRunning) {
            m_pptConvertProcess->kill();
            m_pptConvertProcess->waitForFinished(3000);
        }
        m_pptConvertProcess->deleteLater();
        m_pptConvertProcess = nullptr;
    }

    m_pptConvertProcess = new QProcess(this);
    m_pptConvertProcess->setWorkingDirectory(tempBase);
    m_pptConvertProcess->start(sofficePath, QStringList()
                 << "--headless" << "--convert-to" << "pdf"
                 << "--outdir" << tempBase << m_pptAbsPath);

    connect(m_pptConvertProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, outPdf](int exitCode, QProcess::ExitStatus exitStatus) {
        m_pptConvertProcess->deleteLater();
        m_pptConvertProcess = nullptr;

        if (exitStatus == QProcess::NormalExit && exitCode == 0 && QFileInfo::exists(outPdf)) {
            m_pageInfoLabel->setText(QString("📊 已转换，正在加载：%1").arg(m_pptFileName));
            showPdfMode(outPdf);
        } else {
            showPptFallbackPage();
        }
    });

    connect(m_pptConvertProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
        m_pptConvertProcess->deleteLater();
        m_pptConvertProcess = nullptr;
        showPptFallbackPage();
    });
}

// ============================================================
// PPT 回退页面：两种方案都不可用
// ============================================================
void DocumentViewWidget::showPptFallbackPage()
{
    if (!m_pdfMode) {
        m_pdfMode = new QWidget();
        m_pdfMode->setStyleSheet("background:#525659;");
        QVBoxLayout* vLayout = new QVBoxLayout(m_pdfMode);
        vLayout->setContentsMargins(0, 0, 0, 0);
        m_pdfView = new QWebEngineView(m_pdfMode);
        m_pdfView->setContextMenuPolicy(Qt::NoContextMenu);
        m_pdfView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        vLayout->addWidget(m_pdfView, 1);
        m_previewStack->addWidget(m_pdfMode);
    }
    m_previewStack->setCurrentWidget(m_pdfMode);
    m_pdfView->setHtml(QString(
        "<html><body style='margin:0;padding:0;background:#e3f2fd;"
        "display:flex;align-items:center;justify-content:center;"
        "height:100vh;font-family:sans-serif;'>"
        "<div style='text-align:center;padding:32px;max-width:480px;"
        "background:white;border-radius:12px;box-shadow:0 2px 12px rgba(0,0,0,0.1);'>"
        "<div style='font-size:60px;margin-bottom:16px;'>&#128202;</div>"
        "<div style='font-size:17px;font-weight:bold;color:#1a73e8;margin-bottom:10px;'>%1</div>"
        "<div style='font-size:13px;color:#555;line-height:1.8;'>"
        "预览 PPT/PPTX 需要安装以下软件之一：<br>"
        "&#10004; <b>Microsoft PowerPoint</b>（推荐，已安装可自动转换）<br>"
        "&#10004; <b>LibreOffice</b>（免费备选）"
        " <a href='https://www.libreoffice.org/download/libreoffice/' "
        "style='color:#4285f4;'>点击下载</a><br><br>"
        "安装后重新打开此文件即可正常预览。"
        "</div></div></body></html>").arg(m_pptFileName.toHtmlEscaped()));
    m_pageInfoLabel->setText(QString("📊 %1（需安装 PowerPoint 或 LibreOffice）").arg(m_pptFileName));
}

// ============================================================
// 检查作业功能
// ============================================================

QPixmap DocumentViewWidget::captureCurrentPage() const
{
    // 优先截取可见内容
    if (m_previewStack) {
        QWidget* cur = m_previewStack->currentWidget();
        if (cur) return cur->grab();
    }
    if (m_imageMode) return m_imageMode->grab();
    return QPixmap();
}

void DocumentViewWidget::onCheckHomework()
{
    if (m_checkingHomework) {
        QMessageBox::information(this, "检查作业", "正在检查中，请稍候...");
        return;
    }

    // 截取当前页面
    QPixmap snapshot = captureCurrentPage();
    if (snapshot.isNull()) {
        QMessageBox::warning(this, "检查作业",
            "当前没有可检查的文档页面。\n请先打开一个文档（图片/PDF）。");
        return;
    }

    // 检查作业对话框
    QDialog dlg(this);
    dlg.setWindowTitle("📝 检查作业");
    dlg.setMinimumWidth(400);
    dlg.setStyleSheet(
        "QDialog { background:#fff; }"
        "QLabel { font-size:13px; color:#333; }"
        "QPushButton { border-radius:6px; padding:8px 20px; font-size:13px; }"
        "QComboBox { border:1px solid #e2e6ea; border-radius:6px; padding:4px 8px; font-size:13px; }"
        "QLineEdit { border:1px solid #e2e6ea; border-radius:6px; padding:6px 12px; font-size:13px; }"
    );

    QVBoxLayout* lay = new QVBoxLayout(&dlg);
    lay->setSpacing(10);
    lay->setContentsMargins(20, 16, 20, 16);

    QLabel* titleLbl = new QLabel("🤖 AI智能批改作业", &dlg);
    titleLbl->setStyleSheet("font-size:15px; font-weight:bold; color:#1a73e8;");
    titleLbl->setAlignment(Qt::AlignCenter);
    lay->addWidget(titleLbl);

    // ── 学科选择 ──
    QHBoxLayout* subjRow = new QHBoxLayout();
    subjRow->addWidget(new QLabel("学科：", &dlg));
    QComboBox* subjBox = new QComboBox(&dlg);
    QStringList subjects  = {"📚 综合", "🧮 数学", "📐 物理", "🧪 化学", "📜 语文", "📖 英语", "🌍 地理"};
    QStringList subjectIds= {"综合",   "数学",   "物理",   "化学",   "语文",   "英语",   "地理"};
    for (const QString& s : subjects) subjBox->addItem(s);
    subjBox->setCurrentIndex(0);
    subjRow->addWidget(subjBox, 1);
    lay->addLayout(subjRow);

    // ── 模型选择 ──
    QHBoxLayout* modelRow = new QHBoxLayout();
    modelRow->addWidget(new QLabel("模型：", &dlg));
    QComboBox* modelBox = new QComboBox(&dlg);
    // 预设模型列表（无需 API Key 也可以展示选项，用户填入 Key 后生效）
    modelBox->addItem("🤖 Kimi (moonshot-v1-8k-vision)",      "kimi");
    modelBox->addItem("🐳 DeepSeek-V3",                        "deepseek");
    modelBox->addItem("🌟 通义千问 VL (qwen-vl-plus)",         "qwen");
    // 任务18：豆包 —— Key / 端点 / 模型 / 提示词全部读 config/whiteboard.ini 的 [AI] 段
    modelBox->addItem("🫘 豆包 Doubao（火山方舟 · 读 whiteboard.ini）", "doubao");
    // 根据已保存的 apiKey 判断默认选中
    if (m_aiApiKey.startsWith("ark-") ||
        WBSettings::instance().aiApiKey().startsWith("ark-")) {
        modelBox->setCurrentIndex(3);   // 方舟 Key 形如 ark-xxxxxxxx-...
    } else if (m_aiApiKey.contains("moonshot")) {
        modelBox->setCurrentIndex(0);
    } else if (m_aiApiKey.startsWith("sk-") && !m_aiApiKey.isEmpty()) {
        modelBox->setCurrentIndex(1);
    } else {
        modelBox->setCurrentIndex(0);   // 默认 Kimi
    }
    modelRow->addWidget(modelBox, 1);
    lay->addLayout(modelRow);

    // ── API Key 输入 ──
    QLabel* apiLbl = new QLabel("API Key：", &dlg);
    lay->addWidget(apiLbl);
    QLineEdit* apiEdit = new QLineEdit(&dlg);
    apiEdit->setPlaceholderText("填入对应模型的 API Key（sk-...）");
    apiEdit->setEchoMode(QLineEdit::Password);
    if (!m_aiApiKey.isEmpty()) apiEdit->setText(m_aiApiKey);
    lay->addWidget(apiEdit);

    // API Key 提示
    QLabel* keyHint = new QLabel(
        "💡 申请地址：<a href='https://platform.moonshot.cn'>Kimi</a>  "
        "<a href='https://platform.deepseek.com'>DeepSeek</a>  "
        "<a href='https://dashscope.aliyun.com'>通义千问</a>  "
        "<a href='https://console.volcengine.com/ark'>豆包(火山方舟)</a>", &dlg);
    keyHint->setTextFormat(Qt::RichText);
    keyHint->setOpenExternalLinks(true);
    keyHint->setStyleSheet("color:#888; font-size:11px;");
    lay->addWidget(keyHint);

    // ── 按钮行 ──
    lay->addSpacing(6);
    QHBoxLayout* btnRow = new QHBoxLayout();
    QPushButton* cancelBtn = new QPushButton("取消", &dlg);
    cancelBtn->setStyleSheet("background:#f1f3f4; color:#666; border:1px solid #e2e6ea;");
    QPushButton* checkBtn = new QPushButton("🚀 开始批改", &dlg);
    checkBtn->setStyleSheet(
        "QPushButton { background:#4285f4; color:white; border:none; }"
        "QPushButton:hover { background:#1a73e8; }"
        "QPushButton:pressed { background:#0d47a1; }");
    btnRow->addStretch();
    btnRow->addWidget(cancelBtn);
    btnRow->addWidget(checkBtn);
    lay->addLayout(btnRow);

    connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(checkBtn,  &QPushButton::clicked, &dlg, &QDialog::accept);

    if (dlg.exec() != QDialog::Accepted) return;

    // 保存 API Key 和模型选择
    QString newKey = apiEdit->text().trimmed();
    if (!newKey.isEmpty()) {
        m_aiApiKey = newKey;
    }
    m_aiModelId = modelBox->currentData().toString();   // "kimi" / "deepseek" / "qwen"

    QString subject = subjectIds.value(subjBox->currentIndex(), "综合");
    submitHomeworkToAI(snapshot, subject);
}

void DocumentViewWidget::submitHomeworkToAI(const QPixmap& snapshot, const QString& subject)
{
    m_checkingHomework = true;

    // 显示等待对话框
    QDialog* waitDlg = new QDialog(this);
    waitDlg->setWindowTitle("AI批改中...");
    waitDlg->setMinimumWidth(300);
    waitDlg->setStyleSheet("QDialog { background:#fff; } QLabel { font-size:14px; }");
    QVBoxLayout* wLay = new QVBoxLayout(waitDlg);
    QLabel* waitLbl = new QLabel("🤖 AI正在批改作业，请稍候...\n通常需要5-15秒", waitDlg);
    waitLbl->setAlignment(Qt::AlignCenter);
    waitLbl->setStyleSheet("color:#333; padding:20px; line-height:1.8;");
    wLay->addWidget(waitLbl);
    waitDlg->show();

    // 将图片转为 base64
    QByteArray imgBytes;
    QBuffer buf(&imgBytes);
    buf.open(QIODevice::WriteOnly);
    snapshot.save(&buf, "PNG");
    buf.close();
    QString base64Img = QString::fromLatin1(imgBytes.toBase64());

    // 根据用户选择的模型和 API Key 决定请求地址
    QString apiKey = m_aiApiKey;
    QString apiUrl;
    QString modelId;
    QString modelLabel;

    // m_aiModelId: "kimi" / "deepseek" / "qwen" / "doubao"
    QString chosenModel = m_aiModelId.isEmpty() ? "kimi" : m_aiModelId;

    // 任务18：豆包专用参数（读 config/whiteboard.ini 的 [AI] 段）
    bool    useDoubao      = false;
    QString sysPrompt;                      // DoubaoSystemPrompt
    bool    enableThinking = false;         // EnableThinking

    if (chosenModel == "kimi") {
        apiUrl     = "https://api.moonshot.cn/v1/chat/completions";
        modelId    = "moonshot-v1-8k-vision-preview";
        modelLabel = "Kimi";
    } else if (chosenModel == "deepseek") {
        apiUrl     = "https://api.deepseek.com/chat/completions";
        modelId    = "deepseek-chat";
        modelLabel = "DeepSeek";
    } else if (chosenModel == "doubao") {
        // 豆包（火山方舟）：端点由 DoubaoBaseUrl 规范化而来，模型取 DoubaoChatModel
        useDoubao  = true;
        apiUrl     = WBSettings::instance().aiChatEndpoint();   // 永不为空
        modelId    = WBSettings::instance().aiChatModel();
        if (modelId.isEmpty()) modelId = WBSettings::instance().aiVisionModel();
        if (modelId.isEmpty()) modelId = WBSettings::instance().aiModelName();
        if (modelId.isEmpty()) modelId = "doubao-seed-2-1-turbo-260628";  // 兜底
        if (apiKey.isEmpty()) apiKey = WBSettings::instance().aiApiKey(); // 对话框没填就用 ini 的
        sysPrompt      = WBSettings::instance().aiSystemPrompt();
        enableThinking = WBSettings::instance().aiEnableThinking();
        modelLabel     = QString("豆包 %1").arg(modelId);
    } else {
        // qwen
        apiUrl     = "https://dashscope.aliyuncs.com/compatible-mode/v1/chat/completions";
        modelId    = "qwen-vl-plus";
        modelLabel = "通义千问 VL";
    }

    // 构建提示词
    QString prompt = QString(
        "你是一位%1学科的专业老师，请认真批改这份作业。\n"
        "请按以下格式输出批改结果：\n\n"
        "【总体评价】\n（简要描述作业整体质量）\n\n"
        "【得分】: XX / 100分\n\n"
        "【批改详情】\n"
        "（逐题列出：题号、是否正确、错误原因、正确解法）\n\n"
        "【改进建议】\n"
        "（针对学生薄弱点给出具体学习建议）\n\n"
        "请用中文回答，语言亲切、鼓励，适合中学生阅读。"
    ).arg(subject);

    // 构建 JSON 请求体
    QJsonObject requestBody;
    requestBody["model"] = modelId;
    // 豆包开启思考时推理 token 也计入 max_tokens，留足额度防止答案被截断
    requestBody["max_tokens"] = useDoubao ? 4096 : 2048;

    // 任务18：豆包 —— 按 EnableThinking 开关思考模式
    if (useDoubao) {
        QJsonObject thinking;
        thinking["type"] = enableThinking ? "enabled" : "disabled";
        requestBody["thinking"] = thinking;
    }

    QJsonArray messages;
    // 任务18：豆包 —— 先注入 ini 里的系统提示词（DoubaoSystemPrompt）
    if (useDoubao && !sysPrompt.trimmed().isEmpty()) {
        QJsonObject sysMsg;
        sysMsg["role"]    = "system";
        sysMsg["content"] = sysPrompt;
        messages.append(sysMsg);
    }
    QJsonObject userMsg;
    userMsg["role"] = "user";

    // 多模态内容（图片 + 文字）
    //   豆包 seed 系列（含 turbo / evolving / 2-0-mini）全部支持图像理解，一并带上图片
    const bool modelSupportsVision =
        modelId.contains("vl") || modelId.contains("vision") ||
        modelId.contains("vl_") || useDoubao;
    QJsonArray contentArr;
    if (!base64Img.isEmpty() && modelSupportsVision) {
        QJsonObject imgPart;
        imgPart["type"] = "image_url";
        QJsonObject imgUrlObj;
        imgUrlObj["url"] = "data:image/png;base64," + base64Img;
        imgPart["image_url"] = imgUrlObj;
        contentArr.append(imgPart);
    }
    QJsonObject textPart;
    textPart["type"] = "text";
    textPart["text"] = prompt;
    contentArr.append(textPart);

    userMsg["content"] = contentArr;
    messages.append(userMsg);
    requestBody["messages"] = messages;

    QJsonDocument doc(requestBody);
    QByteArray requestData = doc.toJson();

    // ── 任务18：豆包走 WinHTTP 后端（无 OpenSSL 依赖），其余厂商保持原 QNetworkAccessManager ──
    if (useDoubao) {
        if (apiKey.isEmpty()) {
            waitDlg->close();
            waitDlg->deleteLater();
            m_checkingHomework = false;
            onCheckHomeworkResult(
                "❌ 未配置豆包 API Key\n\n"
                "请在 config/whiteboard.ini 的 [AI] apiKey= 填入方舟 API Key（形如 ark-xxxx），"
                "或在本对话框的输入框里填入。", false);
            return;
        }

        QHash<QString, QString> headers;
        headers["Content-Type"]  = "application/json; charset=utf-8";
        headers["Authorization"] = QString("Bearer %1").arg(apiKey);

        QPointer<QDialog> safeWaitDlg(waitDlg);
        LOG_INFO(QString("AI批改：豆包请求 → 端点=%1，模型=%2，图片=%3，思考=%4")
                 .arg(apiUrl, modelId)
                 .arg(base64Img.isEmpty() ? "无" : "有")
                 .arg(enableThinking ? "开" : "关"));

        wb::HttpClient::postJson(apiUrl, requestData, headers, this,
            [this, safeWaitDlg](const wb::HttpResponse& resp) {
                if (safeWaitDlg) {
                    safeWaitDlg->close();
                    safeWaitDlg->deleteLater();
                }
                m_checkingHomework = false;

                if (!resp.error.isEmpty()) {
                    onCheckHomeworkResult("❌ 请求失败：" + resp.error, false);
                    return;
                }
                const QString bodyText = resp.bodyText();
                if (resp.statusCode < 200 || resp.statusCode >= 300) {
                    QString msg = bodyText;
                    QJsonDocument errDoc = QJsonDocument::fromJson(resp.body);
                    if (errDoc.isObject() && errDoc.object().contains("error")) {
                        msg = errDoc.object()["error"].toObject()["message"].toString();
                    }
                    onCheckHomeworkResult(
                        QString("❌ 请求失败（HTTP %1）：%2").arg(resp.statusCode).arg(msg), false);
                    return;
                }

                QJsonDocument resDoc = QJsonDocument::fromJson(resp.body);
                if (resDoc.isObject()) {
                    QJsonArray choices = resDoc.object()["choices"].toArray();
                    if (!choices.isEmpty()) {
                        const QString content =
                            choices[0].toObject()["message"].toObject()["content"].toString();
                        if (content.trimmed().isEmpty()) {
                            onCheckHomeworkResult(
                                "⚠️ 豆包返回内容为空（思考过程占满了 max_tokens），请重试。", false);
                        } else {
                            onCheckHomeworkResult(content, true);
                        }
                    } else {
                        onCheckHomeworkResult("AI返回格式异常：" + bodyText, false);
                    }
                } else {
                    onCheckHomeworkResult(bodyText, false);
                }
            });
        return;   // 异步：不走下面的 QNetworkAccessManager 分支
    }

    // 发送 HTTP 请求
    if (!m_netManager) {
        m_netManager = new QNetworkAccessManager(this);
    }

    QUrl reqUrl(apiUrl);
    QNetworkRequest req;
    req.setUrl(reqUrl);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QVariant("application/json"));
    req.setRawHeader("Authorization", ("Bearer " + apiKey).toUtf8());

    QNetworkReply* reply = m_netManager->post(req, requestData);

    // 使用 QPointer 防止 reply 已删除时的野指针崩溃
    QPointer<QNetworkReply> safeReply(reply);
    QPointer<QDialog> safeWaitDlg(waitDlg);

    // 超时定时器（30秒）
    QTimer* timeout = new QTimer(this);
    timeout->setSingleShot(true);
    timeout->setInterval(30000);

    // reply 完成
    connect(reply, &QNetworkReply::finished, this, [this, safeReply, safeWaitDlg, timeout, subject]() {
        timeout->stop();
        timeout->deleteLater();

        if (safeWaitDlg) {
            safeWaitDlg->close();
            safeWaitDlg->deleteLater();
        }
        m_checkingHomework = false;

        if (!safeReply) return;

        if (safeReply->error() != QNetworkReply::NoError) {
            QString errMsg;
            QByteArray data = safeReply->readAll();
            if (!data.isEmpty()) {
                QJsonDocument errDoc = QJsonDocument::fromJson(data);
                if (errDoc.isObject()) {
                    QJsonObject errObj = errDoc.object();
                    if (errObj.contains("error")) {
                        errMsg = errObj["error"].toObject()["message"].toString();
                    }
                }
            }
            if (errMsg.isEmpty()) errMsg = safeReply->errorString();
            onCheckHomeworkResult("❌ 请求失败：" + errMsg, false);
        } else {
            QByteArray responseData = safeReply->readAll();
            QJsonDocument resDoc = QJsonDocument::fromJson(responseData);
            if (resDoc.isObject()) {
                QJsonObject resObj = resDoc.object();
                QJsonArray choices = resObj["choices"].toArray();
                if (!choices.isEmpty()) {
                    QString content = choices[0].toObject()["message"].toObject()["content"].toString();
                    onCheckHomeworkResult(content, true);
                } else {
                    onCheckHomeworkResult("AI返回格式异常：" + QString::fromUtf8(responseData), false);
                }
            } else {
                onCheckHomeworkResult(QString::fromUtf8(responseData), false);
            }
        }
        safeReply->deleteLater();
    });

    // 超时处理
    connect(timeout, &QTimer::timeout, this, [this, safeReply, safeWaitDlg, timeout]() {
        timeout->deleteLater();
        if (safeReply && !safeReply->isFinished()) {
            safeReply->abort();
        }
        if (safeWaitDlg) {
            safeWaitDlg->close();
            safeWaitDlg->deleteLater();
        }
        m_checkingHomework = false;
        onCheckHomeworkResult("❌ 请求超时（30秒），请检查网络或API Key", false);
    });
    timeout->start();
}

void DocumentViewWidget::onCheckHomeworkResult(const QString& result, bool success)
{
    // 显示批改结果对话框
    QDialog* resultDlg = new QDialog(this);
    resultDlg->setWindowTitle(success ? "📝 AI批改结果" : "批改出错");
    resultDlg->setMinimumSize(560, 500);
    resultDlg->setStyleSheet(
        "QDialog { background:#fff; }"
        "QTextEdit { border:1px solid #e2e6ea; border-radius:6px; "
        "  font-size:14px; line-height:1.8; padding:12px; background:#fafafa; }"
        "QPushButton { border-radius:6px; padding:8px 20px; font-size:13px; }");

    QVBoxLayout* lay = new QVBoxLayout(resultDlg);
    lay->setContentsMargins(20, 16, 20, 16);
    lay->setSpacing(12);

    // 标题栏
    QLabel* titleLbl = new QLabel(success ? "🤖 AI批改完成" : "⚠️ 批改遇到问题", resultDlg);
    titleLbl->setStyleSheet(
        success ? "font-size:16px; font-weight:bold; color:#1a73e8;"
                : "font-size:16px; font-weight:bold; color:#d32f2f;");
    titleLbl->setAlignment(Qt::AlignCenter);
    lay->addWidget(titleLbl);

    // 如果没有 API Key，显示配置提示
    if (!success && result.contains("请求失败") && m_aiApiKey.isEmpty()) {
        QLabel* hint = new QLabel(
            "💡 <b>如何配置API Key</b><br>"
            "检查作业功能需要大模型API，支持以下服务：<br>"
            "• <a href='https://platform.moonshot.cn'>Kimi (Moonshot)</a> - 国内最优视觉理解<br>"
            "• <a href='https://www.deepseek.com'>DeepSeek</a> - 高性价比<br>"
            "• <a href='https://dashscope.aliyun.com'>通义千问 VL</a> - 阿里云服务<br>"
            "<br>点击「检查作业」按钮时，在弹窗中填写您的API Key即可。",
            resultDlg);
        hint->setTextFormat(Qt::RichText);
        hint->setOpenExternalLinks(true);
        hint->setWordWrap(true);
        hint->setStyleSheet(
            "background:#fff8e1; border:1px solid #ffe082; border-radius:6px;"
            "padding:12px; font-size:13px; color:#333; line-height:1.6;");
        lay->addWidget(hint);
    }

    // 结果文本
    QTextEdit* textEdit = new QTextEdit(resultDlg);
    textEdit->setReadOnly(true);
    textEdit->setPlainText(result);
    lay->addWidget(textEdit, 1);

    // 按钮行
    QHBoxLayout* btnRow = new QHBoxLayout();

    QPushButton* copyBtn = new QPushButton("📋 复制", resultDlg);
    copyBtn->setStyleSheet("background:#f1f3f4; color:#333; border:1px solid #e2e6ea;");
    connect(copyBtn, &QPushButton::clicked, resultDlg, [textEdit]() {
        QApplication::clipboard()->setText(textEdit->toPlainText());
    });

    QPushButton* closeBtn = new QPushButton("关闭", resultDlg);
    closeBtn->setStyleSheet("background:#4285f4; color:white; border:none;");
    connect(closeBtn, &QPushButton::clicked, resultDlg, &QDialog::accept);

    btnRow->addStretch();
    btnRow->addWidget(copyBtn);
    btnRow->addWidget(closeBtn);
    lay->addLayout(btnRow);

    resultDlg->setAttribute(Qt::WA_DeleteOnClose);
    resultDlg->show();
}




