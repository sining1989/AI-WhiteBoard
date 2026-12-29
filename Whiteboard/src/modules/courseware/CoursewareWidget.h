#pragma once
#include <QWidget>
#include <QToolBar>
#include <QToolButton>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QListWidget>
#include <QWebEngineView>
#include <QWebChannel>
#include <QAction>
#include <QPropertyAnimation>
#include <QSplitter>
#include <QComboBox>
#include <QKeyEvent>
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QGraphicsRectItem>
#include <QGraphicsPathItem>
#include <QPainterPath>
#include <QPointF>
#include <QRectF>
#include <QTimer>
#include <QByteArray>
#include <QLineEdit>
#include <QStringList>
#include <QJsonObject>
// 任务15：HTTPS 已改由 core/HttpClient.h（WinHTTP）承载，
//         不再需要 QNetworkAccessManager / QNetworkReply。
// 任务19：HttpClient 提供可取消的请求句柄 wb::HttpRequest（供"停止解析"用）。
#include "core/HttpClient.h"

class AnalysisResultWindow;

// WhiteboardScene/View 复用项目自带的绘图组件
#include "core/WhiteboardScene.h"
#include "core/WhiteboardView.h"

// FlatButton 复用 ToolBar 的统一风格按钮（任务9 Round2 任务8：统一样式）
#include "ui/ToolBar.h"

// ============================================================
// CoursewareWidget - 课件视图
// 左侧：学科课件目录（语文/数学/英语/物理/化学）
// 右侧：WebEngine 渲染互动课件（HTML5 动画） / 演示模式绘制视图 / AI 解析结果
// 支持：化学实验动画（倒液/烧杯）、各学科知识点展示、课件演示（框选→豆包大模型解析）
// ============================================================
class CoursewareWidget : public QWidget
{
    Q_OBJECT
public:
    explicit CoursewareWidget(QWidget* parent = nullptr);

signals:
    void returnToWhiteboardRequested();
    void insertToWhiteboardRequested(const QPixmap& pixmap);  // 插入到白板

private slots:
    void onSubjectChanged(int index);
    void onCourseItemClicked(int row);
    void onReturnClicked();
    void onZoomIn();
    void onZoomOut();
    void onAddCourseware();
    void onExportCourseware();
    void onZoomReset();
    void onInsertToWhiteboard();
    void onToggleLeftPanel();

    // 任务14：撤销/重做/清空（替代原"全屏"按钮）
    void onUndo();
    void onRedo();
    void onClearView();
    void onCurrentStackPageChanged(int index);  // 根据 rightStack 切换更新按钮 enabled

    // ===== 课件演示模式（任务11 Round2 任务3 + 任务12 优化） =====
    void onPresentationMode();                  // 顶部"演示"按钮
    void onExitPresentationMode();              // 退出演示模式
    void onAnalyzeToolClicked();                // 浮动工具栏 - 解析（任务13：原"演示"，调大模型公式识别+绘函数图）
    void onClearSelection();                    // 清除圈选 + 函数图形
    // 右键自由圈选（lasso）三段式事件
    void onPresentationLassoPress(QPointF scenePos);
    void onPresentationLassoMove(QPointF scenePos);
    void onPresentationLassoRelease(QPointF scenePos);
    // 任务15：豆包 API 回调（WinHTTP 后端）
    //   statusCode = 0 表示请求未送达，error 非空
    void onAiHttpFinished(int statusCode, const QByteArray& body, const QString& error);

    // 任务17：AI 结果页交互
    void onBackToPresentation();                // 返回演示视图（错误页兜底出口）
    void onSaveModelAndRetry();                 // 保存手填的 modelName / 接入点 ID 并重新解析
    void onAutoProbeModels();                   // 手动触发"自动探测可用模型"

    // 任务19：用户主动结束解析（中断在飞的 HTTPS 请求，恢复到可再次解析的状态）
    void onStopAnalyze();

    // 任务13：解析成功后在右侧绘制函数图形
    void drawFunctionPlot(const QString& expression, const QString& rawLatex);

private:
    void setupUI();
    void setupTopBar();
    void setupLeftPanel();
    void setupRightPanel();
    void loadCoursewareHtml(const QString& subject, const QString& lessonId);

    // 演示模式辅助
    void enterPresentationMode();
    void exitPresentationMode();
    void buildPresentationToolBar();           // 构建浮动工具栏（任务14：浮在 m_presentView 上）
    void positionPresentationToolBar();        // 任务14：把浮动工具栏定位到视口左下角
    QPixmap grabSelectionPixmap() const;       // 截取框选区域到 QPixmap

    // 任务17：豆包模型自动探测（解决"账号下模型不可用 → 直接 404 卡死"）
    QStringList buildModelChain() const;       // 候选模型链：用户配置优先 + 内置候选
    void        sendAnalyzeRequest();          // 用 m_modelChain[m_modelIdx] 发一次请求
    void        showAiModelExhaustedPage();    // 所有候选都不可用时的汇总页

    // 任务19
    void        clearSelectionOnly();          // 只清圈选（保留已绘制的函数图形）
    void        setAnalyzeBusy(bool busy);     // 统一"解析中/空闲"的按钮状态
    // 把当前结果正文推到右侧浮窗并弹出；statusOverride 非空时强制覆盖状态行
    void        showAnalysisResultWindow(const QString& statusOverride = QString(),
                                         const QString& statusColor = QString());

protected:
    void keyPressEvent(QKeyEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    // 任务19：切走课件模块时，把独立的解析结果浮窗一起收起
    void hideEvent(QHideEvent* event) override;

    // 生成各学科 HTML 课件内容
    QString buildChemistryHtml(const QString& lessonId);
    QString buildPhysicsHtml(const QString& lessonId);
    QString buildMathHtml(const QString& lessonId);
    QString buildChineseHtml(const QString& lessonId);
    QString buildEnglishHtml(const QString& lessonId);

    // 化学动画 HTML 片段
    static QString htmlChemLiquidPour();       // 倒液动画（量杯→烧杯）
    static QString htmlChemHeating();          // 加热实验动画
    static QString htmlChemReaction();         // 化学反应动画（气泡/颜色变化）
    static QString htmlChemPH();               // pH 指示剂动画
    static QString htmlChemElectrolysis();     // 电解动画

    // UI 组件
    QToolBar*      m_toolbar    = nullptr;
    QSplitter*     m_splitter   = nullptr;

    // 左侧导航（可伸缩）
    QWidget*       m_leftPanel  = nullptr;
    QToolButton*   m_collapseBtn = nullptr;
    QPropertyAnimation* m_collapseAnim = nullptr;
    bool           m_leftCollapsed = false;
    int            m_leftPanelWidth = 260;
    QComboBox*     m_subjectCombo = nullptr;
    QListWidget*   m_courseList = nullptr;

    // 右侧内容（QStackedWidget：课件视图 / 演示绘图视图 / AI 结果视图）
    QWidget*       m_rightPanel = nullptr;
    QStackedWidget* m_rightStack = nullptr;   // 0=WebView课件 1=DrawingView演示 2=AI结果
    QWebEngineView* m_webView   = nullptr;

    // 当前学科/课件
    QString        m_currentSubject;
    QString        m_currentLesson;

    // 课件数据（学科 → 课件列表）
    struct Lesson {
        QString id;
        QString icon;
        QString title;
        QString desc;
    };

    QMap<QString, QList<Lesson>> m_coursemap;
    void initCourseMap();

    // ─── 演示模式成员 ───
    bool              m_inPresentationMode = false;
    QAction*          m_presentationAction = nullptr;  // 顶部"演示"按钮
    QAction*          m_exitPresentationAction = nullptr; // 退出按钮
    QWidget*          m_presentationToolBar = nullptr; // 演示模式下浮在绘制视图上的浮动工具栏
    QToolButton*      m_analyzeToolBtn = nullptr;      // 演示按钮（调大模型 OCR）

    // 任务14：撤销/重做/清空按钮
    QAction*          m_undoAction = nullptr;
    QAction*          m_redoAction = nullptr;
    QAction*          m_clearAction = nullptr;

    // 演示模式绘图视图
    WhiteboardScene*  m_presentScene = nullptr;
    WhiteboardView*   m_presentView  = nullptr;
    // 演示视图的画笔实现（必须挂上，否则 Tool_Drawing 不画）
    PenStyleTool*     m_presentPenTool = nullptr;

    // 右键自由圈选（lasso）状态
    bool              m_isLassoing = false;
    QPointF           m_lassoStart;                  // 圈选起点（场景坐标）
    QPainterPath      m_lassoPath;                   // 鼠标轨迹路径
    QGraphicsPathItem* m_lassoPathItem = nullptr;    // 红色虚线 lasso 显示项
    QGraphicsRectItem* m_selectionRectItem = nullptr; // 外接最大矩形显示项
    QRectF            m_selectedRect;                // 外接最大矩形（场景坐标）

    // AI 结果视图
    QLabel*           m_aiResultLabel = nullptr;
    QWidget*          m_aiResultPage = nullptr;

    // 任务17：AI 结果页新增控件（返回演示 / 手填模型 / 自动探测）
    QPushButton*      m_aiBackBtn      = nullptr;   // "← 返回演示视图"
    QLineEdit*        m_aiModelEdit    = nullptr;   // 手填 modelName 或接入点 ID
    QPushButton*      m_aiSaveModelBtn = nullptr;   // "保存并重试"
    QPushButton*      m_aiProbeBtn     = nullptr;   // "自动探测可用模型"

    // 任务19
    QPushButton*          m_aiStopBtn    = nullptr; // "⏹ 停止解析"（仅解析中可用）
    AnalysisResultWindow* m_resultWindow = nullptr; // 右侧可缩放/可关闭的结果浮窗

    // 任务17：模型自动探测状态
    //   404/403（模型不存在或无权限）时不再直接失败，而是自动换下一个候选模型重试，
    //   命中后把可用模型写回 ini，下次直接用它。
    QStringList       m_modelChain;             // 候选模型链
    int               m_modelIdx = 0;           // 当前尝试到第几个
    QString           m_currentModel;           // 本次请求实际使用的模型
    QStringList       m_triedModels;            // 已失败候选（"模型名 (HTTP xxx)"）
    QJsonObject       m_pendingReqBase;         // 请求体模板（不含 model 字段）
    QHash<QString, QString> m_pendingHeaders;   // 本次请求头（含 Authorization）
    QString           m_pendingEndpoint;        // 本次请求端点

    // 网络（豆包大模型）
    // 任务15：HTTPS 走 wb::HttpClient（Windows WinHTTP / 系统 Schannel），
    //         不再使用 QNetworkAccessManager —— 后者需要 OpenSSL DLL，
    //         缺失时会直接抛 "TLS initialization failed"。
    bool              m_aiPending = false;
    // 任务19：当前在飞请求句柄；用户点"停止解析"时 cancel() 立即中断
    wb::HttpRequest::Ptr m_activeRequest;
    // 任务19：请求序号。取消/退出演示时自增，
    //        这样即便响应已经排队到 GUI 线程，旧回调也会被丢弃。
    int               m_analyzeSeq = 0;
};