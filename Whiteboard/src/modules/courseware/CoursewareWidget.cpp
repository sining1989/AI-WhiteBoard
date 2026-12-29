#include "CoursewareWidget.h"
#include <QApplication>
#include <QFileInfo>
#include <QDir>
#include <QFile>
#include <QWebEngineSettings>
#include <QFileDialog>
#include <QInputDialog>
#include <QMessageBox>
#include <QStandardPaths>
#include <QKeyEvent>
#include <QEvent>
#include <QPainter>
#include <QPen>
#include <QBrush>
#include <QBuffer>
#include <QHash>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QImageReader>
#include <QUrlQuery>
#include <QDateTime>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsPixmapItem>
#include <QRegularExpression>
#include <QLineEdit>
#include <QScrollArea>
#include <QTextDocument>   // Qt::mightBeRichText（任务19：判断是否按富文本渲染）
#include <QHideEvent>      // 任务19：hideEvent 收起解析结果浮窗

#include "core/Logger.h"
#include "core/WBSettings.h"
#include "core/HttpClient.h"   // 任务15：WinHTTP HTTPS 客户端（不依赖 OpenSSL）
#include "FunctionPlotter.h"   // 任务13：解析公式 → 在右侧绘制函数图形
#include "AnalysisResultWindow.h"  // 任务19：右侧可缩放/可关闭的解析结果浮窗

// PenStyleTool 是 WhiteboardScene 实际画笔实现，
// 演示视图（m_presentScene）必须挂一个 PenStyleTool，
// 否则 Tool_Drawing 时 m_penStyleTool == nullptr，画笔不会显示任何东西。
#include "tools/PenStyleTool.h"

// ============================================================
// CoursewareWidget 实现
// 左侧学科导航 + 右侧 WebEngine 渲染 HTML5 互动课件
// ============================================================

// 获取课件 HTML 文件路径（相对于可执行文件）
static QString coursewareFile(const QString& name) {
    // 优先从可执行文件所在目录的 courseware 子目录加载
    QString appDir = QApplication::applicationDirPath();
    return appDir + "/courseware/" + name;
}

// ============================================================
// 任务17：判断一次响应是否属于"该模型/接入点在本账号下不可用"
//   方舟在这种情况下的典型返回：
//     404 {"error":{"code":"InvalidEndpointOrModel.NotFound",
//                   "message":"The model or endpoint xxx does not exist
//                              or you do not have access to it."}}
//     403 no permission（模型未开通）
//   命中后应当自动换下一个候选模型重试，而不是直接失败。
// ============================================================
static bool isModelUnavailable(int statusCode, const QString& body)
{
    if (statusCode == 404) return true;                    // 模型/接入点不存在
    if (statusCode == 403) return true;                    // 无权限（通常是没开通）

    const QString b = body.toLower();
    const bool bodySaysModel =
        b.contains("invalidendpointormodel") ||
        b.contains("modelnotfound") ||
        b.contains("does not exist") ||
        b.contains("not have access") ||
        b.contains("not activated") ||
        b.contains("unopened");
    if (statusCode == 400 && bodySaysModel) return true;   // 个别情况用 400 报模型无效
    return false;
}

// ============================================================
// 顶部工具栏样式（与主工具栏风格一致）
// ============================================================
static const char* CW_TOOLBAR_QSS =
    "QToolBar { background:#ffffff; border-bottom:1px solid #e2e6ea; spacing:2px; padding:3px 8px; }"
    "QToolButton { border-radius:5px; padding:4px 8px; font-size:13px; color:#3c4146; "
    "border:none; background:transparent; min-height:32px; }"
    "QToolButton:hover { background:#f1f3f4; color:#4285f4; }"
    "QToolButton:checked { background:#e8f0fe; color:#1a73e8; }"
    "QToolButton:pressed { background:#d2e3fc; }";

// 左侧面板样式
static const char* CW_LEFT_QSS =
    "QWidget { background:#fafafa; }"
    "QListWidget { border:none; background:#fafafa; outline:none; }"
    "QListWidget::item { padding:10px 12px; border-radius:6px; margin:2px 6px; "
    "font-size:13px; color:#3c4146; }"
    "QListWidget::item:hover { background:#e8f0fe; color:#1a73e8; }"
    "QListWidget::item:selected { background:#d2e3fc; color:#1a73e8; }"
    "QComboBox { border:1px solid #e2e6ea; border-radius:6px; padding:6px 12px; "
    "background:#fff; font-size:13px; color:#3c4146; }"
    "QComboBox:hover { border-color:#4285f4; }"
    "QComboBox::drop-down { border:none; width:20px; }";

CoursewareWidget::CoursewareWidget(QWidget* parent)
    : QWidget(parent)
{
    setupUI();
    initCourseMap();
    // 任务10 任务6：默认展示化学课件列表（index=0）
    onSubjectChanged(0);
}

void CoursewareWidget::setupUI()
{
    // 垂直布局：顶部工具栏 + 下方主体
    QVBoxLayout* main = new QVBoxLayout(this);
    main->setContentsMargins(0, 0, 0, 0);
    main->setSpacing(0);

    // ── 顶部工具栏 ──────────────────────────────────────
    setupTopBar();
    main->addWidget(m_toolbar);

    // ── 主体：左侧可伸缩面板 + 收缩按钮 + 右侧 WebEngine ───
    QWidget* body = new QWidget(this);
    body->setStyleSheet("background:#f5f5f5;");
    QHBoxLayout* bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    // 左侧导航（课件中心标题 + 添加/导出按钮 + 课件列表）
    setupLeftPanel();
    bodyLayout->addWidget(m_leftPanel);

    // ── 收缩按钮（14px 竖条，点击展开/收起左侧面板）────────
    m_collapseBtn = new QToolButton(body);
    m_collapseBtn->setFixedWidth(14);
    m_collapseBtn->setMinimumHeight(60);
    m_collapseBtn->setText("◀");
    m_collapseBtn->setToolTip("收起/展开课件面板");
    m_collapseBtn->setStyleSheet(
        "QToolButton {"
        "  background:#ffffff; border:none; border-left:1px solid #e2e6ea;"
        "  color:#666; font-size:11px; padding:0;"
        "  min-height:60px;"
        "}"
        "QToolButton:hover { background:#e8f0fe; color:#1a73e8; }"
    );
    m_collapseBtn->setCursor(Qt::PointingHandCursor);
    m_collapseBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    connect(m_collapseBtn, &QToolButton::clicked, this, &CoursewareWidget::onToggleLeftPanel);
    bodyLayout->addWidget(m_collapseBtn);

    // 右侧 WebEngine 渲染区
    setupRightPanel();
    bodyLayout->addWidget(m_rightPanel, 1);

    // 初始化收缩动画
    m_collapseAnim = new QPropertyAnimation(m_leftPanel, "maximumWidth", this);
    m_collapseAnim->setDuration(250);
    m_collapseAnim->setEasingCurve(QEasingCurve::OutCubic);

    main->addWidget(body, 1);
}

void CoursewareWidget::setupTopBar()
{
    m_toolbar = new QToolBar("课件中心", this);
    m_toolbar->setIconSize(QSize(20, 20));
    m_toolbar->setFixedHeight(44);
    m_toolbar->setStyleSheet(CW_TOOLBAR_QSS);
    m_toolbar->setMovable(false);

    // 返回白板
    QAction* actBack = m_toolbar->addAction("⬅ 白板");
    actBack->setToolTip("返回白板视图");
    connect(actBack, &QAction::triggered, this, &CoursewareWidget::returnToWhiteboardRequested);

    m_toolbar->addSeparator();

    // ── 缩放按钮组（任务11 任务2：改为顶部工具栏风格，与其他按钮一致）────────────
    QWidget* zoomPanel = new QWidget(m_toolbar);
    zoomPanel->setStyleSheet("background: transparent;");
    QHBoxLayout* zl = new QHBoxLayout(zoomPanel);
    zl->setContentsMargins(0, 0, 0, 0);
    zl->setSpacing(2);

    // 图标+文字左右结构（与其他QToolButton按钮风格一致）
    auto makeCwZoomBtn = [&](const QString& icon, const QString& label, const QString& tip, void (CoursewareWidget::*slot)()) -> QToolButton* {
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

    zl->addWidget(makeCwZoomBtn("+", "放大", "放大课件", &CoursewareWidget::onZoomIn));
    zl->addWidget(makeCwZoomBtn("−", "缩小", "缩小课件", &CoursewareWidget::onZoomOut));
    zl->addWidget(makeCwZoomBtn("⇲", "重置", "重置缩放", &CoursewareWidget::onZoomReset));

    m_toolbar->addWidget(zoomPanel);
    m_toolbar->addSeparator();

    // 任务14：撤销 / 重做 / 清空（替代原"全屏"按钮）
    //   按 m_rightStack->currentIndex() 路由：
    //     index=0 课件 → 灰显（暂不作用于 WebEngineView）
    //     index=1 演示 → 操作 m_presentScene（基于 QUndoStack）
    //     index=2 AI结果 → 灰显
    m_undoAction = m_toolbar->addAction("↶ 撤销");
    m_undoAction->setToolTip("撤销上一步绘制（仅作用于演示绘图视图）");
    m_undoAction->setShortcut(QKeySequence::Undo);
    m_undoAction->setVisible(false);  // 任务16 Round2：默认隐藏，仅演示时显示
    connect(m_undoAction, &QAction::triggered, this, &CoursewareWidget::onUndo);

    m_redoAction = m_toolbar->addAction("↷ 重做");
    m_redoAction->setToolTip("重做被撤销的步骤（仅作用于演示绘图视图）");
    m_redoAction->setShortcut(QKeySequence::Redo);
    m_redoAction->setVisible(false);  // 任务16 Round2：默认隐藏，仅演示时显示
    connect(m_redoAction, &QAction::triggered, this, &CoursewareWidget::onRedo);

    m_clearAction = m_toolbar->addAction("🗑 清空");
    m_clearAction->setToolTip("清空演示绘图视图的全部内容（含圈选/函数图形）");
    m_clearAction->setVisible(false);  // 任务16 Round2：默认隐藏，仅演示时显示
    connect(m_clearAction, &QAction::triggered, this, &CoursewareWidget::onClearView);

    // ── 课件演示（任务11 Round2 任务3）─────────────────────────
    // 位置：紧贴"全屏"按钮右边；点击进入可手写 + 框选 + 大模型解析模式
    m_presentationAction = m_toolbar->addAction("🎬 演示");
    m_presentationAction->setToolTip("课件演示：进入可手写视图，框选区域由豆包大模型解析");
    connect(m_presentationAction, &QAction::triggered,
            this, &CoursewareWidget::onPresentationMode);

    // 退出演示（仅演示模式下显示）
    m_exitPresentationAction = m_toolbar->addAction("⬅ 退出演示");
    m_exitPresentationAction->setToolTip("退出演示模式，回到普通课件视图");
    m_exitPresentationAction->setVisible(false);
    connect(m_exitPresentationAction, &QAction::triggered,
            this, &CoursewareWidget::onExitPresentationMode);

    // 居中标题
    QWidget* spacer1 = new QWidget(this);
    spacer1->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_toolbar->addWidget(spacer1);

    QLabel* titleLabel = new QLabel("📚 课件中心", this);
    titleLabel->setStyleSheet("color:#333; font-size:14px; font-weight:bold; padding:0 12px;");
    m_toolbar->addWidget(titleLabel);

    QWidget* spacer2 = new QWidget(this);
    spacer2->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_toolbar->addWidget(spacer2);

    m_toolbar->addSeparator();

    // 添加到白板
    QAction* actInsert = m_toolbar->addAction("📌 插入白板");
    actInsert->setToolTip("将当前课件截图插入到白板");
    connect(actInsert, &QAction::triggered, this, &CoursewareWidget::onInsertToWhiteboard);
}

void CoursewareWidget::setupLeftPanel()
{
    m_leftPanel = new QWidget(this);
    m_leftPanel->setFixedWidth(m_leftPanelWidth);
    m_leftPanel->setStyleSheet(CW_LEFT_QSS);
    m_leftPanel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);

    QVBoxLayout* leftLayout = new QVBoxLayout(m_leftPanel);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(0);

    // ── 课件中心标题栏 ──────────────────────────────────
    QWidget* header = new QWidget(m_leftPanel);
    header->setFixedHeight(44);
    header->setStyleSheet(
        "QWidget { background:#ffffff; border-bottom:1px solid #e2e6ea; }");
    QHBoxLayout* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(12, 0, 12, 0);

    QLabel* centerLabel = new QLabel("📚 课件中心", header);
    centerLabel->setStyleSheet(
        "color:#1a73e8; font-size:14px; font-weight:bold; background:transparent;");
    headerLayout->addWidget(centerLabel);
    headerLayout->addStretch();

    // 添加课件按钮
    QPushButton* addBtn = new QPushButton("➕ 添加", header);
    addBtn->setFixedHeight(28);
    addBtn->setStyleSheet(
        "QPushButton { background:#e8f0fe; color:#1a73e8; border:none; "
        "border-radius:4px; padding:0 10px; font-size:12px; font-weight:bold; }"
        "QPushButton:hover { background:#d2e3fc; }");
    addBtn->setCursor(Qt::PointingHandCursor);
    connect(addBtn, &QPushButton::clicked, this, &CoursewareWidget::onAddCourseware);
    headerLayout->addWidget(addBtn);

    // 导出课件按钮
    QPushButton* exportBtn = new QPushButton("📤 导出", header);
    exportBtn->setFixedHeight(28);
    exportBtn->setStyleSheet(
        "QPushButton { background:#e8f0fe; color:#1a73e8; border:none; "
        "border-radius:4px; padding:0 10px; font-size:12px; font-weight:bold; }"
        "QPushButton:hover { background:#d2e3fc; }");
    exportBtn->setCursor(Qt::PointingHandCursor);
    connect(exportBtn, &QPushButton::clicked, this, &CoursewareWidget::onExportCourseware);
    headerLayout->addWidget(exportBtn);

    leftLayout->addWidget(header);

    // ── 主体：学科选择 + 课件列表 ──────────────────────────
    QWidget* body = new QWidget(m_leftPanel);
    body->setStyleSheet("background:#fafafa;");
    QVBoxLayout* bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(8, 8, 8, 8);
    bodyLayout->setSpacing(6);

    // 学科选择
    m_subjectCombo = new QComboBox(body);
    m_subjectCombo->addItem("🧪 化学", "chem");
    m_subjectCombo->addItem("🔬 物理", "phys");
    m_subjectCombo->addItem("📐 数学", "math");
    m_subjectCombo->addItem("📜 语文", "chinese");
    m_subjectCombo->addItem("📖 英语", "english");
    connect(m_subjectCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &CoursewareWidget::onSubjectChanged);
    bodyLayout->addWidget(m_subjectCombo);

    // 课件列表
    m_courseList = new QListWidget(body);
    m_courseList->setSpacing(3);
    m_courseList->setStyleSheet(
        "QListWidget { border:none; background:#fafafa; outline:none; }"
        "QListWidget::item { padding:9px 12px; border-radius:6px; margin:1px 0; "
        "font-size:13px; color:#3c4146; }"
        "QListWidget::item:hover { background:#e8f0fe; color:#1a73e8; }"
        "QListWidget::item:selected { background:#d2e3fc; color:#1a73e8; }");
    connect(m_courseList, &QListWidget::itemClicked,
            this, [this](QListWidgetItem* item) {
        int row = m_courseList->row(item);
        onCourseItemClicked(row);
    });
    bodyLayout->addWidget(m_courseList, 1);

    // 课件目录说明
    QLabel* hintLabel = new QLabel(
        "💡 点击上方课件列表\n"
        "   查看对应学科内容\n"
        "   支持动画互动演示", body);
    hintLabel->setStyleSheet(
        "color:#999; font-size:11px; padding:8px; "
        "background:#f0f0f0; border-radius:6px; line-height:1.8;");
    bodyLayout->addWidget(hintLabel);

    leftLayout->addWidget(body, 1);
}

void CoursewareWidget::setupRightPanel()
{
    m_rightPanel = new QWidget(this);
    m_rightPanel->setStyleSheet("background:#1a1a2e;");

    QVBoxLayout* rightLayout = new QVBoxLayout(m_rightPanel);
    rightLayout->setContentsMargins(0, 0, 0, 0);

    // ── 右侧 QStackedWidget：0=WebEngineView课件 1=DrawingView演示 2=AI结果 ──
    m_rightStack = new QStackedWidget(m_rightPanel);

    // 第 0 页：WebEngineView 渲染课件 HTML
    m_webView = new QWebEngineView(m_rightStack);
    m_webView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_webView->settings()->setAttribute(QWebEngineSettings::PluginsEnabled, true);
    m_webView->settings()->setAttribute(QWebEngineSettings::JavascriptEnabled, true);
    m_webView->settings()->setAttribute(QWebEngineSettings::LocalContentCanAccessFileUrls, true);
    m_webView->settings()->setAttribute(QWebEngineSettings::LocalStorageEnabled, true);
    m_webView->setStyleSheet("background:#1a1a2e;");

    // 加载首页
    QString indexPath = coursewareFile("index.html");
    if (QFileInfo::exists(indexPath)) {
        m_webView->setUrl(QUrl::fromLocalFile(indexPath));
    } else {
        m_webView->setHtml(
            "<html><body style='margin:0;display:flex;align-items:center;"
            "justify-content:center;height:100vh;background:#1a1a2e;font-family:sans-serif;'>"
            "<div style='text-align:center;color:#aaa;'>"
            "<div style='font-size:64px;margin-bottom:16px;'>📚</div>"
            "<div style='font-size:20px;color:#fff;margin-bottom:8px;'>课件中心</div>"
            "<div style='font-size:14px;'>请从左侧选择学科开始学习</div>"
            "</div></body></html>");
    }
    m_rightStack->addWidget(m_webView);   // index 0

    // 第 1 页：演示模式绘图视图（WhiteboardScene + WhiteboardView）
    m_presentScene = new WhiteboardScene(this);
    m_presentView = new WhiteboardView(m_presentScene, m_rightStack);
    m_presentView->setRenderHint(QPainter::Antialiasing, true);
    m_presentView->setStyleSheet("background:#ffffff; border:none;");
    m_presentView->setBackgroundBrush(QBrush(QColor("#ffffff")));
    m_presentScene->setBackgroundBrush(QBrush(QColor("#ffffff")));
    m_presentView->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);

    // ── 关键：给演示视图挂上 PenStyleTool，否则 Tool_Drawing 不画任何东西 ──
    // MainWindow 创建主白板时也是同样的两步：new PenStyleTool + scene->setPenStyleTool()
    m_presentPenTool = new PenStyleTool(m_presentScene, this);
    m_presentScene->setPenStyleTool(m_presentPenTool);
    m_presentScene->setPenColor(QColor("#1a73e8"));
    m_presentScene->setPenWidth(3.0);
    m_presentPenTool->setColor(QColor("#1a73e8"));
    m_presentPenTool->setBaseWidth(3.0);
    m_presentPenTool->setOpacity(1.0);

    // 安装场景事件过滤器，把鼠标事件接给 CoursewareWidget（演示模式自定义框选/演示）
    m_presentView->viewport()->installEventFilter(this);

    // 第 2 页：AI 解析结果视图
    m_aiResultPage = new QWidget(m_rightStack);
    m_aiResultPage->setStyleSheet("background:#fafafa;");
    QVBoxLayout* aiLayout = new QVBoxLayout(m_aiResultPage);
    aiLayout->setContentsMargins(16, 16, 16, 16);
    aiLayout->setSpacing(10);

    QLabel* aiTitle = new QLabel("🤖 豆包大模型解析结果", m_aiResultPage);
    aiTitle->setStyleSheet(
        "color:#1a73e8; font-size:15px; font-weight:bold; padding:8px 12px;"
        "background:#e8f0fe; border-radius:6px;");
    aiLayout->addWidget(aiTitle);

    // ── 任务17：顶部操作条 —— 返回演示视图（错误页的兜底出口）+ 自动探测 ──
    //   进入演示模式后左侧面板整体隐藏，AI 结果页如果没有返回入口，
    //   用户会卡在这一页无法回到白板书写，所以这里必须有一个显式返回按钮。
    QHBoxLayout* aiTopBar = new QHBoxLayout();
    aiTopBar->setSpacing(8);

    m_aiBackBtn = new QPushButton("← 返回演示视图", m_aiResultPage);
    m_aiBackBtn->setCursor(Qt::PointingHandCursor);
    m_aiBackBtn->setToolTip("回到右侧演示绘图区，继续书写 / 右键圈选");
    m_aiBackBtn->setStyleSheet(
        "QPushButton { background:#1a73e8; color:#ffffff; border:none;"
        "border-radius:6px; padding:8px 18px; font-size:13px; font-weight:bold; }"
        "QPushButton:hover { background:#1765cc; }"
        "QPushButton:pressed { background:#14539f; }");
    connect(m_aiBackBtn, &QPushButton::clicked,
            this, &CoursewareWidget::onBackToPresentation);
    aiTopBar->addWidget(m_aiBackBtn);

    m_aiProbeBtn = new QPushButton("🔄 自动探测可用模型", m_aiResultPage);
    m_aiProbeBtn->setCursor(Qt::PointingHandCursor);
    m_aiProbeBtn->setToolTip("依次尝试内置的豆包多模态模型，直到找到本账号可用的那个");
    m_aiProbeBtn->setStyleSheet(
        "QPushButton { background:#ffffff; color:#1a73e8; border:1px solid #d2e3fc;"
        "border-radius:6px; padding:8px 16px; font-size:13px; }"
        "QPushButton:hover { background:#f1f6ff; }"
        "QPushButton:disabled { color:#aaa; border-color:#eee; background:#fafafa; }");
    connect(m_aiProbeBtn, &QPushButton::clicked,
            this, &CoursewareWidget::onAutoProbeModels);
    aiTopBar->addWidget(m_aiProbeBtn);

    // ── 任务19：停止解析 ────────────────────────────────────
    //   解析是异步长请求（视觉大模型 5~30s），用户必须能中途结束：
    //   点它 → cancel() 立刻中断底层 WinHTTP 请求 → 解析按钮恢复可用。
    m_aiStopBtn = new QPushButton("⏹ 停止解析", m_aiResultPage);
    m_aiStopBtn->setCursor(Qt::PointingHandCursor);
    m_aiStopBtn->setToolTip("立即结束本次解析（中断正在进行的网络请求），结束后可重新解析");
    m_aiStopBtn->setStyleSheet(
        "QPushButton { background:#fdecea; color:#c62828; border:1px solid #f5c6c2;"
        "border-radius:6px; padding:8px 16px; font-size:13px; font-weight:bold; }"
        "QPushButton:hover { background:#f9d9d6; }"
        "QPushButton:disabled { background:#fafafa; color:#bbb; border-color:#eee; }");
    connect(m_aiStopBtn, &QPushButton::clicked,
            this, &CoursewareWidget::onStopAnalyze);
    m_aiStopBtn->setEnabled(false);       // 只有解析中才可用
    aiTopBar->addWidget(m_aiStopBtn);

    aiTopBar->addStretch(1);
    aiLayout->addLayout(aiTopBar);

    // ── 任务17：模型 / 接入点手动填写行（免改 ini、免得重启）────────────
    QHBoxLayout* aiModelBar = new QHBoxLayout();
    aiModelBar->setSpacing(8);

    QLabel* modelCap = new QLabel("模型 / 接入点：", m_aiResultPage);
    modelCap->setStyleSheet("color:#5f6368; font-size:12px;");
    aiModelBar->addWidget(modelCap);

    m_aiModelEdit = new QLineEdit(m_aiResultPage);
    m_aiModelEdit->setPlaceholderText(
        "ep-2024xxxx-xxxxx（接入点 ID，最稳）或 doubao-seed-1-6-vision-250815");
    m_aiModelEdit->setText(WBSettings::instance().aiModelName());
    m_aiModelEdit->setToolTip("填方舟控制台的【接入点 ID】最稳妥；填完点右侧按钮即时生效");
    m_aiModelEdit->setStyleSheet(
        "QLineEdit { border:1px solid #e2e6ea; border-radius:6px; padding:7px 10px;"
        "background:#ffffff; font-size:12px; color:#3c4146; }"
        "QLineEdit:focus { border-color:#4285f4; }");
    connect(m_aiModelEdit, &QLineEdit::returnPressed,
            this, &CoursewareWidget::onSaveModelAndRetry);
    aiModelBar->addWidget(m_aiModelEdit, 1);

    m_aiSaveModelBtn = new QPushButton("保存并重试", m_aiResultPage);
    m_aiSaveModelBtn->setCursor(Qt::PointingHandCursor);
    m_aiSaveModelBtn->setStyleSheet(
        "QPushButton { background:#e8f0fe; color:#1a73e8; border:none;"
        "border-radius:6px; padding:8px 16px; font-size:12px; font-weight:bold; }"
        "QPushButton:hover { background:#d2e3fc; }");
    connect(m_aiSaveModelBtn, &QPushButton::clicked,
            this, &CoursewareWidget::onSaveModelAndRetry);
    aiModelBar->addWidget(m_aiSaveModelBtn);

    aiLayout->addLayout(aiModelBar);

    // ── 结果正文：放进滚动区（错误页含服务端原文 + 多个链接，会很长）────
    m_aiResultLabel = new QLabel(
        "请在演示视图上框选一个区域，然后点击浮动工具栏的「解析」按钮，"
        "系统会将框选内容发送给豆包多模态模型进行解析。",
        m_aiResultPage);
    m_aiResultLabel->setWordWrap(true);
    // 任务16 Round2：允许链接被点击（含 file:// 与 http(s)://，外部链接用系统浏览器打开）
    m_aiResultLabel->setTextInteractionFlags(
        Qt::TextSelectableByMouse | Qt::LinksAccessibleByMouse);
    m_aiResultLabel->setOpenExternalLinks(true);
    m_aiResultLabel->setStyleSheet(
        "QLabel { color:#333; font-size:14px; padding:16px; "
        "background:white; border:1px solid #e2e6ea; border-radius:8px;"
        "line-height:1.6; }");
    m_aiResultLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);

    QScrollArea* aiScroll = new QScrollArea(m_aiResultPage);
    aiScroll->setWidgetResizable(true);
    aiScroll->setFrameShape(QFrame::NoFrame);
    aiScroll->setStyleSheet("QScrollArea { background:transparent; }");
    aiScroll->setWidget(m_aiResultLabel);
    aiLayout->addWidget(aiScroll, 1);

    QLabel* aiHint = new QLabel(
        "💡 提示：解析失败时可直接在上方填写【接入点 ID】后点「保存并重试」，"
        "或点「自动探测可用模型」让程序自己找；模型 ID 会写回 config/whiteboard.ini。",
        m_aiResultPage);
    aiHint->setWordWrap(true);
    aiHint->setStyleSheet("color:#999; font-size:11px; padding:4px 8px;");
    aiLayout->addWidget(aiHint);

    m_rightStack->addWidget(m_presentView);   // index 1
    m_rightStack->addWidget(m_aiResultPage);  // index 2

    rightLayout->addWidget(m_rightStack, 1);

    // 默认显示 WebView（普通课件模式）
    m_rightStack->setCurrentIndex(0);

    // 任务14：监听 rightStack 页切换，路由撤销/重做/清空按钮可用性
    connect(m_rightStack, &QStackedWidget::currentChanged,
            this, &CoursewareWidget::onCurrentStackPageChanged);
    onCurrentStackPageChanged(0);

    // 任务15：豆包 API 的 HTTPS 调用改由 wb::HttpClient 负责
    //（Windows WinHTTP / 系统 Schannel，无需 OpenSSL DLL）
    LOG_INFO(QString("解析：HTTPS 后端 = %1，可用 = %2")
             .arg(wb::HttpClient::backendName())
             .arg(wb::HttpClient::isAvailable() ? "是" : "否"));
}

void CoursewareWidget::initCourseMap()
{
    // 初始化课件目录
    m_coursemap["chem"] = {
        {"chem_pour",    "🧪", "液体转移（倒液动画）",    "量筒 → 烧杯，观察液体流动"},
        {"chem_reaction","⚗️", "酸碱中和反应（pH指示剂）", "酚酞指示剂，颜色随pH变化"},
        {"chem_heating", "🔥", "加热实验动画",            "酒精灯加热，液体沸腾"},
        {"chem_ph",      "💧", "pH 值测定",               "石蕊/酚酞变色规律"}
    };
    m_coursemap["phys"] = {
        {"phys_lens",    "🔬", "凸透镜成像规律",          "拖动蜡烛，观察虚实像"},
        {"phys_wave",    "〰️", "波的干涉与衍射",           "水波干涉条纹动画"},
        {"phys_circuit", "⚡", "串联与并联电路",           "电流电压关系演示"}
    };
    m_coursemap["math"] = {
        {"math_func",    "📈", "三角函数图像",             "y=A·sin(ωx+φ) 参数动画"},
        {"math_geo",     "📐", "平面几何证明",             "勾股定理可视化证明"},
        {"math_deriv",   "➗", "导数与极值",               "切线斜率动画演示"}
    };
    m_coursemap["chinese"] = {
        {"chinese_poem", "📜", "古诗词精选",              "6首经典古诗词品读"},
        {"chinese_wenyan","📝","文言文阅读",               "实词虚词讲解"}
    };
    m_coursemap["english"] = {
        {"english_words","📖", "CET-6/考研词汇",            "18个高频核心词汇"},
        {"english_gram", "🔤", "语法专项突破",             "从句/非谓语/虚拟语气"}
    };
}

void CoursewareWidget::onSubjectChanged(int index)
{
    if (index < 0) return;
    QString subject = m_subjectCombo->itemData(index).toString();
    m_currentSubject = subject;

    // 更新课件列表
    m_courseList->clear();
    if (m_coursemap.contains(subject)) {
        for (const Lesson& lesson : m_coursemap[subject]) {
            QListWidgetItem* item = new QListWidgetItem(
                QString("%1  %2").arg(lesson.icon).arg(lesson.title), m_courseList);
            item->setToolTip(lesson.desc);
        }
    }
}

void CoursewareWidget::onCourseItemClicked(int row)
{
    if (m_currentSubject.isEmpty()) return;
    if (!m_coursemap.contains(m_currentSubject)) return;
    if (row < 0 || row >= m_coursemap[m_currentSubject].size()) return;

    const Lesson& lesson = m_coursemap[m_currentSubject][row];
    m_currentLesson = lesson.id;
    loadCoursewareHtml(m_currentSubject, lesson.id);
}

void CoursewareWidget::loadCoursewareHtml(const QString& subject, const QString& lessonId)
{
    Q_UNUSED(subject);
    QString filePath = coursewareFile(lessonId + ".html");

    if (QFileInfo::exists(filePath)) {
        m_webView->setUrl(QUrl::fromLocalFile(filePath));
    } else {
        // 课件文件不存在，显示提示
        QString msg = QString(
            "<html><body style='margin:0;display:flex;align-items:center;"
            "justify-content:center;height:100vh;background:#1a1a2e;font-family:sans-serif;'>"
            "<div style='text-align:center;color:#aaa;'>"
            "<div style='font-size:64px;margin-bottom:16px;'>📂</div>"
            "<div style='font-size:18px;color:#fff;margin-bottom:8px;'>%1</div>"
            "<div style='font-size:14px;'>课件文件未找到: %2</div>"
            "<div style='font-size:12px;color:#666;margin-top:12px;'>请将 HTML 课件文件放入 courseware 目录</div>"
            "</div></body></html>").arg(lessonId).arg(filePath);
        m_webView->setHtml(msg);
    }
}

void CoursewareWidget::onReturnClicked()
{
    emit returnToWhiteboardRequested();
}

void CoursewareWidget::onZoomIn()
{
    int idx = m_rightStack ? m_rightStack->currentIndex() : 0;
    if (idx == 0 && m_webView) {
        // 课件模式：缩放 WebEngineView
        m_webView->setZoomFactor(qMin(3.0, m_webView->zoomFactor() * 1.2));
    } else if (m_presentView) {
        // 演示模式/AI结果：缩放绘制视图
        m_presentView->zoomIn();
    }
    LOG_INFO(QString("放大：当前页=%1，scale=%2").arg(idx)
             .arg(m_presentView ? m_presentView->currentScale() : 1.0));
}

void CoursewareWidget::onZoomOut()
{
    int idx = m_rightStack ? m_rightStack->currentIndex() : 0;
    if (idx == 0 && m_webView) {
        m_webView->setZoomFactor(qMax(0.3, m_webView->zoomFactor() / 1.2));
    } else if (m_presentView) {
        m_presentView->zoomOut();
    }
    LOG_INFO(QString("缩小：当前页=%1，scale=%2").arg(idx)
             .arg(m_presentView ? m_presentView->currentScale() : 1.0));
}

void CoursewareWidget::onZoomReset()
{
    int idx = m_rightStack ? m_rightStack->currentIndex() : 0;
    if (idx == 0 && m_webView) {
        m_webView->setZoomFactor(1.0);
    } else if (m_presentView) {
        m_presentView->resetZoom();
    }
    LOG_INFO(QString("重置缩放：当前页=%1").arg(idx));
}

// ============================================================
// 任务14：撤销 / 重做 / 清空（替代原"全屏"按钮）
//   仅在 m_rightStack->currentIndex() == 1（演示绘图视图）时启用。
//   撤销 / 重做基于 WhiteboardScene 自带的 QUndoStack。
//   清空调用 clearAll() 并联动清除圈选 + 函数图形。
// ============================================================
void CoursewareWidget::onUndo()
{
    if (!m_presentScene) return;
    QUndoStack* stk = m_presentScene->undoStack();
    if (stk && stk->canUndo()) {
        stk->undo();
        // 撤销后可能让"圈选外接矩形"残留——清掉避免脏数据
        if (m_selectionRectItem && m_presentScene) {
            m_presentScene->removeItem(m_selectionRectItem);
            delete m_selectionRectItem;
            m_selectionRectItem = nullptr;
        }
        m_selectedRect = QRectF();
        // 任务19：解析按钮保持可用（无圈选时点击会提示先圈选）
        if (m_analyzeToolBtn && !m_aiPending) m_analyzeToolBtn->setEnabled(true);
        LOG_INFO(QString("撤销：剩余 %1 步可撤销").arg(stk->count()));
    }
    onCurrentStackPageChanged(m_rightStack ? m_rightStack->currentIndex() : 0);
}

void CoursewareWidget::onRedo()
{
    if (!m_presentScene) return;
    QUndoStack* stk = m_presentScene->undoStack();
    if (stk && stk->canRedo()) {
        stk->redo();
        LOG_INFO(QString("重做：剩余 %1 步可重做").arg(stk->count()));
    }
    onCurrentStackPageChanged(m_rightStack ? m_rightStack->currentIndex() : 0);
}

void CoursewareWidget::onClearView()
{
    if (!m_presentScene) return;
    if (!m_inPresentationMode && (!m_rightStack || m_rightStack->currentIndex() != 1)) return;

    m_presentScene->clearAll();           // 清掉所有绘制图元
    FunctionPlotter::clear(m_presentScene); // 任务13：连函数图形一起清

    // 圈选相关状态
    if (m_lassoPathItem) { m_presentScene->removeItem(m_lassoPathItem); delete m_lassoPathItem; m_lassoPathItem = nullptr; }
    if (m_selectionRectItem) { m_presentScene->removeItem(m_selectionRectItem); delete m_selectionRectItem; m_selectionRectItem = nullptr; }
    m_lassoPath = QPainterPath();
    m_selectedRect = QRectF();
    m_isLassoing = false;
    // 任务19：解析按钮保持可用（无圈选时点击会提示先圈选）
    if (m_analyzeToolBtn && !m_aiPending) m_analyzeToolBtn->setEnabled(true);

    onCurrentStackPageChanged(m_rightStack ? m_rightStack->currentIndex() : 0);
    LOG_INFO("清空视图区域：演示绘图已全部清除");
}

// 根据 rightStack 当前页更新撤销/重做/清空按钮的 enabled 状态
void CoursewareWidget::onCurrentStackPageChanged(int index)
{
    bool isDrawing = (index == 1) && m_presentScene;
    if (m_undoAction)  m_undoAction->setEnabled(isDrawing);
    if (m_redoAction)  m_redoAction->setEnabled(isDrawing);
    if (m_clearAction) m_clearAction->setEnabled(isDrawing);

    // 任务17：返回按钮只在"演示视图可用且当前不在演示视图"时有意义
    if (m_aiBackBtn) {
        m_aiBackBtn->setEnabled(index != 1 && m_presentView != nullptr);
    }
}

void CoursewareWidget::onInsertToWhiteboard()
{
    if (!m_webView || m_currentLesson.isEmpty()) {
        QMessageBox::information(this, "插入白板",
            "当前没有显示任何课件。\n请先在左侧选择一个课件。");
        return;
    }

    // 截取 WebEngineView 的内容
    QPixmap pixmap(m_webView->size());
    pixmap.fill(Qt::white);
    m_webView->render(&pixmap);

    // 发送信号给 MainWindow，插入到白板
    emit insertToWhiteboardRequested(pixmap);
}

// ============================================================
// 课件演示模式（任务11 Round2 任务3）
// 点击顶部"🎬 演示"按钮 → 右侧切换到可手写绘图视图
//   左侧：浮动工具栏（仅"框选"和"演示"两个按钮）
//   右侧：白板场景（WhiteboardScene），可鼠标画线 + 拖矩形框选
//   点击"演示"后：截取框选区域 → 调豆包 vision API → 显示在最右侧
// ============================================================

void CoursewareWidget::onPresentationMode()
{
    if (m_inPresentationMode) return;
    enterPresentationMode();
}

void CoursewareWidget::onExitPresentationMode()
{
    if (!m_inPresentationMode) return;
    exitPresentationMode();
}

void CoursewareWidget::enterPresentationMode()
{
    m_inPresentationMode = true;
    LOG_INFO("CoursewareWidget: 进入课件演示模式");

    // ── 1. 右侧切换到可手写绘图视图 ─────────────────────────
    m_rightStack->setCurrentIndex(1);
    // 设置白板场景为绘图工具（钢笔风格），允许自由书写
    if (m_presentScene) {
        m_presentScene->setCurrentTool(WhiteboardScene::Tool_Drawing);
        m_presentScene->setPenColor(QColor("#1a73e8"));
        m_presentScene->setPenWidth(3.0);
        m_presentScene->clearAll();
        // 任务19：clearAll() 只清撤销栈与图层，圈选图元（直接 addItem 的）
        //         不在图层里 → 这里显式清掉，避免上一轮的框残留在视图上
        clearSelectionOnly();
        // 同步笔刷参数到 PenStyleTool（确保 setPenStyleTool 后的笔触可见）
        if (m_presentPenTool) {
            m_presentPenTool->setColor(QColor("#1a73e8"));
            m_presentPenTool->setBaseWidth(3.0);
            m_presentPenTool->setOpacity(1.0);
        }
        // 强制刷新视图，确保进入演示模式后立刻看到空白的白板
        m_presentView->viewport()->update();
    }

    // ── 2. 顶部按钮状态切换 ────────────────────────────────
    if (m_presentationAction)    m_presentationAction->setVisible(false);
    if (m_exitPresentationAction) m_exitPresentationAction->setVisible(true);

    // 任务16 Round2：进入演示模式才显示 撤销/重做/清空
    if (m_undoAction)  m_undoAction->setVisible(true);
    if (m_redoAction)  m_redoAction->setVisible(true);
    if (m_clearAction) m_clearAction->setVisible(true);
    // 立即按 rightStack 当前状态更新 enabled（演示模式进入后是 index=1，故全启用）
    onCurrentStackPageChanged(m_rightStack ? m_rightStack->currentIndex() : 1);

    // ── 3. 隐藏整个左侧面板（任务14：演示模式不再需要课件中心/列表） ──
    if (m_leftPanel)   m_leftPanel->setVisible(false);
    if (m_collapseBtn) m_collapseBtn->setVisible(false);

    // ── 4. 浮动工具栏改为浮在演示视图上的浮窗（不再放进 leftPanel） ──
    if (!m_presentationToolBar) {
        buildPresentationToolBar();
    }
    if (m_presentationToolBar) {
        m_presentationToolBar->setParent(m_presentView);
        m_presentationToolBar->setVisible(true);
        // 浮在视口左下角
        positionPresentationToolBar();
    }

    // 提示用户（说明新的交互方式：左键画笔 + 右键圈选 + 解析）
    if (m_aiResultLabel) {
        m_aiResultLabel->setText(
            "✏️ 演示模式已启用\n\n"
            "🖱️ 左键拖动 → 在右侧白板自由书写/绘图\n"
            "🖱️ 右键拖动 → 自由圈选任意区域（红色虚线）\n"
            "🧊 释放右键后 → 自动取圈选区域的最大外接矩形\n"
            "🧮 点击左下角【解析】→ 调豆包识别公式 → 在右侧白板绘制函数图形");
    }
    LOG_INFO("已进入课件演示模式");
}

void CoursewareWidget::exitPresentationMode()
{
    m_inPresentationMode = false;
    LOG_INFO("CoursewareWidget: 退出课件演示模式");

    // ── 0. 任务19：退出演示 → 静默终止在飞解析 ────────────────
    //   否则响应回来后 drawFunctionPlot 会把视图又切回演示页，
    //   用户明明已经退出了，却看到界面自己跳回去。
    if (m_activeRequest) {
        m_activeRequest->cancel();
        m_activeRequest.reset();
        LOG_INFO("解析：退出演示模式，已中断进行中的请求");
    }
    ++m_analyzeSeq;                    // 已排队的旧回调一律作废
    if (m_aiPending) {
        m_aiPending = false;
        m_modelChain.clear();
        m_modelIdx = 0;
        setAnalyzeBusy(false);
    }

    // ── 1. 右侧恢复 WebEngineView ───────────────────────────
    m_rightStack->setCurrentIndex(0);

    // ── 2. 顶部按钮恢复 ────────────────────────────────────
    if (m_presentationAction)    m_presentationAction->setVisible(true);
    if (m_exitPresentationAction) m_exitPresentationAction->setVisible(false);

    // 任务16 Round2：退出演示再次隐藏 撤销/重做/清空
    if (m_undoAction)  m_undoAction->setVisible(false);
    if (m_redoAction)  m_redoAction->setVisible(false);
    if (m_clearAction) m_clearAction->setVisible(false);

    // ── 3. 恢复左侧面板 ───────────────────────────────────
    if (m_leftPanel)   m_leftPanel->setVisible(true);
    if (m_collapseBtn) m_collapseBtn->setVisible(true);

    // ── 4. 隐藏浮窗工具栏（仍在 m_presentView 上，但不显示） ──
    if (m_presentationToolBar) m_presentationToolBar->setVisible(false);

    // ── 4.1 任务19：解析结果浮窗是独立的顶层窗口，
    //        退出演示时一起收起，避免它继续浮在白板/课件之上
    if (m_resultWindow) m_resultWindow->hide();

    // 清理所有圈选状态（lasso 路径 + 外接矩形 + 选中矩形）
    if (m_lassoPathItem && m_presentScene) {
        m_presentScene->removeItem(m_lassoPathItem);
        delete m_lassoPathItem;
        m_lassoPathItem = nullptr;
    }
    if (m_selectionRectItem && m_presentScene) {
        m_presentScene->removeItem(m_selectionRectItem);
        delete m_selectionRectItem;
        m_selectionRectItem = nullptr;
    }
    m_lassoPath = QPainterPath();
    m_selectedRect = QRectF();
    m_isLassoing = false;

    LOG_INFO("已退出演示模式");
}

// 构建演示模式浮动工具栏（任务14：改为浮在 m_presentView 视口上的浮窗）
//   父对象改为 m_presentView；位置由 positionPresentationToolBar() 决定。
//   任务12 优化：左键手写 / 右键圈选
//   任务13 新增：按钮改名为"解析"，调用豆包公式识别 → 在右侧绘制函数图形
void CoursewareWidget::buildPresentationToolBar()
{
    m_presentationToolBar = new QWidget(m_presentView);   // 浮在视图上，不再放在 leftPanel
    m_presentationToolBar->setObjectName("presentationToolBar");
    m_presentationToolBar->setStyleSheet(
        "QWidget#presentationToolBar { background:rgba(255,255,255,235); "
        "border:1px solid #c8d3e0; border-radius:8px; }");

    QVBoxLayout* ptl = new QVBoxLayout(m_presentationToolBar);
    ptl->setContentsMargins(8, 8, 8, 8);
    ptl->setSpacing(6);

    // 标题
    QLabel* title = new QLabel("🛠 演示工具栏", m_presentationToolBar);
    title->setStyleSheet(
        "color:#1a73e8; font-size:13px; font-weight:bold; background:transparent;");
    ptl->addWidget(title);

    // ── 解析按钮（任务13：原"演示"按钮改为"解析"）───────────────
    //   调豆包大模型识别公式 → 在右侧叠加函数图形
    QToolButton* analyzeBtn = new QToolButton(m_presentationToolBar);
    analyzeBtn->setText("🧮  解析");
    analyzeBtn->setToolTip("右键圈选公式后点击，调豆包识别公式并在右侧绘制函数图形");
    analyzeBtn->setCheckable(false);
    analyzeBtn->setCursor(Qt::PointingHandCursor);
    analyzeBtn->setStyleSheet(
        "QToolButton { background:#fef7e0; color:#b06000; border:none;"
        "border-radius:6px; padding:8px; font-size:12px; font-weight:bold;"
        "text-align:left; }"
        "QToolButton:hover { background:#feecb0; }"
        "QToolButton:disabled { background:#f0f0f0; color:#aaa; }");
    analyzeBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    analyzeBtn->setEnabled(false);  // 圈选完才允许解析
    connect(analyzeBtn, &QToolButton::clicked,
            this, &CoursewareWidget::onAnalyzeToolClicked);
    ptl->addWidget(analyzeBtn);
    m_analyzeToolBtn = analyzeBtn;  // 复用同名成员（onAnalyzeToolClicked 使用）

    // 清除圈选 + 函数图形
    QToolButton* clearBtn = new QToolButton(m_presentationToolBar);
    clearBtn->setText("🗑  清除圈选");
    clearBtn->setCursor(Qt::PointingHandCursor);
    clearBtn->setStyleSheet(
        "QToolButton { background:transparent; color:#666; border:1px solid #e2e6ea;"
        "border-radius:6px; padding:6px; font-size:12px; text-align:left; }"
        "QToolButton:hover { background:#f5f5f5; color:#333; }");
    clearBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    connect(clearBtn, &QToolButton::clicked, this, [this]() {
        onClearSelection();
    });
    ptl->addWidget(clearBtn);

    // 操作说明
    QLabel* tip = new QLabel(
        "💡 操作说明\n"
        "━━━━━━━━━━━━━━━━━\n"
        "🖱️ 左键：白板书写/绘图\n"
        "🖱️ 右键：自由圈选区域\n"
        "   ↳ 自动取圈选最大矩形\n"
        "🧮 圈选后点击【解析】\n"
        "   ↳ 识别公式 + 绘制函数图",
        m_presentationToolBar);
    tip->setStyleSheet(
        "color:#555; font-size:11px; padding:6px; line-height:1.6;"
        "background:#f9f9f9; border-radius:4px;");
    tip->setWordWrap(true);
    ptl->addWidget(tip);

    m_presentationToolBar->setFixedWidth(220);
    m_presentationToolBar->adjustSize();
    m_presentationToolBar->setVisible(false);
}

// 把演示浮动工具栏放到 m_presentView 视口的左下角（不随视图缩放移动）
void CoursewareWidget::positionPresentationToolBar()
{
    if (!m_presentationToolBar || !m_presentView) return;
    m_presentationToolBar->adjustSize();
    QSize sz = m_presentationToolBar->size();
    QRect vp = m_presentView->viewport()->rect();
    // 左下角内缩 16px
    m_presentationToolBar->setGeometry(
        QRect(QPoint(16, vp.height() - sz.height() - 16), sz));
    m_presentationToolBar->raise();
}

// ============================================================
// 【解析】按钮（任务13）
//   1) 截取框选区域 → base64 PNG
//   2) 调豆包 vision chat，要求它识别图片中的数学公式
//   3) 返回内容示例："y = sin(x)" 或 "$y = x^2 + 2x + 1$"
//   4) 用 FunctionPlotter 在演示视图上叠加坐标系 + 曲线
// ============================================================
void CoursewareWidget::onAnalyzeToolClicked()
{
    if (!m_inPresentationMode) return;
    if (m_selectedRect.isNull() || m_selectedRect.width() < 5 || m_selectedRect.height() < 5) {
        QMessageBox::information(this, "解析",
            "请先使用右键在右侧画出一个圈选区域。");
        return;
    }
    if (m_aiPending) {
        LOG_INFO("解析：上一次豆包调用未完成，跳过本次请求");
        return;
    }

    QPixmap pix = grabSelectionPixmap();
    if (pix.isNull()) {
        QMessageBox::warning(this, "解析",
            "无法截取圈选区域，请重试。");
        return;
    }

    // 切到 AI 结果视图（展示文字解析结果）
    m_rightStack->setCurrentIndex(2);

    // 把 QPixmap 转 base64
    QByteArray imgBytes;
    QBuffer buf(&imgBytes);
    buf.open(QIODevice::WriteOnly);
    pix.save(&buf, "PNG");

    QString base64 = imgBytes.toBase64();
    QString dataUrl = QString("data:image/png;base64,%1").arg(base64);

    QString apiKey = WBSettings::instance().aiApiKey();
    // 任务18：端点统一规范化（DoubaoBaseUrl → .../api/v3/chat/completions），永不为空
    m_pendingEndpoint = WBSettings::instance().aiChatEndpoint();

    if (apiKey.isEmpty()) {
        if (m_aiResultLabel) {
            m_aiResultLabel->setTextFormat(Qt::PlainText);
            QString msg = QString(
                "⚠️ 未配置豆包 API Key\n\n"
                "请通过 WBSettings::setAiApiKey() 配置；"
                "或在 config/whiteboard.ini 中添加：\n"
                "    [AI]\n"
                "    apiKey=<你的豆包 API Key，控制台「API Key 管理」里创建>\n\n"
                "📁 ini 位置：%1\n\n"
                "当前圈选尺寸: %2 × %3 像素\n"
                "截取内容已保存为 Base64（长度 %4 字符）"
            ).arg(WBSettings::settingsFilePath())
             .arg(pix.width()).arg(pix.height()).arg(base64.length());
            m_aiResultLabel->setText(msg);
        }
        LOG_WARNING("解析：未配置 aiApiKey，跳过 HTTP 调用");
        return;
    }
    
    // ── 任务15：彻底移除 SSL/TLS 前置门槛 ──────────────────────
    // 原实现在这里用 QSslSocket::supportsSsl() 做拦截，SSL 不可用就直接返回。
    // 由于 HTTPS 已改由 wb::HttpClient（WinHTTP / 系统 Schannel）承载，
    // 不再依赖 OpenSSL DLL，"TLS initialization failed" 从根上不会再出现，
    // 因此这里不再需要任何 SSL 自检。

    // ── 组装豆包 vision chat 请求体（任务13：公式识别）───────────────
    QJsonObject textMsg;
    textMsg["type"] = "text";
    textMsg["text"] = QString(
        "请观察这张图片，识别其中所有手写或印刷的数学公式。\n"
        "要求：\n"
        "1) 输出**纯文本函数表达式**（不要 LaTeX 标记符号，如 \\frac \\sqrt 等），"
        "用 ASCII 字符描述：x 的幂用 ^ 表示（如 x^2）、三角函数 sin/cos/tan、"
        "自然对数 ln、以 10 为底 log、自然指数 exp、平方根 sqrt、绝对值 abs。\n"
        "2) 输出格式严格遵循：\n"
        "   y = <表达式>\n"
        "   例如：y = sin(x)    y = x^2 + 2*x + 1    y = ln(x)    y = exp(-x)\n"
        "3) 如果图片中有多个公式，只输出**第一个**或最主要的公式即可。\n"
        "4) 不要任何解释、不要多余文字，只输出一行 'y = ...'。");

    QJsonObject imageUrl;
    imageUrl["url"] = dataUrl;

    QJsonObject imageMsg;
    imageMsg["type"] = "image_url";
    imageMsg["image_url"] = imageUrl;

    QJsonArray contentArr;
    contentArr.append(textMsg);
    contentArr.append(imageMsg);

    QJsonObject userMsg;
    userMsg["role"] = "user";
    userMsg["content"] = contentArr;

    // ── 请求体模板：不含 model（model 每次尝试时填），见 sendAnalyzeRequest() ──
    m_pendingReqBase = QJsonObject();
    QJsonArray messages;
    messages.append(userMsg);
    m_pendingReqBase["messages"]    = messages;
    m_pendingReqBase["max_tokens"]  = 256;   // 公式很短，限制 token
    m_pendingReqBase["temperature"] = 0.1;   // 公式需要精确

    m_pendingHeaders.clear();
    m_pendingHeaders["Content-Type"]  = "application/json; charset=utf-8";
    m_pendingHeaders["Authorization"] = QString("Bearer %1").arg(apiKey);

    // ── 任务17：组装候选模型链，逐个尝试，直到命中本账号真正可用的模型 ──
    //   起因：doubao-1-5-vision-pro-32k-250115 在部分账号下直接 404
    //         （InvalidEndpointOrModel.NotFound），徒手在控制台找接入点很麻烦。
    m_modelChain = buildModelChain();
    m_modelIdx   = 0;
    m_triedModels.clear();

    LOG_INFO(QString("解析：开始识别，候选模型 %1 个 → [%2]；端点=%3，后端=%4，图片 %5×%6")
             .arg(m_modelChain.size())
             .arg(m_modelChain.join(", "))
             .arg(m_pendingEndpoint, wb::HttpClient::backendName())
             .arg(pix.width()).arg(pix.height()));

    // 任务19：结果浮窗若还开着，先把状态切回"解析中"
    if (m_resultWindow && m_resultWindow->isVisible()) {
        m_resultWindow->setStatusText(QStringLiteral("⏳ 解析中…"), "#b06000");
    }

    sendAnalyzeRequest();
}

// ============================================================
// 任务17：候选模型链
//   顺序 = ① 用户在 ini / 输入框里显式配置的（最优先）
//          ② 内置候选（按"无需在控制台建接入点即可用"的可能性排序）
//   查重时忽略大小写，避免同一个模型试两遍。
// ============================================================
QStringList CoursewareWidget::buildModelChain() const
{
    QStringList chain;
    auto add = [&chain](const QString& m) {
        const QString t = m.trimmed();
        if (t.isEmpty() || t.compare("(空)", Qt::CaseInsensitive) == 0) return;
        for (const QString& e : chain) {
            if (e.compare(t, Qt::CaseInsensitive) == 0) return;   // 已存在
        }
        chain.append(t);
    };

    // ① 用户配置优先（可能是 ep-xxxx 接入点 ID，也可能已开通的模型 ID）
    add(WBSettings::instance().aiModelName());
    // 也把输入框里当前写着的算进去（用户可能改了还没保存）
    if (m_aiModelEdit) add(m_aiModelEdit->text());

    // ② 内置候选：豆包多模态（图像理解）模型，官方 chat/completions 文档在列
    add("doubao-seed-2-0-mini-260428");     // 预置推理接入点，直接填模型名即可，最省事
    add("doubao-seed-2-0-mini-260215");
    add("doubao-seed-1-6-vision-250815");   // 视觉深度思考
    add("doubao-seed-1-6-flash-250828");
    add("doubao-seed-1-6-flash-250615");
    add("doubao-seed-1-6-250615");
    add("doubao-1-5-vision-pro-32k-250115"); // 1.5 视觉（部分账号未开通）
    add("doubao-vision-pro-32k-241028");     // 更早的视觉模型
    add("doubao-vision-lite-32k-241015");

    return chain;
}

// ============================================================
// 任务17：用候选链里的第 m_modelIdx 个模型发一次请求
// ============================================================
void CoursewareWidget::sendAnalyzeRequest()
{
    if (m_modelIdx < 0 || m_modelIdx >= m_modelChain.size()) {
        showAiModelExhaustedPage();
        return;
    }

    m_currentModel = m_modelChain.at(m_modelIdx);

    QJsonObject reqBody = m_pendingReqBase;
    reqBody["model"] = m_currentModel;
    const QByteArray payload =
        QJsonDocument(reqBody).toJson(QJsonDocument::Compact);

    // 让用户看到"正在试第几个"
    if (m_aiResultLabel) {
        QString txt = QString(
            "⏳ 正在调用豆包识别公式…\n\n"
            "当前尝试模型（%1 / %2）：%3\n")
            .arg(m_modelIdx + 1).arg(m_modelChain.size()).arg(m_currentModel);
        if (!m_triedModels.isEmpty()) {
            txt += QString("\n已跳过（本账号不可用）：\n  • %1\n")
                       .arg(m_triedModels.join("\n  • "));
        }
        txt += "\n识别成功后会自动在右侧绘图区绘制函数图形。";
        m_aiResultLabel->setTextFormat(Qt::PlainText);
        m_aiResultLabel->setText(txt);
    }

    // 同步到输入框，方便用户看到程序当前在试什么
    if (m_aiModelEdit) m_aiModelEdit->setText(m_currentModel);

    m_aiPending = true;
    setAnalyzeBusy(true);

    LOG_INFO(QString("解析：第 %1/%2 次尝试，模型=%3，payload=%4B，后端=%5")
             .arg(m_modelIdx + 1).arg(m_modelChain.size())
             .arg(m_currentModel).arg(payload.size())
             .arg(wb::HttpClient::backendName()));

    // 任务19：保存可取消句柄 —— 用户点「停止解析」时立刻中断本次请求。
    //   取消后 HttpClient 不会再回调，所以回调里要先清掉句柄。
    const int seq = m_analyzeSeq;
    m_activeRequest = wb::HttpClient::postJson(m_pendingEndpoint, payload,
                                               m_pendingHeaders, this,
        [this, seq](const wb::HttpResponse& resp) {
            // 任务19：已被"停止解析"/退出演示作废的旧请求 → 直接丢弃
            if (seq != m_analyzeSeq) {
                LOG_INFO("解析：忽略已作废请求的迟到响应");
                return;
            }
            m_activeRequest.reset();          // 请求已返回，句柄作废
            onAiHttpFinished(resp.statusCode, resp.body, resp.error);
        });
}

// ============================================================
// 任务17：所有候选模型都不可用时的汇总页
// ============================================================
void CoursewareWidget::showAiModelExhaustedPage()
{
    // 任务19：候选链走完也是一次"请求终结" —— 清圈选 + 恢复按钮
    clearSelectionOnly();
    setAnalyzeBusy(false);

    const QString tried = m_triedModels.isEmpty()
        ? QStringLiteral("(无)")
        : m_triedModels.join("、");

    LOG_ERROR(QString("解析：%1 个候选模型全部不可用 → %2")
              .arg(m_modelChain.size())
              .arg(tried));

    if (m_aiResultLabel) {
        m_aiResultLabel->setOpenExternalLinks(true);
        const QString html = QString(
            "<div style='font-size:14px; line-height:1.6;'>"
            "<b style='color:#c62828;'>❌ 内置候选模型在本账号下都不可用</b><br><br>"
            "已依次尝试 %1 个模型：<br>"
            "<span style='color:#666; font-size:12px;'>%2</span><br><br>"
            "📌 这说明你的方舟账号<b>还没开通</b>这些图像理解模型。"
            "按下面任一种方式解决最稳：<br><br>"
            "<b>方式一（推荐）：用接入点 ID</b><br>"
            "&nbsp;&nbsp;① 打开方舟控制台 → <b>在线推理</b> → 开通一个视觉模型（如 doubao-seed-2-0-mini）<br>"
            "&nbsp;&nbsp;② 在该模型下创建<b>接入点</b>，复制 <b>ep-2024xxxx-xxxxx</b> 形式的 ID<br>"
            "&nbsp;&nbsp;③ 粘贴到本页上方“模型 / 接入点”输入框 → 点【保存并重试】<br><br>"
            "<b>方式二：先开通模型再填模型名</b><br>"
            "&nbsp;&nbsp;在控制台【开通管理】里开通任意一个视觉模型后，"
            "把它的模型 ID 填到上方输入框。<br><br>"
            "<b>方式三：确认 API Key 是否属于同一账号</b><br>"
            "&nbsp;&nbsp;Key 只能调用它所属账号已开通的模型/接入点。<br><br>"
            "🆘 一键跳转：<br>"
            "&nbsp;&nbsp;🔗 <a href='https://console.volcengine.com/ark'>"
            "→ 方舟控制台（在线推理 / 我的接入点）</a><br>"
            "&nbsp;&nbsp;🔗 <a href='https://www.volcengine.com/docs/82379/1099455'>"
            "→ 接入点（Endpoint）使用文档</a><br>"
            "&nbsp;&nbsp;🔗 <a href='https://www.volcengine.com/docs/82379/1350667'>"
            "→ 方舟模型上下线公告（确认模型是否已下线）</a><br>"
            "&nbsp;&nbsp;🔗 <a href='file:///%3'>→ 打开 exe 所在目录（config/whiteboard.ini）</a>"
            "</div>"
        )
        .arg(m_modelChain.size())
        .arg(tried.toHtmlEscaped(),
             QApplication::applicationDirPath().replace("\\", "/").toHtmlEscaped());
        m_aiResultLabel->setTextFormat(Qt::AutoText);
        m_aiResultLabel->setText(html);
    }

    showAnalysisResultWindow();     // 任务19：同样弹到右侧浮窗
}

// ============================================================
// 任务17：返回演示视图（AI 结果页的兜底出口）
//   进入演示模式后左侧面板整体隐藏，如果 AI 结果页没有返回入口，
//   用户会卡在这一页回不到白板。
// ============================================================
void CoursewareWidget::onBackToPresentation()
{
    if (!m_inPresentationMode) {
        // 不在演示模式（例如从课件视图误入此页）→ 回到课件 WebView
        if (m_rightStack) m_rightStack->setCurrentIndex(0);
        return;
    }

    if (m_rightStack) m_rightStack->setCurrentIndex(1);   // 1 = 演示绘图视图

    // 退出演示模式恢复：回到页面上时把浮动工具栏重新摆好
    if (m_presentationToolBar && m_presentationToolBar->isVisible()) {
        positionPresentationToolBar();
    }
    if (m_presentView) {
        m_presentView->setFocus();
        if (m_presentPenTool) m_presentPenTool->setColor(QColor("#1a73e8"));
    }

    LOG_INFO("解析：AI 结果页 → 返回演示视图");
}

// ============================================================
// 任务17：保存手填的模型 / 接入点 ID 并立刻重试
//   免改 ini、免得重启程序。
// ============================================================
void CoursewareWidget::onSaveModelAndRetry()
{
    if (!m_aiModelEdit) return;

    const QString m = m_aiModelEdit->text().trimmed();
    if (m.isEmpty()) {
        QMessageBox::information(this, "模型 / 接入点",
            "请先填写模型 ID（如 doubao-seed-evolving-latest-version）"
            "或方舟接入点 ID（形如 ep-2024xxxx-xxxxx）。");
        return;
    }

    // 任务18：这是「视觉模型」槽位，写 AI/visionModel（同时清掉旧的 modelName，
    //   否则老键优先级更高，用户看到的输入框值会和实际生效值不一致）
    WBSettings::instance().setAiVisionModel(m);
    WBSettings::instance().setAiModelName(QString());
    WBSettings::instance().sync();     // 立刻落盘，下次启动直接用
    LOG_INFO(QString("解析：用户手动设置模型/接入点 = %1（已写回 AI/visionModel）").arg(m));

    if (!m_inPresentationMode) {
        QMessageBox::information(this, "模型 / 接入点",
            QString("已保存：%1\n\n请进入演示模式 → 右键圈选 → 点【解析】。").arg(m));
        return;
    }
    if (m_selectedRect.isNull() ||
        m_selectedRect.width() < 5 || m_selectedRect.height() < 5) {
        QMessageBox::information(this, "模型 / 接入点",
            QString("已保存：%1\n\n请先在演示视图上用右键圈选一块区域，再点【解析】。").arg(m));
        return;
    }

    // 用新模型重试（走完整流程：重新截屏 + 重新组装候选链）
    onAnalyzeToolClicked();
}

// ============================================================
// 任务17：手动触发"自动探测可用模型"
// ============================================================
void CoursewareWidget::onAutoProbeModels()
{
    if (m_aiPending) {
        LOG_INFO("解析：正在探测中，忽略重复的探测请求");
        return;
    }
    if (!m_inPresentationMode) {
        QMessageBox::information(this, "自动探测",
            "请先进入课件演示模式，并用右键圈选一块区域，再执行自动探测。");
        return;
    }
    if (m_selectedRect.isNull() ||
        m_selectedRect.width() < 5 || m_selectedRect.height() < 5) {
        QMessageBox::information(this, "自动探测",
            "请先用右键在演示视图上圈选一块区域（作为测试图片）。");
        return;
    }

    // 先把输入框里手填的值落盘，保证它排在候选链第一位
    if (m_aiModelEdit && !m_aiModelEdit->text().trimmed().isEmpty()) {
        WBSettings::instance().setAiModelName(m_aiModelEdit->text().trimmed());
        WBSettings::instance().sync();
    }

    LOG_INFO("解析：用户手动触发自动探测可用模型");
    onAnalyzeToolClicked();
}

// ============================================================
// 任务19：只清圈选（lasso 轨迹 + 外接矩形），不动已绘制的函数图形
//   解析完成后自动调用 —— 用户不用手动点"清除圈选"，
//   同时保证下一次解析不会误用上一次的旧框。
// ============================================================
void CoursewareWidget::clearSelectionOnly()
{
    if (m_lassoPathItem && m_presentScene) {
        m_presentScene->removeItem(m_lassoPathItem);
        delete m_lassoPathItem;
        m_lassoPathItem = nullptr;
    }
    if (m_selectionRectItem && m_presentScene) {
        m_presentScene->removeItem(m_selectionRectItem);
        delete m_selectionRectItem;
        m_selectionRectItem = nullptr;
    }

    m_lassoPath = QPainterPath();
    m_selectedRect = QRectF();      // 清空后"解析"会提示重新圈选
    m_isLassoing = false;

    // 注意：解析按钮保持可用（任务19 要求"结束后解析按钮可用"），
    //       没圈选就点 → onAnalyzeToolClicked 会提示先圈选。
    if (m_analyzeToolBtn && !m_aiPending) m_analyzeToolBtn->setEnabled(true);

    LOG_INFO("解析：已自动清除圈选（保留函数图形）");
}

// ============================================================
// 任务19：统一的"解析中 / 空闲"按钮状态
//   busy=true  → 解析按钮变"⏳ 识别中"，停止按钮可用，其余禁用
//   busy=false → 解析按钮恢复可用（不管有没有圈选），停止按钮禁用
// ============================================================
void CoursewareWidget::setAnalyzeBusy(bool busy)
{
    if (m_analyzeToolBtn) {
        if (busy) {
            m_analyzeToolBtn->setEnabled(false);
            m_analyzeToolBtn->setText(QString("⏳  识别中 %1/%2…")
                                      .arg(m_modelIdx + 1).arg(m_modelChain.size()));
        } else {
            m_analyzeToolBtn->setText("🧮  解析");
            m_analyzeToolBtn->setEnabled(true);     // 结束后始终可用
        }
    }
    if (m_aiProbeBtn)     m_aiProbeBtn->setEnabled(!busy);
    if (m_aiSaveModelBtn) m_aiSaveModelBtn->setEnabled(!busy);
    if (m_aiStopBtn)      m_aiStopBtn->setEnabled(busy);
}

// ============================================================
// 任务19：把当前结果正文推到"课件视图区右侧"的浮窗里
//   正文沿用 m_aiResultLabel 的内容（单一样板，避免两处文案不一致），
//   drawFunctionPlot / 各错误分支写完 label 后调用本函数即可。
// ============================================================
void CoursewareWidget::showAnalysisResultWindow(const QString& statusOverride,
                                                const QString& statusColor)
{
    if (!m_aiResultLabel) return;

    const QString content = m_aiResultLabel->text();
    if (content.trimmed().isEmpty()) return;

    if (!m_resultWindow) {
        // 父对象给课件视图：窗口随主窗口一起销毁；Qt::Tool 保证始终浮在其上
        m_resultWindow = new AnalysisResultWindow(this);
    }

    // 只有"确实是 HTML"才按富文本渲染：
    //   拼错的纯文本（含 \n）一旦按 RichText 渲染，换行会被吞掉。
    const Qt::TextFormat fmt = m_aiResultLabel->textFormat();
    const bool rich = (fmt == Qt::RichText) ||
                      (fmt == Qt::AutoText && Qt::mightBeRichText(content));
    m_resultWindow->setResult(QStringLiteral("🧮 解析结果"), content, rich);

    // 状态行：给出"用哪个模型 / 是否还在解析"这类一眼可见的信息
    if (!statusOverride.isEmpty()) {
        // 调用方显式指定（例如"已被用户停止"）
        m_resultWindow->setStatusText(
            statusOverride, statusColor.isEmpty() ? QStringLiteral("#5f6368") : statusColor);
    } else if (m_aiPending) {
        m_resultWindow->setStatusText(
            QString("⏳ 解析进行中：正在尝试 %1 / %2 —— %3")
                .arg(m_modelIdx + 1).arg(m_modelChain.size()).arg(m_currentModel),
            "#b06000");
    } else if (m_currentModel.isEmpty()) {
        m_resultWindow->setStatusText(QStringLiteral("⚠️ 本次没有成功调用模型"),
                                      "#c62828");
    } else {
        m_resultWindow->setStatusText(
            QString("✅ 已完成 —— 模型：%1").arg(m_currentModel), "#188038");
    }

    // 浮到右侧（m_rightStack = 右侧内容栈，即"课件视图区"）
    m_resultWindow->popupAtRightOf(m_rightStack);
}

// ============================================================
// 任务19：用户主动结束解析
//   1) cancel() 立即中断底层 WinHTTP 请求（不再等 90s 超时）
//   2) HttpClient 对被取消的请求不再回调 → 这里自己把界面收拾干净
//   3) 解析按钮恢复可用，圈选自动清除
// ============================================================
void CoursewareWidget::onStopAnalyze()
{
    const bool wasPending = m_aiPending;

    if (m_activeRequest) {
        m_activeRequest->cancel();     // 立即中断 + 抑制回调
        m_activeRequest.reset();
        LOG_INFO("解析：用户点击【停止解析】，已中断本次 HTTPS 请求");
    }
    ++m_analyzeSeq;                    // 已排队的旧回调一律作废

    m_aiPending = false;
    m_modelChain.clear();
    m_modelIdx = 0;

    // 圈选已无意义（本次识别作废），一并清掉
    clearSelectionOnly();
    setAnalyzeBusy(false);

    if (m_aiResultLabel) {
        m_aiResultLabel->setTextFormat(Qt::PlainText);
        m_aiResultLabel->setText(QString(
            "⏹ 已停止本次解析\n\n"
            "• 网络请求已被中断，不会再等到超时\n"
            "• 【解析】按钮已恢复可用\n"
            "• 圈选已自动清除，可重新右键圈选后再次解析\n\n"
            "%1")
            .arg(wasPending ? QStringLiteral("提示：本次统计的模型尝试已重置。")
                            : QStringLiteral("提示：当时没有正在进行的解析。")));
    }

    showAnalysisResultWindow(QStringLiteral("⏹ 已由用户停止"), QStringLiteral("#c62828"));
}

// ============================================================
// 清除圈选：删除 lasso + 外接矩形 + 函数图形 + 重置状态
// ============================================================
void CoursewareWidget::onClearSelection()
{
    clearSelectionOnly();

    // 清除函数图形（任务13）
    FunctionPlotter::clear(m_presentScene);

    LOG_INFO("已清除圈选+函数图形");
}

// ============================================================
// 任务13：解析成功后在右侧绘制区叠加函数图形
//   - 切回演示视图（index=1），让用户看到曲线
//   - 在 view 视图坐标中央区域铺设坐标系 + 网格 + 曲线
// ============================================================
void CoursewareWidget::drawFunctionPlot(const QString& expression, const QString& rawLatex)
{
    if (!m_presentScene || !m_presentView) return;

    // 先清除旧函数图（防止多次解析累积）
    FunctionPlotter::clear(m_presentScene);

    // 切回演示视图（index=1）让用户看到新画的曲线
    m_rightStack->setCurrentIndex(1);

    // 计算绘图区：在 view 中央偏右，避开左侧可能存在的圈选框
    // 取视口的中心 70% 宽 × 60% 高
    QRect vp = m_presentView->viewport()->rect();
    QPointF tl = m_presentView->mapToScene(vp.topLeft());
    QPointF br = m_presentView->mapToScene(vp.bottomRight());

    // 让坐标系从 -10..10 占满宽度的 80%，高度 80%
    qreal cx = (tl.x() + br.x()) / 2;
    qreal cy = (tl.y() + br.y()) / 2;
    qreal w  = (br.x() - tl.x()) * 0.8;
    qreal h  = (br.y() - tl.y()) * 0.6;
    QRectF plotArea(cx - w/2, cy - h/2, w, h);

    // 调用绘图器
    bool ok = FunctionPlotter::plot(m_presentScene, expression, plotArea,
                                    qMakePair(-10.0, 10.0),
                                    QColor("#1a73e8"),
                                    QString("y = %1").arg(expression));

    if (m_aiResultLabel) {
        if (ok) {
            m_aiResultLabel->setTextFormat(Qt::PlainText);
            m_aiResultLabel->setText(QString(
                "✅ 公式识别成功\n\n"
                "识别结果（豆包）：\n"
                "    y = %1\n\n"
                "🔧 本次使用模型：%2\n"
                "   （已写回 config/whiteboard.ini，下次直接用）\n\n"
                "📈 已在右侧白板绘制函数图形（蓝色曲线）\n"
                "   • 网格 + 坐标轴：自动布局\n"
                "   • x 取值范围：[-10, 10]\n"
                "   • y 范围：按曲线最大最小值自适应\n\n"
                "💡 需要再看本页时，点上方【← 返回演示视图】即可回到白板；\n"
                "   清除曲线请用浮动工具栏的【清除圈选】按钮。")
                .arg(expression)
                .arg(m_currentModel.isEmpty()
                     ? QStringLiteral("(未记录)") : m_currentModel));
        } else {
            m_aiResultLabel->setTextFormat(Qt::PlainText);
            m_aiResultLabel->setText(QString(
                "❌ 公式解析失败\n\n"
                "豆包返回：%1\n\n"
                "可能原因：\n"
                "• 公式中含有本程序不支持的函数（如 piecewise / 微积分符号）\n"
                "• 圈选区域过小或包含噪声\n\n"
                "请重新圈选后重试。").arg(rawLatex));
        }
    }
    LOG_INFO(QString("解析：FunctionPlotter 绘制%1，expression='%2'")
             .arg(ok ? "成功" : "失败").arg(expression));
}

// 截取框选区域到 QPixmap
QPixmap CoursewareWidget::grabSelectionPixmap() const
{
    if (!m_presentView || m_selectedRect.isNull()) return QPixmap();
    // 视图坐标 → 场景坐标 → 视口像素
    QRect viewRect = m_presentView->mapFromScene(m_selectedRect).boundingRect();
    viewRect = viewRect.intersected(m_presentView->viewport()->rect());
    if (viewRect.width() < 2 || viewRect.height() < 2) return QPixmap();

    return m_presentView->viewport()->grab(viewRect);
}

// ============================================================
// 右键自由圈选（lasso）三段式事件
//   按下：开始新路径，记录起点
//   移动：累积轨迹点，更新红色虚线显示
//   释放：计算 path.boundingRect() 作为外接最大矩形
// ============================================================
void CoursewareWidget::onPresentationLassoPress(QPointF scenePos)
{
    m_isLassoing = true;
    m_lassoStart = scenePos;

    // 重置路径
    m_lassoPath = QPainterPath();
    m_lassoPath.moveTo(scenePos);

    // 清理旧图形
    if (m_lassoPathItem && m_presentScene) {
        m_presentScene->removeItem(m_lassoPathItem);
        delete m_lassoPathItem;
        m_lassoPathItem = nullptr;
    }
    if (m_selectionRectItem && m_presentScene) {
        m_presentScene->removeItem(m_selectionRectItem);
        delete m_selectionRectItem;
        m_selectionRectItem = nullptr;
    }
    m_selectedRect = QRectF();

    // 任务19：不再因为"正在重新圈选"就禁用解析按钮 ——
    //   按钮只在"解析中"禁用，结束后始终可用，避免用户以为卡死。

    LOG_INFO(QString("演示模式：开始右键圈选，起点=(%1,%2)")
             .arg((int)scenePos.x()).arg((int)scenePos.y()));
}

void CoursewareWidget::onPresentationLassoMove(QPointF scenePos)
{
    if (!m_isLassoing || !m_presentScene) return;

    // 累积路径点（用 lineTo 让轨迹自然连续）
    m_lassoPath.lineTo(scenePos);

    // 首次创建 QGraphicsPathItem（红色虚线，2px）
    if (!m_lassoPathItem) {
        m_lassoPathItem = new QGraphicsPathItem(m_lassoPath);
        QPen pen(QColor("#e53935"), 2.0, Qt::DashLine);  // 红色虚线
        pen.setCosmetic(true);  // 不随视图缩放变粗
        m_lassoPathItem->setPen(pen);
        m_lassoPathItem->setBrush(Qt::NoBrush);
        m_lassoPathItem->setZValue(99999);
        m_lassoPathItem->setFlag(QGraphicsItem::ItemIsSelectable, false);
        m_presentScene->addItem(m_lassoPathItem);
    } else {
        m_lassoPathItem->setPath(m_lassoPath);
    }
}

void CoursewareWidget::onPresentationLassoRelease(QPointF scenePos)
{
    if (!m_isLassoing) return;
    m_isLassoing = false;

    // 把终点也加入路径
    m_lassoPath.lineTo(scenePos);
    if (m_lassoPathItem) m_lassoPathItem->setPath(m_lassoPath);

    // 计算自由路径的外接最大矩形（boundingRect）
    QRectF bound = m_lassoPath.boundingRect();
    // 留 4px 内边距，避免框紧贴笔迹
    bound.adjust(-4, -4, 4, 4);
    m_selectedRect = bound.normalized();

    if (m_selectedRect.width() < 10 || m_selectedRect.height() < 10) {
        // 圈选区域太小（误操作），清除
        onClearSelection();
        return;
    }

    // 把外接矩形画出来（蓝色虚线，明显区别于红色 lasso）
    if (m_presentScene) {
        m_selectionRectItem = new QGraphicsRectItem(m_selectedRect);
        QPen pen(QColor("#1a73e8"), 2.0, Qt::DashLine);  // 蓝色虚线
        pen.setCosmetic(true);
        m_selectionRectItem->setPen(pen);
        m_selectionRectItem->setBrush(QColor(26, 115, 232, 30));  // 半透明蓝
        m_selectionRectItem->setZValue(100000);
        m_selectionRectItem->setFlag(QGraphicsItem::ItemIsSelectable, false);
        m_presentScene->addItem(m_selectionRectItem);
    }

    // 圈选完成 → 解析按钮可用（若正在解析中则保持不变）
    if (m_analyzeToolBtn && !m_aiPending) m_analyzeToolBtn->setEnabled(true);

    LOG_INFO(QString("演示模式：右键圈选完成，外接矩形 %1×%2 像素")
             .arg((int)m_selectedRect.width()).arg((int)m_selectedRect.height()));
}

// ============================================================
// 豆包大模型 HTTPS 响应处理（任务13 解析公式 / 任务15 改走 WinHTTP）
//   入参直接来自 wb::HttpResponse，不再有 QNetworkReply
//     statusCode : HTTP 状态码（0 = 请求根本没发出去）
//     body       : 服务端返回的原始正文
//     error      : 非空表示网络层失败（连接/超时/TLS 握手）
// ============================================================
void CoursewareWidget::onAiHttpFinished(int statusCode, const QByteArray& body, const QString& error)
{
    m_aiPending = false;
    m_activeRequest.reset();          // 任务19：请求已终结，句柄作废

    const QString bodyText = QString::fromUtf8(body);
    // 任务17：展示"本次实际使用的模型"（探测过程中它与 ini 里的值可能不同）
    const QString modelName = m_currentModel.isEmpty()
        ? WBSettings::instance().aiModelName() : m_currentModel;
    const QString endpoint = m_pendingEndpoint.isEmpty()
        ? WBSettings::instance().aiModelEndpoint() : m_pendingEndpoint;

    // ── 0. 任务17：模型/接入点在本账号不可用（404 / 403 / 模型无效）──────
    //   不再直接失败，而是自动换候选链里的下一个模型重试；
    //   网络层错误不换（换了也一样连不上），交给下面第 1 步处理。
    if (error.isEmpty() && !m_modelChain.isEmpty() &&
        isModelUnavailable(statusCode, bodyText)) {

        m_triedModels.append(QString("%1（HTTP %2）").arg(modelName).arg(statusCode));
        LOG_WARNING(QString("解析：模型 %1 不可用（HTTP %2），%3")
                    .arg(modelName).arg(statusCode)
                    .arg(m_modelIdx + 1 < m_modelChain.size()
                         ? "自动尝试下一个候选" : "候选已全部试完"));

        if (m_modelIdx + 1 < m_modelChain.size()) {
            ++m_modelIdx;
            sendAnalyzeRequest();          // 注意：这里不恢复按钮，继续探测
            return;
        }
        showAiModelExhaustedPage();
        return;
    }

    // ── 请求终结（任务19）：自动清圈选 + 恢复按钮，用户可立即再次解析 ──
    //   注意顺序：先清圈选（否则 m_selectedRect 还留着旧框，
    //   下一次"解析"会拿旧图重新识别），再恢复按钮。
    clearSelectionOnly();
    setAnalyzeBusy(false);

    // ── 1. 网络层失败 ────────────────────────────────────────
    if (!error.isEmpty()) {
        QString hint;
        if (error.contains("12029") || error.contains("12007") || error.contains("12002") ||
            error.contains("12017")) {
            hint = "\n\n📌 连接不上服务器：\n"
                   "• 检查网络 / 公司代理 / 防火墙是否放行 ark.cn-beijing.volces.com\n"
                   "• 若走代理，请确认系统（IE）代理设置正确";
        } else if (error.contains("12045") || error.contains("12175") || error.contains("12157") ||
                   error.contains("12169")) {
            hint = "\n\n📌 TLS/证书握手失败：\n"
                   "• 系统证书库过旧，请打 Windows 更新\n"
                   "• 或抓包确认是否有中间人代理拦截";
        } else if (error.contains("12002")) {
            hint = "\n\n📌 请求超时，请稍后重试";
        }

        LOG_ERROR(QString("解析：豆包 API 请求失败 [%1]: %2")
                  .arg(wb::HttpClient::backendName(), error));
        if (m_aiResultLabel) {
            m_aiResultLabel->setTextFormat(Qt::PlainText);
            m_aiResultLabel->setText(QString(
                "❌ 请求失败（网络层）\n\n"
                "错误：%1%2\n\n"
                "🔧 本次请求：\n"
                "  后端：%3\n"
                "  端点：%4\n"
                "  模型：%5")
                .arg(error, hint, wb::HttpClient::backendName(), endpoint, modelName));
        }
        showAnalysisResultWindow();      // 任务19：错误详情同样丢到右侧浮窗
        return;
    }

    // ── 2. HTTP 状态码非 2xx：把服务端原文暴露出来 ──────────────
    if (statusCode < 200 || statusCode >= 300) {
        QString hint;
        switch (statusCode) {
        case 400:
            hint = "\n\n📌 请求参数有误（400）：\n"
                   "• 可能是 modelName 不是有效的模型 / 接入点\n"
                   "• 或图片过大、字段不被支持";
            break;
        case 401:
            hint = "\n\n📌 API Key 无效（401）：\n"
                   "• 打开 https://console.volcengine.com/ark → API Key 管理\n"
                   "• 确认 Key 与 endpoint 属于同一账号、同一区域\n"
                   "• 把 Key 填到 config/whiteboard.ini 的 [AI] apiKey=";
            break;
        case 403:
            hint = "\n\n📌 无权限（403）：\n"
                   "• 该模型可能未开通，请先在方舟控制台开通对应模型 / 创建接入点";
            break;
        case 404:
            hint = QString(
                "\n\n📌 模型或接入点不存在（404）：\n"
                "• 最稳妥：把 modelName 改成方舟控制台里的【接入点 ID】（形如 ep-2024xxxx-xxxxx）\n"
                "• 或者：改成你账号已开通的真实模型 ID（如 doubao-1-5-vision-pro-32k-250115）\n"
                "• 也可以：登录方舟后台确认该模型/接入点是否在你的账号下可用\n"
                "• 当前 modelName：%1").arg(modelName);
            break;
        case 429:
            hint = "\n\n📌 触发限流（429）：请稍后重试";
            break;
        default:
            if (statusCode >= 500)
                hint = "\n\n📌 服务端异常，请稍后重试";
            break;
        }

        LOG_ERROR(QString("解析：豆包 API 返回 HTTP %1，body=%2")
                  .arg(statusCode).arg(bodyText.left(800)));
        if (m_aiResultLabel) {
            m_aiResultLabel->setOpenExternalLinks(true);   // 任务16 Round2：让下方链接可点击
            const QString serverInfo = bodyText.isEmpty()
                ? QStringLiteral("(空)") : QString(bodyText.left(1500)).toHtmlEscaped();
            const QString iniDirLink = QString("file:///%1")
                .arg(QApplication::applicationDirPath().replace("\\", "/"))
                .toHtmlEscaped();

            QString html;
            if (statusCode == 404) {
                // 404 路径：增加方舟控制台 + 文档 + 文件夹三个一键跳转链接
                html = QString(
                    "<div style='font-size:14px; line-height:1.6;'>"
                    "<b style='color:#c62828;'>❌ 服务端返回 HTTP 404</b><br><br>"
                    "%1<br><br>"
                    "<b>📦 服务端原文：</b><br>"
                    "<pre style='background:#f5f5f5; padding:8px; font-size:12px;"
                    "white-space:pre-wrap; word-break:break-all;'>%2</pre>"
                    "<br>"
                    "<b>🔧 本次请求：</b><br>"
                    "&nbsp;&nbsp;端点：<b>%3</b><br>"
                    "&nbsp;&nbsp;模型：<b>%4</b><br><br>"
                    "<b>🆘 一键跳转：</b><br>"
                    "&nbsp;&nbsp;🔗 <a href='https://console.volcengine.com/ark'>"
                    "→ 打开方舟控制台（在线推理 → 我的接入点）</a><br>"
                    "&nbsp;&nbsp;🔗 <a href='https://www.volcengine.com/docs/82379/1099455'>"
                    "→ 方舟【接入点】使用文档</a><br>"
                    "&nbsp;&nbsp;🔗 <a href='%5'>→ 打开 exe 所在目录（修改 config/whiteboard.ini）</a>"
                    "</div>"
                )
                .arg(QString(hint).replace("\n", "<br>").toHtmlEscaped())
                .arg(serverInfo)
                .arg(endpoint.toHtmlEscaped(), modelName.toHtmlEscaped())
                .arg(iniDirLink);
            } else {
                // 其他非 2xx：保持纯文本样式，但加一个方舟后台链接
                html = QString(
                    "<div style='font-size:14px; line-height:1.6;'>"
                    "<b style='color:#c62828;'>❌ 服务端返回 HTTP %1</b><br><br>"
                    "%2<br><br>"
                    "<b>📦 服务端原文：</b><br>"
                    "<pre style='background:#f5f5f5; padding:8px; font-size:12px;"
                    "white-space:pre-wrap; word-break:break-all;'>%3</pre>"
                    "<br>"
                    "<b>🔧 本次请求：</b><br>"
                    "&nbsp;&nbsp;端点：<b>%4</b><br>"
                    "&nbsp;&nbsp;模型：<b>%5</b><br><br>"
                    "🔗 <a href='https://console.volcengine.com/ark'>"
                    "→ 打开方舟控制台</a>"
                    "</div>"
                )
                .arg(statusCode)
                .arg(QString(hint).replace("\n", "<br>").toHtmlEscaped())
                .arg(serverInfo)
                .arg(endpoint.toHtmlEscaped(), modelName.toHtmlEscaped());
            }
            // QLabel 没有 setHtml()，用 setText + AutoText 渲染富文本（链接可点）
            m_aiResultLabel->setTextFormat(Qt::AutoText);
            m_aiResultLabel->setText(html);
        }
        showAnalysisResultWindow();      // 任务19：右侧浮窗同步显示（含可点链接）
        return;
    }

    // ── 3. 任务17/18：HTTP 2xx → 这个模型在本账号可用，写回 ini ───────
    //   这是「视觉模型」槽位（圈选 → 公式识别），因此写回 AI/visionModel，
    //   下次启动直接用命中的模型，不用再逐个探测。
    if (!m_currentModel.isEmpty() &&
        m_currentModel.compare(WBSettings::instance().aiVisionModel(),
                               Qt::CaseInsensitive) != 0) {
        WBSettings::instance().setAiVisionModel(m_currentModel);
        WBSettings::instance().sync();          // 立刻落盘
        LOG_INFO(QString("解析：模型 %1 可用 → 已写回 AI/visionModel，下次直接使用")
                 .arg(m_currentModel));
    }
    if (m_aiModelEdit) m_aiModelEdit->setText(m_currentModel);

    // ── 4. 解析 JSON ─────────────────────────────────────────
    QJsonParseError perr;
    QJsonDocument doc = QJsonDocument::fromJson(body, &perr);
    if (perr.error != QJsonParseError::NoError || !doc.isObject()) {
        LOG_ERROR(QString("解析：响应 JSON 解析失败: %1").arg(perr.errorString()));
        if (m_aiResultLabel) {
            m_aiResultLabel->setText(QString(
                "❌ 响应解析失败：%1\n\n原始内容（前800字）：\n%2")
                .arg(perr.errorString())
                .arg(bodyText.left(800)));
        }
        return;
    }

    QJsonObject obj = doc.object();
    QString answer;
    if (obj.contains("choices") && obj["choices"].isArray()) {
        QJsonArray choices = obj["choices"].toArray();
        if (!choices.isEmpty()) {
            QJsonObject first = choices[0].toObject();
            QJsonObject message = first["message"].toObject();
            answer = message["content"].toString();
        }
    }
    if (answer.isEmpty()) {
        answer = QString("⚠️ 未解析到 content 字段：\n%1").arg(bodyText.left(2000));
        if (m_aiResultLabel) m_aiResultLabel->setText(answer);
        showAnalysisResultWindow();
        return;
    }

    answer = answer.trimmed();
    // 去掉首尾的 LaTeX 标记 $...$
    if (answer.startsWith('$')) answer = answer.mid(1);
    if (answer.endsWith('$'))   answer = answer.left(answer.length() - 1);
    answer = answer.trimmed();

    // 抽第一行 "y = ..."
    QString expr;
    QStringList lines = answer.split(QRegularExpression("[\\r\\n]+"), QString::SkipEmptyParts);
    for (const QString& ln : lines) {
        QString t = ln.trimmed();
        if (t.startsWith("y", Qt::CaseInsensitive) && t.contains('=')) {
            expr = t;
            break;
        }
    }
    if (expr.isEmpty()) expr = answer.split(QRegularExpression("[\\r\\n]"), QString::SkipEmptyParts).value(0).trimmed();

    // 去掉前缀 y = / y(x) = / f(x) =
    QString cleaned = expr;
    cleaned.remove(QRegularExpression("^[a-zA-Z_][a-zA-Z_0-9]*\\s*(\\(\\s*x\\s*\\))?\\s*=\\s*"));

    LOG_INFO(QString("解析：豆包返回 %1 字符，公式='%2'").arg(answer.length()).arg(cleaned));
    drawFunctionPlot(cleaned, answer);

    // 任务19：绘制完再把结果推到右侧浮窗（drawFunctionPlot 已切回演示视图，
    //        浮窗是顶层窗口，不受页面切换影响，仍浮在课件视图右侧）
    showAnalysisResultWindow();
}

// ============================================================
// 左侧面板收缩/展开（带动画）
// ============================================================
void CoursewareWidget::onToggleLeftPanel()
{
    if (!m_collapseAnim) return;

    m_collapseAnim->stop();
    if (m_leftCollapsed) {
        // 展开
        m_leftCollapsed = false;
        m_collapseBtn->setText("◀");
        m_collapseBtn->setToolTip("收起课件面板");

        m_collapseAnim->setStartValue(0);
        m_collapseAnim->setEndValue(m_leftPanelWidth);
        m_leftPanel->setMinimumWidth(0);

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
        m_collapseBtn->setToolTip("展开课件面板");
        // 保存当前宽度
        if (m_leftPanel->width() > 10) {
            m_leftPanelWidth = m_leftPanel->width();
        }

        m_leftPanel->setMinimumWidth(0);
        m_collapseAnim->setStartValue(m_leftPanel->width());
        m_collapseAnim->setEndValue(0);
    }
    m_collapseAnim->start();
}

// ============================================================
// 添加/导出课件
// ============================================================
void CoursewareWidget::onAddCourseware()
{
    // 弹出文件选择对话框，支持 HTML 和图片格式
    QString filePath = QFileDialog::getOpenFileName(
        this,
        "选择课件文件",
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
        "课件文件 (*.html *.htm *.png *.jpg *.jpeg);;所有文件 (*.*)"
    );

    if (filePath.isEmpty()) return;

    // 复制到 courseware 目录
    QFileInfo srcInfo(filePath);
    QString destDir = QApplication::applicationDirPath() + "/courseware";
    QDir().mkpath(destDir);
    QString destPath = destDir + "/" + srcInfo.fileName();

    if (QFile::copy(filePath, destPath)) {
        QMessageBox::information(this, "添加成功",
            QString("课件 \"%1\" 已成功添加到课件中心！\n"
                    "请切换学科后刷新查看。").arg(srcInfo.fileName()));
        // 刷新当前课件列表
        if (!m_currentSubject.isEmpty()) {
            loadCoursewareHtml(m_currentSubject, m_currentLesson);
        }
    } else {
        QMessageBox::warning(this, "添加失败",
            QString("无法将课件复制到 courseware 目录。\n"
                    "源文件: %1\n"
                    "目标: %2").arg(filePath).arg(destPath));
    }
}

void CoursewareWidget::onExportCourseware()
{
    // 导出当前显示的课件
    if (m_currentLesson.isEmpty()) {
        QMessageBox::information(this, "导出课件",
            "当前没有显示任何课件。\n请先在左侧选择一个课件。");
        return;
    }

    QString filePath = coursewareFile(m_currentLesson + ".html");
    if (!QFileInfo::exists(filePath)) {
        QMessageBox::warning(this, "导出失败",
            QString("课件文件未找到: %1").arg(filePath));
        return;
    }

    // 另存为对话框
    QString savePath = QFileDialog::getSaveFileName(
        this,
        "导出课件",
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
            + "/" + m_currentLesson + "_courseware.html",
        "HTML 文件 (*.html *.htm)"
    );

    if (savePath.isEmpty()) return;

    if (QFile::copy(filePath, savePath)) {
        QMessageBox::information(this, "导出成功",
            QString("课件已成功导出到:\n%1").arg(savePath));
    } else {
        QMessageBox::warning(this, "导出失败",
            QString("无法导出课件文件。\n请检查目标路径是否可写。"));
    }
}

// ============================================================
// Esc 键退出演示 / 退出 WebView 全屏
//   （任务14：原"绘制区全屏"功能已并入演示模式本身的 leftPanel 隐藏，无需 Esc 恢复）
// ============================================================
// 任务19：隐藏课件模块时收起解析结果浮窗
//   （浮窗是独立顶层窗口，不随父窗口一起隐藏，必须显式处理）
void CoursewareWidget::hideEvent(QHideEvent* event)
{
    if (m_resultWindow) m_resultWindow->hide();
    QWidget::hideEvent(event);
}

void CoursewareWidget::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) {
        QWidget* win = window();
        if (win && win->isFullScreen()) {
            win->showNormal();
            if (m_toolbar) m_toolbar->show();
            event->accept();
            return;
        }
        // 演示模式下 Esc 退出演示
        if (m_inPresentationMode) {
            onExitPresentationMode();
            event->accept();
            return;
        }
    }
    QWidget::keyPressEvent(event);
}

bool CoursewareWidget::eventFilter(QObject* watched, QEvent* event)
{
    // ── 捕获 Esc 键：退出演示 / 退出 WebView 全屏 ─────────
    if (event->type() == QEvent::KeyPress) {
        QKeyEvent* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Escape) {
            QWidget* win = window();
            // 1) 窗口全屏 → 退出
            if (win && win->isFullScreen()) {
                win->showNormal();
                if (m_toolbar) m_toolbar->show();
                return true;
            }
            // 2) 演示模式下 Esc 退出演示
            if (m_inPresentationMode) {
                onExitPresentationMode();
                return true;
            }
        }
    }

    // ── 演示模式绘图视图的鼠标事件 ───────────────────────
    //   左键 → 透传给 WhiteboardScene（手写绘制）
    //   右键 → 自由圈选（lasso，红色虚线）→ 释放时取外接矩形
    if (m_inPresentationMode && m_presentView &&
        watched == m_presentView->viewport()) {

        if (event->type() == QEvent::MouseButtonPress) {
            QMouseEvent* me = static_cast<QMouseEvent*>(event);
            // 右键按下 → 开始圈选（任务14：先把浮窗工具栏临时隐藏，避免它拦截 lasso）
            if (me->button() == Qt::RightButton) {
                QPointF scenePos = m_presentView->mapToScene(me->pos());
                if (m_presentationToolBar && m_presentationToolBar->isVisible()) {
                    m_presentationToolBar->hide();
                }
                onPresentationLassoPress(scenePos);
                return true;  // 拦截，自己处理
            }
            // 左键按下 → 透传给场景处理（让 WhiteboardScene 走自己的画笔逻辑）
            return false;
        }

        if (event->type() == QEvent::MouseMove) {
            QMouseEvent* me = static_cast<QMouseEvent*>(event);
            // 右键按下期间的移动 → 更新圈选轨迹
            if (m_isLassoing && (me->buttons() & Qt::RightButton)) {
                QPointF scenePos = m_presentView->mapToScene(me->pos());
                onPresentationLassoMove(scenePos);
                return true;
            }
            // 左键移动 → 透传（场景需要它来画笔）
            return false;
        }

        if (event->type() == QEvent::MouseButtonRelease) {
            QMouseEvent* me = static_cast<QMouseEvent*>(event);
            // 右键释放 → 完成圈选，计算外接矩形（任务14：圈选结束后恢复浮窗显示）
            if (me->button() == Qt::RightButton && m_isLassoing) {
                QPointF scenePos = m_presentView->mapToScene(me->pos());
                onPresentationLassoRelease(scenePos);
                if (m_presentationToolBar && m_inPresentationMode) {
                    m_presentationToolBar->show();
                    positionPresentationToolBar();
                }
                return true;
            }
            // 左键释放 → 透传
            return false;
        }

        // 任务14：视图视口 Resize 时，浮动工具栏跟随重新定位
        if (event->type() == QEvent::Resize) {
            if (m_presentationToolBar && m_presentationToolBar->isVisible()) {
                positionPresentationToolBar();
            }
            return false;  // 透传给 QGraphicsView 处理
        }
    }

    return QWidget::eventFilter(watched, event);
}


