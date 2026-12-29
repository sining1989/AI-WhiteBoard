#include "MainWindow.h"
#include "ToolBar.h"
#include "FloatingToolBar.h"
#include "TopDockWidget.h"
#include "LayerPanel.h"
#include "ColorPicker.h"
#include "CalligraphyPanel.h"
#include "OugishiPanel.h"
#include "SleepOverlay.h"
#include "RecordingFloatingWidget.h"
#include "StatusFloatingWidget.h"
#include "SettingsDialog.h"
#include "SystemTrayManager.h"
#include "VoiceAssistant.h"
#include "VoiceWakeOverlay.h"
#include "core/WhiteboardScene.h"
#include "core/WhiteboardView.h"
#include "core/Logger.h"
#include "core/AppConfig.h"
#include "core/Translator.h"
#include "modules/export/ExportManager.h"
#include "modules/webpage/WebPageWidget.h"
#include "modules/docimport/DocumentViewWidget.h"
#include "modules/courseware/CoursewareWidget.h"
#include "modules/shapes/ShapeLibrary.h"
#include "modules/undo/EraserTool.h"
#include "tools/RulerTool.h"
#include "tools/ProtractorTool.h"
#include "tools/CompassTool.h"
#include "tools/TriangleRulerTool.h"
#include "tools/MagnifierTool.h"
#include "tools/MaskTool.h"
#include "tools/SelectTool.h"
#include "tools/TextTool.h"
#include "tools/BrushTool.h"
#include "tools/PenStyleTool.h"
#include "tools/ScreenRecorder.h"
#include "tools/ScreenshotTool.h"
#include "tools/DesktopDrawingOverlay.h"
#include "modules/docimport/DocumentImporter.h"
#include "modules/docimport/DocumentViewWidget.h"

#include <QGraphicsOpacityEffect>
#include <QGraphicsPixmapItem>
#include <QComboBox>
#include <QMenuBar>
#include <QStatusBar>
#include <QDockWidget>
#include <QRadioButton>
#include <QButtonGroup>
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QDateTime>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QToolButton>
#include <QStackedWidget>
#include <QMessageBox>
#include <QFileDialog>
#include <QStandardPaths>
#include <QFileInfo>
#include <QDir>
#include <QCloseEvent>
#include <QKeyEvent>
#include <QApplication>
#include <QScreen>
#include <QSlider>
#include <QSpinBox>
#include <QDesktopServices>
#include <QUrl>
#include <QSettings>
#include <QTimer>

MainWindow::MainWindow(QWidget* parent, Qt::WindowFlags flags)
    : QMainWindow(parent, flags | Qt::FramelessWindowHint)  // 无边框窗口，去掉标准标题栏
{
  
    // 读取保存的窗口位置和大小
    QSettings settings("Whiteboard", "WhiteboardApp");
    QVariant geomX = settings.value("Window/geometry_x");
    QVariant geomY = settings.value("Window/geometry_y");
    QVariant geomW = settings.value("Window/geometry_width");
    QVariant geomH = settings.value("Window/geometry_height");
    if (geomX.isValid() && geomY.isValid() && geomW.isValid() && geomH.isValid()) {
        setGeometry(geomX.toInt(), geomY.toInt(), geomW.toInt(), geomH.toInt());
    } else {
        resize(1600, 1000);
    }
    
    // 读取最后打开的路径
    QVariant lastPath = settings.value("Paths/lastOpenPath");
    if (lastPath.isValid()) {
        m_lastOpenPath = lastPath.toString();
    }

    // 初始化核心场景
    m_scene = new WhiteboardScene(this);
    m_view  = new WhiteboardView(m_scene, this);

    // /6：初始化视图栈管理器
    m_viewStack = new QStackedWidget(this);
    m_webPageWidget = nullptr;
    m_docViewWidget = nullptr;
    m_coursewareWidget = nullptr;
    m_whiteboardIndex = -1;
    m_webpageIndex = -1;
    m_docViewIndex = -1;
    m_coursewareIndex = -1;
    
    // 初始化日志和配置
    Logger::instance().log(Logger::INFO, "Application started");
    AppConfig::instance().loadSettings();

    // 初始化功能模块
    m_exportManager  = new ExportManager(m_scene, this);
    m_shapeLibrary   = new ShapeLibrary(m_scene, this);
    m_eraserTool     = new EraserTool(m_scene, this);
    m_rulerTool      = new RulerTool(m_scene, this);
    m_protractorTool = new ProtractorTool(m_scene, this);
    m_compassTool    = new CompassTool(m_scene, this);
    m_triangleRulerTool = new TriangleRulerTool(m_scene, this);
    m_magnifierTool  = new MagnifierTool(m_scene, this);
    m_maskTool       = new MaskTool(m_scene, this);
    m_selectTool     = new SelectTool(m_scene, this);
    m_textTool       = new TextTool(m_scene, this);
    m_brushTool      = new BrushTool(m_scene, this);     // 保留旧实例（兼容）
    m_penStyleTool   = new PenStyleTool(m_scene, this);  // 统一画笔工具
    m_penStyleCombo  = nullptr;                          // 在 setupToolBar 中创建
    m_recorder       = new ScreenRecorder(this);         // 录屏控制器
    m_screenshotTool = new ScreenshotTool(m_scene, this); // 截图工具
    // 桌面绘制覆盖层（按需创建）
    m_desktopDrawingOverlay = nullptr;
    m_docImporter    = new DocumentImporter(m_scene, this); // 文档导入
    m_recordAction   = nullptr;
    m_recordStatusLabel = nullptr;
    // 设置对话框
    m_settingsDialog = nullptr;

    // 撤销重做动作
    m_undoAction         = nullptr;
    m_redoAction         = nullptr;

    // 演示模式
    m_presentationMode = false;

    // 全屏模式
    m_fullscreenMode = false;
    m_desktopMode = false;
    m_modeToggleBtn = nullptr;
    m_uiFadeAnim = nullptr;

    // /8：功能模式（白板/网页/文档/桌面互斥）
    m_currentMode = "whiteboard";

    // 悬浮工具栏（网页标注）
    m_webToolBar = nullptr;

    // 顶部悬浮工具栏
    m_topDock = nullptr;

    // 颜色面板
    m_colorDock = nullptr;

    // 休眠叠加层
    m_sleepOverlay = nullptr;

    // 注入工具到场景
    m_scene->setEraserTool(m_eraserTool);
    m_scene->setPenStyleTool(m_penStyleTool);
    m_scene->setShapeLibrary(m_shapeLibrary);

    setupUI();
    setupToolBar();
     setupDockPanels(); // 简化界面：只显示白板视图和工具栏
    setupStatusBar();
    setupConnections();

    // /6：将白板视图添加到视图栈，并设置为当前视图
    m_viewStack->addWidget(m_view);
    m_whiteboardIndex = 0;
    setCentralWidget(m_viewStack);
    updateTitle();

    // 默认全屏启动
    m_fullscreenMode = true;
    showFullScreen();

    // 初始化模式灰化状态：白板模式，白板按钮灰化，其余三个点亮
    setCurrentMode("whiteboard");

    // 系统托盘
    setupSystemTray();

    // 语音助手
    setupVoiceAssistant();
}

MainWindow::~MainWindow()
{
    // 1. 停止录屏（如果正在录制），确保 FFmpeg 进程正常终止
    if (m_recorder && (m_recorder->isRecording() || m_recorder->isPaused())) {
        m_recorder->stop();
    }

    // 2. 停止语音助手后台线程
    if (m_voiceAssistant && m_voiceAssistant->isListening()) {
        m_voiceAssistant->stop();
    }

    // 3. 保存窗口状态和设置（兜底：closeEvent 未触发时也保存）
    AppConfig::instance().setWindowGeometry(geometry());
    if (!m_lastOpenPath.isEmpty()) {
        AppConfig::instance().setLastOpenPath(m_lastOpenPath);
    }
    AppConfig::instance().saveSettings();
    Logger::instance().log(Logger::INFO, "Application closed");

    // 4. 清理无父窗口的组件（这些组件创建时未指定 parent，
    //    或运行期间 parent 被置为 nullptr，不会被 Qt 父子机制自动销毁）

    // FloatingToolBar：桌面模式悬浮侧边工具栏（parent = nullptr）
    if (m_webToolBar) {
        m_webToolBar->hide();
        delete m_webToolBar;
        m_webToolBar = nullptr;
    }

    // SleepOverlay：休眠全屏时钟叠加层（parent = nullptr）
    if (m_sleepOverlay) {
        m_sleepOverlay->hide();
        delete m_sleepOverlay;
        m_sleepOverlay = nullptr;
    }

    // DesktopDrawingOverlay：桌面绘制全屏覆盖层（parent = nullptr）
    if (m_desktopDrawingOverlay) {
        m_desktopDrawingOverlay->hide();
        delete m_desktopDrawingOverlay;
        m_desktopDrawingOverlay = nullptr;
    }

    // VoiceWakeOverlay：语音唤醒波纹动画覆盖层（parent = nullptr）
    if (m_voiceWakeOverlay) {
        m_voiceWakeOverlay->hide();
        delete m_voiceWakeOverlay;
        m_voiceWakeOverlay = nullptr;
    }

    // 注：m_scene, m_view, m_viewStack, m_exportManager, m_shapeLibrary,
    //     m_eraserTool, m_rulerTool, m_protractorTool, m_compassTool,
    //     m_triangleRulerTool, m_magnifierTool, m_maskTool, m_selectTool,
    //     m_textTool, m_brushTool, m_penStyleTool, m_recorder, m_screenshotTool,
    //     m_docImporter, m_layerPanel, m_layerDock, m_calligraphyPanel,
    //     m_calligraphyDock, m_ougishiPanel, m_ougishiDock, m_statusWidget,
    //     m_toolBar, m_modeToggleBtn, m_colorPicker, m_voiceAssistant,
    //     m_voiceStatusLabel, m_trayManager, m_recordingWidget,
    //     m_settingsDialog 等组件均以 this 为 parent 创建，
    //     会由 Qt 父子对象树自动递归销毁，无需手动 delete。
}

void MainWindow::setupUI()
{
    // 设置明亮现代化主题
    setStyleSheet(R"(
        //QMainWindow {
        //    background-color: #f5f5f5;
        //}
        QMenuBar {
            background-color: #ffffff;
            color: #333333;
            border-bottom: 1px solid #e0e0e0;
        }
        QMenuBar::item:selected {
            background-color: #e3f2fd;
            color: #1976d2;
        }
        QMenu {
            background-color: #ffffff;
            color: #333333;
            border: 1px solid #e0e0e0;
        }
        QMenu::item:selected {
            background-color: #e3f2fd;
            color: #1976d2;
        }
        QToolBar {
            background-color: #ffffff;
            border: none;
            border-bottom: 1px solid #e0e0e0;
            spacing: 4px;
            padding: 2px;
        }
        QToolButton {
            background-color: transparent;
            color: #555555;
            border: 1px solid transparent;
            border-radius: 4px;
            padding: 4px 8px;
            font-size: 12px;
        }
        QToolButton:hover {
            background-color: #e3f2fd;
            border-color: #bbdefb;
            color: #1976d2;
        }
        QToolButton:checked {
            background-color: #e3f2fd;
            color: #1976d2;
            border-color: #90caf9;
        }
        QDockWidget {
            background-color: #ffffff;
            color: #333333;
        }
        QDockWidget::title {
            background-color: #e3f2fd;
            color: #1976d2;
            padding: 4px;
            font-weight: bold;
        }
        QStatusBar {
            background-color: #ffffff;
            color: #555555;
            border-top: 1px solid #e0e0e0;
        }
        QLabel {
            color: #333333;
        }
    )");
}


void MainWindow::setupToolBar()
{
    // ---- 主工具栏（底部悬浮工具栏）----
    m_toolBar = new ToolBar(this);
    connect(m_toolBar, &ToolBar::toolSelected, this, [this](const QString& tool) {
        if (tool == "pen")             onToolPen();
        else if (tool == "brush")      onToolBrush();
        else if (tool == "highlight") {
            // 荧光笔：切换到画笔工具 + 荧光笔风格
            PenStyleTool::applyPreset(m_penStyleTool, PenStyleTool::Style_Highlight);
            m_scene->setCurrentTool(WhiteboardScene::Tool_Drawing);
            showStatusMessage("荧光笔模式", 2000);
        }
        else if (tool == "eraser")     onToolEraser();
        else if (tool == "text")       onToolText();
        else if (tool == "ruler")      onToolRuler();
        else if (tool == "protractor") onToolProtractor();
        else if (tool == "compass")        onToolCompass();
        else if (tool == "triangle_ruler") onToolTriangleRuler();
        else if (tool == "magnifier")      onToolMagnifier();
        else if (tool == "mask")           onToolMask();
        else if (tool == "select")         onToolSelect();
        else if (tool == "undo")       onUndo();
        else if (tool == "redo")       onRedo();
        else if (tool == "clear")      m_scene->clearAll();
        else if (tool == "webpage")    onOpenWebPage();
        else if (tool == "open_doc")   onSwitchToDocument();  // 直接切换到文档视图，不弹文件对话框
        else if (tool == "screenshot") {
            onScreenshot();
        }
        else if (tool == "calligraphy") {
            // 切换书法模式
            m_scene->setCalligraphyEnabled(!m_scene->isCalligraphyEnabled());
            showStatusMessage(
                m_scene->isCalligraphyEnabled() ? "书法模式已开启" : "书法模式已关闭", 2000);
        }
        // 形状子工具（shape_line / shape_rect / shape_ellipse 等）
        else if (tool.startsWith("shape_")) {
            onToolShape(tool);
        }
    });

    // 连接工具栏缩放和背景信号
    connect(m_toolBar, &ToolBar::zoomInRequested, this, &MainWindow::onZoomIn);
    connect(m_toolBar, &ToolBar::zoomOutRequested, this, &MainWindow::onZoomOut);
    connect(m_toolBar, &ToolBar::zoomResetRequested, this, &MainWindow::onZoomReset);
    connect(m_toolBar, &ToolBar::backgroundStyleChanged, this, [this](int index) {
        // 与 ToolBar.cpp bgOptions 顺序一致：米字格/网格/点阵/黑板/暗格/黑横线/浅灰/纯白
        BackgroundStyle styles[] = {
            BackgroundStyle::MiZiGe,
            BackgroundStyle::Grid,
            BackgroundStyle::DotGrid,
            BackgroundStyle::Blackboard,
            BackgroundStyle::BlackWhite,
            BackgroundStyle::BlackWhiteRuled,
            BackgroundStyle::SolidGray,
            BackgroundStyle::SolidWhite  // 新增白色背景
        };
        if (index >= 0 && index < 8) {
            m_view->setBackgroundStyle(styles[index]);
            showStatusMessage("背景样式已切换", 1000);
        }
    });

    // 将工具栏放置在屏幕底部中央（悬浮层效果）
    // WindowStaysOnTopHint：确保 ToolBar 始终在白板视图上方，不被遮挡
    m_toolBar->setWindowFlags(Qt::FramelessWindowHint | Qt::Tool | Qt::WindowStaysOnTopHint);
    m_toolBar->positionAtScreenBottom();
    m_toolBar->show();

    // ---- 演示模式切换按钮（浮动在角落）----
    m_modeToggleBtn = new QToolButton(this);
    m_modeToggleBtn->setText("🖵");
    m_modeToggleBtn->setToolTip("退出演示模式");
    m_modeToggleBtn->setFixedSize(40, 40);
    m_modeToggleBtn->setVisible(false);
    m_modeToggleBtn->raise();
    m_modeToggleBtn->move(width() - 60, height() - 60);
    m_modeToggleBtn->setStyleSheet(R"(
        QToolButton {
            background: rgba(255, 255, 255, 250);
            color: #555;
            border: 1px solid #ddd;
            border-radius: 20px;
            font-size: 18px;
        }
        QToolButton:hover {
            background: rgba(66, 133, 244, 0.9);
            border-color: #90caf9;
            color: white;
        }
    )");
    connect(m_modeToggleBtn, &QToolButton::clicked, this, &MainWindow::onTogglePresentationMode);

    // 颜色选择器（浮动面板）
    m_colorPicker = new ColorPicker(this);
    m_colorPicker->move(width() - m_colorPicker->width() - 20, height() / 2 - m_colorPicker->height() / 2);
    m_colorPicker->raise();

    connect(m_colorPicker, &ColorPicker::colorChanged, this, &MainWindow::onColorChanged);
    connect(m_colorPicker, &ColorPicker::penWidthChanged, this, &MainWindow::onPenWidthChanged);

    // 工具栏内联颜色/粗细/橡皮擦大小控件 → 同步场景和颜色选择器
    connect(m_toolBar, &ToolBar::colorChanged, this, [this](const QColor& c) {
        m_scene->setPenColor(c);
        // 同步颜色选择器的颜色（不触发循环，因为没有反向连接）
    });
    connect(m_toolBar, &ToolBar::penWidthChanged, this, [this](int w) {
        m_scene->setPenWidth(w);
    });
    connect(m_toolBar, &ToolBar::eraserSizeChanged, this, [this](int s) {
        if (m_eraserTool) m_eraserTool->setEraserSize(s);
    });

    // 颜色选择器 → 同步工具栏颜色按钮（双向同步）
    connect(m_colorPicker, &ColorPicker::colorChanged, m_toolBar, [this](const QColor& c) {
        m_toolBar->setCurrentColor(c);
    });

    // 连接工具栏可见性信号
    connect(m_toolBar, &ToolBar::visibilityChanged, this, &MainWindow::onToolBarVisibilityChanged);

    // 连接白板菜单动作
    connect(m_toolBar, &ToolBar::menuAction, this, &MainWindow::onMenuAction);

    // ---- 悬浮侧边工具栏（FloatingToolBar）----
    // 使用无父窗口独立置顶模式，确保在任何视图（包括白板）上方显示
    m_webToolBar = new FloatingToolBar(nullptr);
    m_webToolBar->setWindowFlags(Qt::FramelessWindowHint | Qt::Tool | Qt::WindowStaysOnTopHint);
    m_webToolBar->setAnchor(FloatingToolBar::Anchor::Left);  // 默认左侧显示
    m_webToolBar->setDockMargin(20);
    // 初始化：定位到屏幕左侧垂直居中
    {
        QScreen* scr = QApplication::primaryScreen();
        if (scr) {
            QRect sg = scr->availableGeometry();
            m_webToolBar->adjustSize();
            int tbW = m_webToolBar->width() > 0 ? m_webToolBar->width() : 80;
            int tbH = m_webToolBar->height() > 0 ? m_webToolBar->height() : 400;
            m_webToolBar->move(sg.left() + 16, sg.top() + (sg.height() - tbH) / 2);
        }
    }
    // 默认隐藏：仅桌面模式下才显示
    m_webToolBar->hide();

    // 连接 FloatingToolBar 工具选择信号
    // 桌面模式下点击工具按钮不切换到白板页面
    // (续)：桌面模式下画笔/形状/工具/文字 → 启动桌面绘制叠加层
    connect(m_webToolBar, &FloatingToolBar::toolSelected, this, [this](const QString& tool) {

        // ── 桌面模式：画笔/高亮/文字/形状 → 直接在桌面绘制 ────
        bool isDrawingTool = (tool == "pen" || tool == "brush" || tool == "highlight"
                              || tool == "text" || tool.startsWith("shape_") || tool == "eraser");
        bool isMeasureTool = (tool == "ruler" || tool == "triangle_ruler"
                              || tool == "protractor" || tool == "compass"
                              || tool == "magnifier" || tool == "mask");

        if (m_desktopMode && (isDrawingTool || isMeasureTool)) {
            // 未创建 overlay 时创建
            if (!m_desktopDrawingOverlay) {
                m_desktopDrawingOverlay = new DesktopDrawingOverlay();
                connect(m_desktopDrawingOverlay, &DesktopDrawingOverlay::drawingFinished,
                        this, &MainWindow::onDesktopDrawingFinished);
                connect(m_desktopDrawingOverlay, &DesktopDrawingOverlay::cancelled,
                        this, &MainWindow::onDesktopDrawingCancelled);
            }

            // 桌面持久模式：Enter 只提交文字，不返回白板
            m_desktopDrawingOverlay->setDesktopPersistMode(true);

            // 设置穿透区域（FloatingToolBar），鼠标移入时自动转发事件
            if (m_webToolBar) {
                m_desktopDrawingOverlay->setPassthroughWidgets({ m_webToolBar });
            }
            
            // 设置工具类型
            if (tool == "pen") {
                m_desktopDrawingOverlay->setToolType(DesktopToolType::Pen);
            } else if (tool == "brush") {
                m_desktopDrawingOverlay->setToolType(DesktopToolType::Pen);
                m_desktopDrawingOverlay->setPenWidth(m_penStyleTool->penWidth() * 1.5);
            } else if (tool == "highlight") {
                m_desktopDrawingOverlay->setToolType(DesktopToolType::Pen);
                m_desktopDrawingOverlay->setPenWidth(20);
            } else if (tool == "eraser") {
                m_desktopDrawingOverlay->setToolType(DesktopToolType::Eraser);
                m_desktopDrawingOverlay->setPenWidth(30);
            } else if (tool == "text") {
                m_desktopDrawingOverlay->setToolType(DesktopToolType::Text);
            } else if (tool.startsWith("shape_")) {
                m_desktopDrawingOverlay->setToolType(DesktopToolType::Shape);
                // 设置形状类型（支持所有形状）
                QString shapeId = tool.mid(6);
                if (shapeId == "line") m_desktopDrawingOverlay->setShapeType(Shape_Line);
                else if (shapeId == "rect") m_desktopDrawingOverlay->setShapeType(Shape_Rectangle);
                else if (shapeId == "roundrect") m_desktopDrawingOverlay->setShapeType(Shape_RoundRect);
                else if (shapeId == "ellipse") m_desktopDrawingOverlay->setShapeType(Shape_Ellipse);
                else if (shapeId == "triangle") m_desktopDrawingOverlay->setShapeType(Shape_Triangle);
                else if (shapeId == "rtriangle") m_desktopDrawingOverlay->setShapeType(Shape_RightTriangle);
                else if (shapeId == "diamond") m_desktopDrawingOverlay->setShapeType(Shape_Diamond);
                else if (shapeId == "pentagon") m_desktopDrawingOverlay->setShapeType(Shape_Pentagon);
                else if (shapeId == "hexagon") m_desktopDrawingOverlay->setShapeType(Shape_Hexagon);
                else if (shapeId == "star") m_desktopDrawingOverlay->setShapeType(Shape_Star5);
                else if (shapeId == "arrow") m_desktopDrawingOverlay->setShapeType(Shape_Arrow);
                else if (shapeId == "darrow") m_desktopDrawingOverlay->setShapeType(Shape_DoubleArrow);
                else if (shapeId == "cloud") m_desktopDrawingOverlay->setShapeType(Shape_Cloud);
                else if (shapeId == "heart") m_desktopDrawingOverlay->setShapeType(Shape_Heart);
                else if (shapeId == "cross") m_desktopDrawingOverlay->setShapeType(Shape_Cross);
                else m_desktopDrawingOverlay->setShapeType(Shape_Line);
            }
            
            // 同步画笔颜色
            if (m_penStyleTool) {
                m_desktopDrawingOverlay->setPenColor(m_penStyleTool->penColor());
            }
            
            // 显示工具提示
            QString toolName;
            if (tool == "pen")            toolName = "钢笔";
            else if (tool == "brush")     toolName = "毛笔";
            else if (tool == "highlight") toolName = "荧光笔";
            else if (tool == "eraser")    toolName = "橡皮擦";
            else if (tool == "text")      toolName = "文字";
            else if (tool == "ruler")     toolName = "直尺";
            else if (tool == "protractor")toolName = "量角器";
            else if (tool == "compass")   toolName = "圆规";
            else if (tool == "triangle_ruler") toolName = "三角尺";
            else if (tool == "magnifier") toolName = "放大镜";
            else if (tool == "mask")      toolName = "遮罩";
            else if (tool.startsWith("shape_")) toolName = "形状";
            showStatusMessage(QString("桌面模式：%1 - 左键绘制，ESC取消，Enter保存").arg(toolName), 4000);

            // 显示全屏绘制层（FloatingToolBar 仍保持可见，悬在上面）
            m_desktopDrawingOverlay->showFullScreen();
            m_desktopDrawingOverlay->raise();
            // FloatingToolBar 需要置顶，避免被覆盖层挡住
            if (m_webToolBar) {
                m_webToolBar->raise();
                m_webToolBar->activateWindow();
            }
            return;
        }

        // ── 非桌面模式或其他工具：正常激活白板工具 ─────────────
        if (tool == "pen")             onToolPen();
        else if (tool == "brush")      onToolBrush();
        else if (tool == "highlight") {
            PenStyleTool::applyPreset(m_penStyleTool, PenStyleTool::Style_Highlight);
            m_scene->setCurrentTool(WhiteboardScene::Tool_Drawing);
        }
        else if (tool == "eraser")          onToolEraser();
        else if (tool == "text")            onToolText();
        else if (tool == "calligraphy") {
            m_scene->setCalligraphyEnabled(!m_scene->isCalligraphyEnabled());
        }
        else if (tool == "ruler")           onToolRuler();
        else if (tool == "protractor")      onToolProtractor();
        else if (tool == "compass")         onToolCompass();
        else if (tool == "triangle_ruler")  onToolTriangleRuler();
        else if (tool == "magnifier")       onToolMagnifier();
        else if (tool == "mask")            onToolMask();
        else if (tool == "select")          onToolSelect();
        else if (tool == "webpage")         onOpenWebPage();
        else if (tool.startsWith("shape_")) onToolShape(tool);
    });

    // 连接 FloatingToolBar 显示白板信号
    // /10：白板按钮信号，切换到白板模式
    connect(m_webToolBar, &FloatingToolBar::whiteboardButtonClicked, this, [this]() {
        onSwitchToWhiteboard();
    });
    // 保留旧信号兼容（如果还在使用）
    connect(m_webToolBar, &FloatingToolBar::showWhiteboardRequested, this, [this]() {
        onSwitchToWhiteboard();
    });

    // 连接 FloatingToolBar 截图信号（任务9：修复关闭崩溃）
    connect(m_webToolBar, &FloatingToolBar::screenshotRequested, 
            this, &MainWindow::onScreenshot, Qt::UniqueConnection);


    // 连接 FloatingToolBar 打开文件信号（已移除文档按钮，此连接保留以备将来使用）
    // connect(m_webToolBar, &FloatingToolBar::openFileRequested, this, &MainWindow::onOpenDocument);

    // 连接 FloatingToolBar 橡皮擦大小变化信号
    connect(m_webToolBar, &FloatingToolBar::eraserSizeChanged, this, [this](int size) {
        if (m_toolBar) m_toolBar->setEraserSize(size);
        if (m_scene && m_scene->activeTool()) {
            // 同步到橡皮擦工具
        }
    });

    // FloatingToolBar 默认隐藏，点击"显示桌面"后才出现
    // m_webToolBar->show();  // 移除默认显示
}

void MainWindow::setupDockPanels()
{
    // 图层面板
    m_layerPanel = new LayerPanel(m_scene->layerManager(), this);
    m_layerDock  = new QDockWidget("图层管理", this);
    m_layerDock->setWidget(m_layerPanel);
    m_layerDock->setAllowedAreas(Qt::RightDockWidgetArea | Qt::LeftDockWidgetArea);
    addDockWidget(Qt::RightDockWidgetArea, m_layerDock);
    m_layerDock->hide();  // 默认隐藏

    // 书法字帖面板
    m_calligraphyPanel = new CalligraphyPanel(this);
    // *** 关键：注入场景，使书法模块真正可用 ***
    m_calligraphyPanel->setScene(m_scene);

    m_calligraphyDock  = new QDockWidget("书法字帖模板", this);
    m_calligraphyDock->setWidget(m_calligraphyPanel);
    m_calligraphyDock->setAllowedAreas(Qt::RightDockWidgetArea | Qt::BottomDockWidgetArea);
    addDockWidget(Qt::RightDockWidgetArea, m_calligraphyDock);
    m_calligraphyDock->hide();  // 默认隐藏
    tabifyDockWidget(m_layerDock, m_calligraphyDock);

    // 毛笔书法面板（Ougishi）
    m_ougishiPanel = new OugishiPanel(this);
    m_ougishiDock  = new QDockWidget("毛笔书法", this);
    m_ougishiDock->setWidget(m_ougishiPanel);
    m_ougishiDock->setAllowedAreas(Qt::RightDockWidgetArea | Qt::BottomDockWidgetArea);
    addDockWidget(Qt::RightDockWidgetArea, m_ougishiDock);
    m_ougishiDock->hide();  // 默认隐藏
    tabifyDockWidget(m_calligraphyDock, m_ougishiDock);
}

void MainWindow::setupStatusBar()
{
    // 创建左下角悬浮状态消息窗口替代状态栏
    m_statusWidget = new StatusFloatingWidget(this);

    // 隐藏 Qt 原生状态栏
    statusBar()->hide();
}

void MainWindow::setupConnections()
{
    connect(m_scene->undoStack(), &QUndoStack::indexChanged,
            this, &MainWindow::updateUndoRedoActions);
    connect(m_scene->undoStack(), &QUndoStack::canUndoChanged,
            this, &MainWindow::updateUndoRedoActions);
    connect(m_scene->undoStack(), &QUndoStack::canRedoChanged,
            this, &MainWindow::updateUndoRedoActions);

    // undo/redo 时刷新图层统计（仅当面板存在时）
    if (m_layerPanel) {
        connect(m_scene->undoStack(), &QUndoStack::indexChanged,
                m_layerPanel, &LayerPanel::refreshLayerStats);
        connect(m_scene, &WhiteboardScene::strokeFinished,
                m_layerPanel, &LayerPanel::refreshLayerStats);
    }

    // 视图缩放变化 → 更新状态栏
    connect(m_view, &WhiteboardView::zoomChanged,
            this, &MainWindow::onZoomChanged);

    // 录屏状态/时长信号
    connect(m_recorder, &ScreenRecorder::stateChanged,
            this, &MainWindow::onRecordingStateChanged);
    connect(m_recorder, &ScreenRecorder::durationChanged,
            this, &MainWindow::onRecordingDurationChanged);
    connect(m_recorder, &ScreenRecorder::error,
            [this](const QString& msg) {
                showStatusMessage("录屏错误: " + msg, 5000);
            });
    connect(m_recorder, &ScreenRecorder::recordingStopped,
            [this](const QString& filePath) {
                showStatusMessage("录屏已保存: " + filePath, 5000);
                QMessageBox::information(this, "录屏完成",
                    QString("视频已保存至：\n%1").arg(filePath));
            });

    // 录屏控制已移至主菜单，工具栏不再发出录屏信号
    // （ToolBar::recordStartRequested 等已移除）

    // 初始化休眠叠加层
    m_sleepOverlay = new SleepOverlay();
    connect(m_sleepOverlay, &SleepOverlay::wakeUpRequested, this, [this]() {
        // 唤醒：恢复窗口置顶标志并重新显示
        setWindowFlags(windowFlags() | Qt::WindowStaysOnTopHint);
        show();
        raise();
        activateWindow();
        if (m_fullscreenMode) showFullScreen();
        showStatusMessage("白板已唤醒", 2000);
    });

    // 初始化录屏悬浮控制窗（任务3）
    m_recordingWidget = new RecordingFloatingWidget(this);
    m_recordingWidget->hide();  // 默认隐藏
    // 连接悬浮窗按钮信号
    connect(m_recordingWidget, &RecordingFloatingWidget::pauseRequested, this, [this]() {
        if (!m_recorder) return;
        if (m_recorder->isPaused())
            m_recorder->resume();
        else
            m_recorder->pause();
    });
    connect(m_recordingWidget, &RecordingFloatingWidget::stopRequested, this, &MainWindow::onStopRecording);

    // 截图插入白板后自动切换回白板视图
    if (m_screenshotTool) {
        connect(m_screenshotTool, &ScreenshotTool::insertedToWhiteboard,
                this, &MainWindow::onSwitchToWhiteboard);
    }
}

// ============================================================
// 系统托盘初始化
// ============================================================
void MainWindow::setupSystemTray()
{
    m_trayManager = new SystemTrayManager(this, this);

    if (!m_trayManager->isAvailable()) {
        delete m_trayManager;
        m_trayManager = nullptr;
        return;
    }

    // 托盘：显示白板
    connect(m_trayManager, &SystemTrayManager::showRequested, this, [this]() {
        showNormal();
        if (m_fullscreenMode) showFullScreen();
        raise();
        activateWindow();
    });

    // 托盘：隐藏白板（已在 SystemTrayManager 内部处理，只需联动状态）
    connect(m_trayManager, &SystemTrayManager::hideRequested, this, []() {
        // 主窗口 hide() 已在 SystemTrayManager 内调用
    });

    // 托盘：新建白板
    connect(m_trayManager, &SystemTrayManager::newBoardRequested,
            this, &MainWindow::onNewBoard);

    // 托盘：截图
    connect(m_trayManager, &SystemTrayManager::screenshotRequested,
            this, &MainWindow::onScreenshot);

    // 托盘：退出（已在 SystemTrayManager 内直接调用 qApp->quit()）
    connect(m_trayManager, &SystemTrayManager::quitRequested, this, [this]() {
        // 强制退出（跳过 closeEvent 拦截）
        AppConfig::instance().setWindowGeometry(geometry());
        AppConfig::instance().saveSettings();
        qApp->quit();
    });

    // 托盘：打开语音唤醒服务
    connect(m_trayManager, &SystemTrayManager::voiceServiceRequested, this, [this]() {
        // 如果语音助手已停止或不可用，重新启动
        if (m_voiceAssistant) {
            if (!m_voiceAssistant->isListening()) {
                m_voiceAssistant->start();
                showStatusMessage("🎙 正在重新启动语音唤醒...", 2000);
            } else {
                showStatusMessage("🎙 语音唤醒已在运行中", 2000);
            }
        }
    });

    // 录屏状态联动托盘图标提示
    if (m_recorder) {
        connect(m_recorder, &ScreenRecorder::stateChanged, this, [this](int state) {
            if (m_trayManager) {
                m_trayManager->updateRecordingState(state == 1 /*QMediaRecorder::RecordingState*/);
            }
        });
    }

    m_trayManager->showMessage("白板工具",
        "白板工具已启动，点击任务栏图标显示/隐藏窗口",
        QSystemTrayIcon::Information, 2000);
}

// ============================================================
// 语音助手初始化
// ============================================================
void MainWindow::setupVoiceAssistant()
{
    m_voiceAssistant = new VoiceAssistant(this);

    // ── 旧版兼容标签（保留，但不再主要使用）────────────────────────────────
    m_voiceStatusLabel = new QLabel(this);
    m_voiceStatusLabel->setFixedSize(260, 36);
    m_voiceStatusLabel->setAlignment(Qt::AlignCenter);
    m_voiceStatusLabel->setStyleSheet(
        "QLabel {"
        "  background:rgba(30,30,30,180); color:white;"
        "  border-radius:18px; font-size:12px; padding:0 10px;"
        "}"
    );
    m_voiceStatusLabel->hide();

    // ── 新：波纹动画 Overlay ─────────────────────────────────────────────────
    m_voiceWakeOverlay = new VoiceWakeOverlay(nullptr);   // 顶级窗口
    m_voiceWakeOverlay->hide();

    // 状态变化 → 更新气泡
    connect(m_voiceAssistant, &VoiceAssistant::statusChanged,
            this, &MainWindow::showVoiceStatus);

    // 唤醒事件 → 波纹动画
    connect(m_voiceAssistant, &VoiceAssistant::wakeWordDetected, this, [this]() {
        showVoiceStatus(QString::fromUtf8("小白已就绪，请说出指令..."));
        if (m_voiceWakeOverlay) {
            m_voiceWakeOverlay->reposition(this);
            m_voiceWakeOverlay->setStateWake(QString::fromUtf8("小白已唤醒，请说指令"));
        }
    });

    // 命令识别 → 执行 + 显示结果
    connect(m_voiceAssistant, &VoiceAssistant::commandRecognized,
            this, [this](const QString& cmd) {
        if (m_voiceWakeOverlay) {
            m_voiceWakeOverlay->reposition(this);
            m_voiceWakeOverlay->setStateListening(QString::fromUtf8("指令: ") + cmd);
        }
        onVoiceCommand(cmd);
    });

    // 可用性变化
    connect(m_voiceAssistant, &VoiceAssistant::availabilityChanged, this, [this](bool ok) {
        if (ok) {
            showVoiceStatus(QString::fromUtf8("请说[你好，小白]唤醒语音助手"));
            if (m_voiceWakeOverlay) {
                m_voiceWakeOverlay->reposition(this);
                m_voiceWakeOverlay->setStateIdle(QString::fromUtf8("请说[你好小白]唤醒"));
            }
        } else {
            if (m_voiceStatusLabel) m_voiceStatusLabel->hide();
            if (m_voiceWakeOverlay) m_voiceWakeOverlay->setStateHidden();
        }
    });

    // 用户用语音主动退出唤醒
    connect(m_voiceAssistant, &VoiceAssistant::voiceStopRequested, this, [this]() {
        {
            // 避免 MSVC 对中文引号的 UDL 误判，单独构造字符串
            QString msg = QString::fromUtf8("\xF0\x9F\x8E\x99 ");
            msg += QString::fromUtf8("\xe8\xaf\xad\xe9\x9f\xb3\xe5\x94\xa4\xe9\x86\x92");  // 语音唤醒
            msg += QString::fromUtf8("\xe5\xb7\xb2\xe5\x85\xb3\xe9\x97\xad");              // 已关闭
            msg += QString::fromUtf8("\xef\xbc\x88\xe9\x87\x8d\xe6\x96\xb0\xe5\x90\xaf\xe5\x8a\xa8\xe5\x8f\xaf\xe5\x86\x8d\xe6\xac\xa1\xe4\xbd\xbf\xe7\x94\xa8\xef\xbc\x89");  // （重新启动可再次使用）
            showStatusMessage(msg, 5000);
        }
        if (m_voiceWakeOverlay) m_voiceWakeOverlay->setStateHidden();
        if (m_voiceStatusLabel) m_voiceStatusLabel->hide();
    });

    // 启动语音识别（后台线程）
    m_voiceAssistant->start();
}

void MainWindow::showVoiceStatus(const QString& msg)
{
    // 旧版标签（白板模式下用于 statusBar 提示）
    if (m_voiceStatusLabel) {
        m_voiceStatusLabel->setText("🎙 " + msg);
        m_voiceStatusLabel->move(16, height() - 60);
        m_voiceStatusLabel->show();
        m_voiceStatusLabel->raise();
    }

    // 新版 Overlay（麦克风+波纹，始终在最顶层）
    if (m_voiceWakeOverlay) {
        m_voiceWakeOverlay->reposition(this);
        // 普通状态提示 → Idle 气泡
        if (m_voiceWakeOverlay->isVisible()) {
            // 只刷新文字，不重置动画状态
            update();
        }
    }
}

void MainWindow::onVoiceCommand(const QString& cmd)
{
    // 根据命令ID执行对应操作
    if (cmd == "new_board") {
        onNewBoard();
    } else if (cmd == "clear_board") {
        m_scene->clearAll();
    } else if (cmd == "screenshot") {
        onScreenshot();
    } else if (cmd == "start_record") {
        onStartRecording();
    } else if (cmd == "stop_record") {
        onStopRecording();
    } else if (cmd == "undo") {
        onUndo();
    } else if (cmd == "redo") {
        onRedo();
    } else if (cmd == "zoom_in") {
        onZoomIn();
    } else if (cmd == "zoom_out") {
        onZoomOut();
    } else if (cmd == "fullscreen") {
        if (!m_fullscreenMode) onToggleFullscreen();
    } else if (cmd == "exit_fullscreen") {
        if (m_fullscreenMode) onToggleFullscreen();
    } else if (cmd == "open_doc") {
        onOpenDocument();
    } else if (cmd == "switch_whiteboard") {
        onSwitchToWhiteboard();
    } else if (cmd == "switch_webpage") {
        onOpenWebPage();
    } else if (cmd == "switch_courseware") {
        onSwitchToCourseware();
    } else if (cmd == "switch_document") {
        onSwitchToDocument();
    } else if (cmd == "show_desktop") {
        onShowDesktop();
    } else if (cmd == "sleep") {
        if (m_sleepOverlay) {
            m_sleepOverlay->showFullScreen();
        }
    } else if (cmd == "quit") {
        // 语音退出需要二次确认，现在统一走 stop_voice 逻辑
        showStatusMessage("请通过菜单或托盘退出程序", 3000);
    } else if (cmd == "stop_voice") {
        // 由 VoiceAssistant::onCommandRecognized 内部处理停止逻辑
        // MainWindow 这里只做 UI 提示（voiceStopRequested 信号会触发 UI 更新）
        showStatusMessage(QString::fromUtf8("🎙 正在关闭语音唤醒..."), 2000);
    }
}

void MainWindow::updateUndoRedoActions()
{
    if (m_undoAction) {
        m_undoAction->setEnabled(m_scene->undoStack()->canUndo());
        m_undoAction->setText(QString("撤销 %1").arg(
            m_scene->undoStack()->undoText()));
    }
    if (m_redoAction) {
        m_redoAction->setEnabled(m_scene->undoStack()->canRedo());
        m_redoAction->setText(QString("重做 %1").arg(
            m_scene->undoStack()->redoText()));
    }
}

void MainWindow::updateTitle()
{
    QString title = "白板工具 v2.0";
    if (!m_currentFilePath.isEmpty()) {
        QFileInfo fi(m_currentFilePath);
        title = fi.fileName() + " - " + title;
    }
    if (m_scene->undoStack()->isClean() == false)
        title = "* " + title;
    setWindowTitle(title);
}

// ============================================================
// 辅助方法（任务7）
// ============================================================
void MainWindow::onStyleChanged(const QString& styleName)
{
    // 风格切换——延迟应用 QSS，避免在对话框仍在调用栈上时触发全局重绘导致崩溃
    // 用 Qt::QueuedConnection + singleShot 确保对话框完全关闭后再执行
    QString styleSheet;
    if (styleName == "简约白色") {
        styleSheet = R"(
            QMainWindow, QWidget { background: #fafafa; }
            QToolBar { background: white; border: none; }
        )";
    } else if (styleName == "深色专业") {
        styleSheet = R"(
            QMainWindow, QWidget { background: #2b2b2b; color: #e0e0e0; }
            QToolBar { background: #3c3c3c; border: none; }
        )";
    }
    // 延迟到下一个事件循环再 setStyleSheet
    QTimer::singleShot(0, qApp, [styleSheet]() {
        qApp->setStyleSheet(styleSheet);
    });
}

void MainWindow::showStatusMessage(const QString& msg, int timeoutMs)
{
    if (m_statusWidget) {
        m_statusWidget->showMessage(msg, timeoutMs);
    }
}

// ============================================================
// 槽函数实现
// ============================================================
void MainWindow::onNewBoard()
{
    if (!m_scene->undoStack()->isClean()) {
        auto ret = QMessageBox::question(this, "新建白板",
            "当前白板有未保存的更改，是否保存？",
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        if (ret == QMessageBox::Save) onSaveBoard();
        else if (ret == QMessageBox::Cancel) return;
    }
    m_scene->clearAll();
    m_currentFilePath.clear();
    updateTitle();
    showStatusMessage("已创建新白板", 3000);
}

void MainWindow::onSaveBoard()
{
    if (m_currentFilePath.isEmpty()) {
        m_currentFilePath = QFileDialog::getSaveFileName(this,
            "保存白板", QString(),
            "白板文件 (*.wb);;PNG图片 (*.png)");
        if (m_currentFilePath.isEmpty()) return;
    }

    // 简化：保存为PNG（完整工程化应序列化scene数据）
    if (m_currentFilePath.endsWith(".png", Qt::CaseInsensitive)) {
        ExportManager::ExportOptions opts;
        opts.format = ExportManager::Format_PNG;
        m_exportManager->exportToFile(m_currentFilePath, opts);
    }
    m_scene->undoStack()->setClean();
    updateTitle();
    showStatusMessage("已保存：" + m_currentFilePath, 3000);
}

void MainWindow::onOpenBoard()
{
    // 支持白板文件 (.wb) 和图片文件
    QString filePath = QFileDialog::getOpenFileName(
        this, "打开白板文件",
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
        "所有支持的文件 (*.wb *.png *.jpg *.jpeg *.bmp *.pdf *.docx *.pptx);;"
        "白板文件 (*.wb);;"
        "图片文件 (*.png *.jpg *.jpeg *.bmp);;"
        "文档文件 (*.pdf *.docx *.pptx);;"
        "所有文件 (*.*)");

    if (filePath.isEmpty()) return;

    QFileInfo fi(filePath);
    QString ext = fi.suffix().toLower();

    if (ext == "wb") {
        // 白板格式：当前版本以 PNG 截图保存，直接导入为图片
        if (!m_scene->undoStack()->isClean()) {
            auto ret = QMessageBox::question(this, "打开白板",
                "当前白板有未保存的更改，是否保存？",
                QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
            if (ret == QMessageBox::Save) onSaveBoard();
            else if (ret == QMessageBox::Cancel) return;
        }
        m_scene->clearAll();
        m_currentFilePath = filePath;
        updateTitle();
        // 作为背景图片导入
        m_docImporter->importFile(filePath);
        showStatusMessage("已打开白板：" + fi.fileName(), 3000);
    } else {
        // 图片/文档：直接用 DocumentImporter 导入
        m_docImporter->importFile(filePath);
        showStatusMessage("已导入文件：" + fi.fileName(), 3000);
    }
}
void MainWindow::onExport() { m_exportManager->showExportDialog(this); }

void MainWindow::onToolPen()
{
    // 钢笔：切换到 Drawing 模式，风格设为普通钢笔
    m_scene->setActiveTool(nullptr);
    m_scene->setCurrentTool(WhiteboardScene::Tool_Drawing);
    if (m_penStyleCombo) m_penStyleCombo->setCurrentIndex(0);
    if (m_penStyleTool) PenStyleTool::applyPreset(m_penStyleTool, PenStyleTool::Style_Normal);
}

void MainWindow::onToolBrush()
{
    // 毛笔：切换到 Drawing 模式，风格设为毛笔
    m_scene->setActiveTool(nullptr);
    m_scene->setCurrentTool(WhiteboardScene::Tool_Drawing);
    if (m_penStyleCombo) m_penStyleCombo->setCurrentIndex(1);
    if (m_penStyleTool) PenStyleTool::applyPreset(m_penStyleTool, PenStyleTool::Style_Brush);
}

void MainWindow::onToolEraser()    { m_scene->setActiveTool(nullptr); m_scene->setCurrentTool(WhiteboardScene::Tool_Eraser); }
void MainWindow::onToolText()      { m_scene->setActiveTool(m_textTool); m_scene->setCurrentTool(WhiteboardScene::Tool_Text); }
void MainWindow::onToolRuler()     { m_scene->setActiveTool(m_rulerTool); m_rulerTool->activate(); m_scene->setCurrentTool(WhiteboardScene::Tool_Ruler); }
void MainWindow::onToolProtractor(){ m_scene->setActiveTool(m_protractorTool); m_protractorTool->activate(); m_scene->setCurrentTool(WhiteboardScene::Tool_Protractor); }
void MainWindow::onToolCompass()      { m_scene->setActiveTool(m_compassTool); m_compassTool->activate(); m_scene->setCurrentTool(WhiteboardScene::Tool_Compass); }
void MainWindow::onToolTriangleRuler(){ m_scene->setActiveTool(m_triangleRulerTool); m_triangleRulerTool->activate(); m_scene->setCurrentTool(WhiteboardScene::Tool_TriangleRuler); }
void MainWindow::onToolMagnifier()    { m_scene->setActiveTool(m_magnifierTool); m_magnifierTool->activate(); m_scene->setCurrentTool(WhiteboardScene::Tool_Magnifier); }
void MainWindow::onToolMask()         { m_scene->setActiveTool(m_maskTool); m_maskTool->activate(); m_scene->setCurrentTool(WhiteboardScene::Tool_Mask); }
void MainWindow::onToolShape()        { m_scene->setActiveTool(nullptr); m_scene->setCurrentTool(WhiteboardScene::Tool_Shape); }

void MainWindow::onToolShape(const QString& shapeId)
{
    // 将字符串形状 ID 转换为 ShapeType 枚举值
    static const QMap<QString, int> shapeMap = {
        {"shape_line",     0},  // Shape_Line
        {"shape_rect",     1},  // Shape_Rectangle
        {"shape_roundrect",2},  // Shape_RoundRect
        {"shape_ellipse",  3},  // Shape_Ellipse
        {"shape_triangle", 4},  // Shape_Triangle
        {"shape_rtriangle",5},  // Shape_RightTriangle
        {"shape_diamond",  6},  // Shape_Diamond
        {"shape_pentagon", 7},  // Shape_Pentagon
        {"shape_hexagon",  8},  // Shape_Hexagon
        {"shape_star",     9},  // Shape_Star5
        {"shape_arrow",   10},  // Shape_Arrow
        {"shape_darrow",  11},  // Shape_DoubleArrow
        {"shape_cloud",   12},  // Shape_Cloud
        {"shape_heart",   13},  // Shape_Heart
        {"shape_cross",   14},  // Shape_Cross
    };
    int shapeType = shapeMap.value(shapeId, 1); // 默认矩形
    m_scene->setActiveTool(nullptr);
    m_scene->setCurrentShapeType(shapeType);
    m_scene->setCurrentTool(WhiteboardScene::Tool_Shape);
    showStatusMessage(QString("形状工具: %1  (拖拽绘制)").arg(shapeId.mid(6)), 2000);
}
void MainWindow::onToolSelect()    { m_scene->setActiveTool(m_selectTool); m_selectTool->activate(); m_scene->setCurrentTool(WhiteboardScene::Tool_Select); }

void MainWindow::onPenStyleChanged(int index)
{
    if (!m_penStyleTool) return;
    // combo 中的 userData 即为 PenStyle 枚举值
    int styleVal = m_penStyleCombo->itemData(index).toInt();
    auto style = static_cast<PenStyleTool::PenStyle>(styleVal);
    PenStyleTool::applyPreset(m_penStyleTool, style);
    // 切换笔触时同时切换到绘图模式
    m_scene->setActiveTool(nullptr);
    m_scene->setCurrentTool(WhiteboardScene::Tool_Drawing);
}

void MainWindow::onUndo()     { m_scene->undoStack()->undo(); }
void MainWindow::onRedo()     { m_scene->undoStack()->redo(); }
void MainWindow::onZoomIn()   { m_view->zoomIn(); }
void MainWindow::onZoomOut()  { m_view->zoomOut(); }
void MainWindow::onZoomReset(){ m_view->resetZoom(); }
void MainWindow::onFitWindow(){ m_view->fitToWindow(); }

void MainWindow::onToggleFullscreen()
{
    m_fullscreenMode = !m_fullscreenMode;
    if (m_fullscreenMode) {
        showFullScreen();
    } else {
        showNormal();
    }
}

void MainWindow::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) {
        // 桌面模式下 ESC 不退出全屏/不显示白板，只接受事件
        if (m_desktopMode) {
            event->accept();
            return;
        }
        if (m_fullscreenMode) {
            m_fullscreenMode = false;
            showNormal();
            event->accept();
            return;
        }
        // 演示模式下 ESC 也退出演示模式
        if (m_presentationMode) {
            onTogglePresentationMode();
            event->accept();
            return;
        }
    }

    QMainWindow::keyPressEvent(event);
}


void MainWindow::onOpenWebPage()
{
    // 直接切换到网页视图（在 m_viewStack 中显示，不单独开窗）
    onSwitchToWebpage();
}

void MainWindow::onOpenDocument()
{
    // 先切换到文档视图（确保 m_docViewWidget 已创建）
    onSwitchToDocument();

    // 使用上次打开的路径作为初始目录
    QString initialDir = m_lastOpenPath.isEmpty() ? QString() : QFileInfo(m_lastOpenPath).absolutePath();

    // 打开文件对话框
    QString filePath = QFileDialog::getOpenFileName(this,
        "打开文档", initialDir,
        "文档文件 (*.pdf *.doc *.docx *.ppt *.pptx *.xls *.xlsx *.png *.jpg *.jpeg *.bmp *.gif *.mp4 *.avi *.mov *.mkv);;"
        "图片文件 (*.png *.jpg *.jpeg *.bmp *.gif);;"
        "视频文件 (*.mp4 *.avi *.mov *.mkv);;"
        "PDF文件 (*.pdf);;"
        "Word文档 (*.doc *.docx);;"
        "PPT演示文稿 (*.ppt *.pptx);;"
        "所有文件 (*.*)");

    if (filePath.isEmpty()) return;

    // 保存最后打开的路径
    m_lastOpenPath = filePath;

    // 通知文档视图添加文件到树并加载预览
    if (m_docViewWidget) {
        m_docViewWidget->openFile(filePath);
        // openFile 会 emit openInWhiteboardRequested，由 MainWindow 的 lambda 连接加载页面
    }
}

void MainWindow::onToggleLayerPanel()
{
    m_layerDock->setVisible(!m_layerDock->isVisible());
    if (m_layerDock->isVisible()) m_layerDock->raise();
}

void MainWindow::onToggleCalligraphyPanel()
{
    m_calligraphyDock->setVisible(!m_calligraphyDock->isVisible());
    if (m_calligraphyDock->isVisible()) m_calligraphyDock->raise();
}

void MainWindow::onToggleOugishiPanel()
{
    m_ougishiDock->setVisible(!m_ougishiDock->isVisible());
    if (m_ougishiDock->isVisible()) m_ougishiDock->raise();
}

void MainWindow::onToggleToolBar()
{
    if (m_toolBar->isVisible()) {
        m_toolBar->hide();
    } else {
        m_toolBar->show();
    }
}

void MainWindow::onTogglePresentationMode()
{
    m_presentationMode = !m_presentationMode;

    // 创建淡入淡出动画
    if (!m_uiFadeAnim) {
        m_uiFadeAnim = new QPropertyAnimation(this, "");
        m_uiFadeAnim->setDuration(400);
        m_uiFadeAnim->setEasingCurve(QEasingCurve::InOutCubic);
    }
    m_uiFadeAnim->stop();

    if (m_presentationMode) {
        // 隐藏工具栏
        m_toolBar->hide();

        // 隐藏Dock面板
        m_layerDock->hide();
        m_calligraphyDock->hide();
        m_ougishiDock->hide();
        if (m_colorDock) m_colorDock->hide();

        // 隐藏状态栏 - 使用OpacityEffect
        QGraphicsOpacityEffect* opacityEffect = new QGraphicsOpacityEffect(this);
        statusBar()->setGraphicsEffect(opacityEffect);
        QPropertyAnimation* hideAnim = new QPropertyAnimation(opacityEffect, "opacity", this);
        hideAnim->setDuration(300);
        hideAnim->setStartValue(1.0);
        hideAnim->setEndValue(0.0);
        hideAnim->start();
        connect(hideAnim, &QPropertyAnimation::finished, [this]() {
            statusBar()->hide();
            statusBar()->graphicsEffect()->deleteLater();
        });

        // 显示退出按钮
        m_modeToggleBtn->setVisible(true);
        m_modeToggleBtn->raise();

        showStatusMessage("演示模式已开启 - 按 ESC 或点击按钮退出", 3000);
    } else {
        // 显示工具栏
        m_toolBar->show();

        // 显示Dock面板
        m_layerDock->show();
        m_calligraphyDock->show();

        // 隐藏退出按钮
        m_modeToggleBtn->setVisible(false);

        showStatusMessage("演示模式已退出", 2000);
    }
}

void MainWindow::onToolBarVisibilityChanged(bool visible)
{
    // 当工具栏隐藏时可以考虑调整其他元素位置
    Q_UNUSED(visible);
}

void MainWindow::onMenuAction(const QString& actionId)
{
    if (actionId == "open_doc" || actionId == "open_file") {
        onOpenDocument();
    } else if (actionId == "switch_document") {
        // 只切换到文档视图，不弹打开文件框
        onSwitchToDocument();
    } else if (actionId == "new") {
        onNewBoard();
    } else if (actionId == "open") {
        onOpenBoard();
    } else if (actionId == "save") {
        onSaveBoard();
    } else if (actionId == "export") {
        onExport();
    } else if (actionId == "quit") {
        // 直接退出，不走 closeEvent 的托盘最小化逻辑
        AppConfig::instance().setWindowGeometry(geometry());
        AppConfig::instance().saveSettings();
        qApp->quit();
    } else if (actionId == "pen") {
        onToolPen();
    } else if (actionId == "brush") {
        onToolBrush();
    } else if (actionId == "highlight") {
        PenStyleTool::applyPreset(m_penStyleTool, PenStyleTool::Style_Highlight);
        m_scene->setCurrentTool(WhiteboardScene::Tool_Drawing);
        showStatusMessage("荧光笔模式", 2000);
    } else if (actionId == "eraser") {
        onToolEraser();
    } else if (actionId == "text") {
        onToolText();
    } else if (actionId == "calligraphy") {
        m_scene->setCalligraphyEnabled(!m_scene->isCalligraphyEnabled());
        showStatusMessage(
            m_scene->isCalligraphyEnabled() ? "书法模式已开启" : "书法模式已关闭", 2000);
    } else if (actionId == "ruler") {
        onToolRuler();
    } else if (actionId == "protractor") {
        onToolProtractor();
    } else if (actionId == "compass") {
        onToolCompass();
    } else if (actionId == "webpage") {
        onOpenWebPage();
    } else if (actionId == "screenshot") {
        onScreenshot();
    } else if (actionId == "recording" || actionId == "recording_direct") {
        // 直接显示录屏操作窗口
        // 如果已在录制，显示悬浮窗口；否则开始录屏
        if (m_recorder->isRecording() || m_recorder->isPaused()) {
            // 显示录屏悬浮窗口
            if (m_recordingWidget) {
                m_recordingWidget->show();
                m_recordingWidget->raise();
            }
        } else {
            // 开始新录屏
            onStartRecording();
        }
    } else if (actionId == "record_pause") {
        // 暂停/继续
        if (m_recorder->isRecording()) {
            m_recorder->pause();
        } else if (m_recorder->isPaused()) {
            m_recorder->resume();
        }
    } else if (actionId == "record_stop") {
        onStopRecording();
    } else if (actionId == "undo") {
        onUndo();
    } else if (actionId == "redo") {
        onRedo();
    } else if (actionId == "clear") {
        m_scene->clearAll();
    } else if (actionId == "zoom_in") {
        onZoomIn();
    } else if (actionId == "zoom_out") {
        onZoomOut();
    } else if (actionId == "zoom_reset") {
        onZoomReset();
    } else if (actionId == "fit_window") {
        onFitWindow();
    } else if (actionId == "fullscreen") {
        onToggleFullscreen();
    } else if (actionId == "presentation") {
        onTogglePresentationMode();
    } else if (actionId == "layer_panel") {
        onToggleLayerPanel();
    } else if (actionId == "calligraphy_panel") {
        onToggleCalligraphyPanel();
    } else if (actionId == "ougishi_panel") {
        onToggleOugishiPanel();
    } else if (actionId == "show_desktop" || actionId == "desktop") {
        onShowDesktop();
    } else if (actionId == "whiteboard") {
        // /8：切换到白板模式
        onSwitchToWhiteboard();
    } else if (actionId == "webpage") {
        // /7：切换到网页模式（最大化、无标题、tab模式）
        onSwitchToWebpage();
    } else if (actionId == "courseware") {
        onSwitchToCourseware();
    } else if (actionId == "hide_whiteboard") {
        // 隐藏白板（最小化窗口）
        showMinimized();
    } else if (actionId == "sleep") {
        // 休眠：显示全屏时钟叠加层，点击任意位置唤醒
        if (m_sleepOverlay) {
            m_sleepOverlay->enterSleep();
        }
        showStatusMessage("白板已休眠，点击屏幕任意位置唤醒", 3000);
    } else if (actionId == "settings") {
        // 显示设置对话框（每次重新创建，以便语言切换立即生效）
        if (m_settingsDialog) {
            m_settingsDialog->deleteLater();
            m_settingsDialog = nullptr;
        }
        m_settingsDialog = new SettingsDialog(this);

        // 联动：将工具栏当前笔宽和橡皮擦大小传给设置对话框
        {
            int curPenWidth = m_toolBar ? m_toolBar->penWidth() : AppConfig::instance().penWidth();
            int curEraserSize = m_toolBar ? m_toolBar->eraserSize() : AppConfig::instance().eraserSize();
            m_settingsDialog->setCurrentValues(curPenWidth, curEraserSize);
        }

        // 风格切换信号：对话框关闭后由 MainWindow 应用 QSS（不在对话框内直接调用）
        connect(m_settingsDialog, &SettingsDialog::styleChanged,
                this, &MainWindow::onStyleChanged);

        // 语言切换信号：对话框关闭后切换翻译器
        connect(m_settingsDialog, &SettingsDialog::languageChanged,
                this, [this](const QString& langCode) {
                    // 延迟到对话框关闭后再切换（避免对话框重绘期间崩溃）
                    QMetaObject::invokeMethod(this, [this, langCode]() {
                        TranslatorManager::instance().switchLanguage(langCode);
                        // Qt installTranslator 会自动向顶层窗口发 LanguageChange，
                        // 但手动广播确保所有子控件（ToolBar 等）也能收到
                        QEvent langEvent(QEvent::LanguageChange);
                        for (QWidget* w : qApp->topLevelWidgets()) {
                            QCoreApplication::sendEvent(w, &langEvent);
                        }
                        // 直接刷新工具栏按钮文字
                        if (m_toolBar) m_toolBar->retranslateUi();
                        showStatusMessage(langCode == "en"
                            ? "Language switched to English."
                            : "语言已切换为中文。", 3000);
                    }, Qt::QueuedConnection);
                });

        m_settingsDialog->exec();

        // exec 返回后，同步笔宽/橡皮擦大小到场景（已在 onApply 写入 AppConfig）
        int newPenWidth = AppConfig::instance().penWidth();
        int newEraserSize = AppConfig::instance().eraserSize();
        if (newPenWidth > 0) {
            m_scene->setPenWidth(newPenWidth);
            if (m_toolBar) m_toolBar->penWidthChanged(newPenWidth);
        }
        if (newEraserSize > 0) {
            if (m_eraserTool) m_eraserTool->setEraserSize(newEraserSize);
            if (m_toolBar) m_toolBar->setEraserSize(newEraserSize);
        }
    } else if (actionId == "about") {
        QMessageBox::about(this, "关于白板",
            "<h3>白板工具 v2.0</h3>"
            "<ul>"
            "<li>✅ 作者：老朱</li>"
            "<li>✅ 联系方式：18682265246 QQ：574226409</li>"
            "</ul>"
            "<p>开发环境：Qt5.12 + VS2017 + C++14 + Windows</p>");
    } else if (actionId.startsWith("shape_")) {
        onToolShape(actionId);
    }
}

void MainWindow::onColorChanged(const QColor& color)
{
    m_scene->setPenColor(color);
    m_brushTool->setInkColor(color);
    showStatusMessage(QString("颜色: %1").arg(color.name()), 2000);
}

void MainWindow::onPenWidthChanged(int width)
{
    m_scene->setPenWidth(width);
    m_brushTool->setBaseWidth(width);
}

void MainWindow::onScreenshot()
{
    if (m_screenshotTool) {
        showStatusMessage("请拖拽选取截图区域...", 5000);
        m_screenshotTool->startCapture();
    }
}

// 桌面绘制模式
void MainWindow::onDesktopDrawing()
{
    // 创建桌面绘制覆盖层（如尚未创建）
    if (!m_desktopDrawingOverlay) {
        m_desktopDrawingOverlay = new DesktopDrawingOverlay();
        
        // 连接信号
        connect(m_desktopDrawingOverlay, &DesktopDrawingOverlay::drawingFinished,
                this, &MainWindow::onDesktopDrawingFinished);
        connect(m_desktopDrawingOverlay, &DesktopDrawingOverlay::cancelled,
                this, &MainWindow::onDesktopDrawingCancelled);
    }

    // 非桌面模式下调用的 onDesktopDrawing 不开启持久模式（Enter 保存到白板）
    m_desktopDrawingOverlay->setDesktopPersistMode(false);
    m_desktopDrawingOverlay->setPassthroughWidgets({});  // 无穿透（主窗口已隐藏）
    
    // 设置当前画笔颜色和宽度（从 PenStyleTool 获取）
    if (m_penStyleTool) {
        m_desktopDrawingOverlay->setPenColor(m_penStyleTool->penColor());
        m_desktopDrawingOverlay->setPenWidth(m_penStyleTool->penWidth());
    }
    
    // 隐藏主窗口，显示绘制覆盖层
    hide();
    
    // 显示绘制覆盖层
    m_desktopDrawingOverlay->showFullScreen();
    m_desktopDrawingOverlay->activateWindow();
    m_desktopDrawingOverlay->raise();
    m_desktopDrawingOverlay->setFocus();
    
    showStatusMessage("桌面绘制模式：左键绘制，ESC取消，Enter保存到白板", 5000);
}

void MainWindow::onDesktopDrawingFinished(const QPixmap& pixmap)
{
    // 将绘制内容插入白板场景
    if (!pixmap.isNull() && m_scene) {
        auto* item = new QGraphicsPixmapItem(pixmap);
        item->setPos(0, 0);
        item->setFlag(QGraphicsItem::ItemIsSelectable, true);
        item->setFlag(QGraphicsItem::ItemIsMovable, true);
        m_scene->addItem(item);
        showStatusMessage("桌面绘制已保存到白板", 3000);
    }
    
    // 重新显示主窗口
    show();
    activateWindow();
}

void MainWindow::onDesktopDrawingCancelled()
{
    // 桌面模式下 ESC 取消绘制，但不退出桌面模式
    if (m_desktopMode) {
        // 桌面模式：只隐藏overlay，保持桌面绘制状态
        if (m_desktopDrawingOverlay) {
            m_desktopDrawingOverlay->hide();
        }
        // FloatingToolBar 重新置顶
        if (m_webToolBar) {
            m_webToolBar->raise();
            m_webToolBar->activateWindow();
        }
        showStatusMessage("桌面绘制已取消", 2000);
        return;
    }
    
    showStatusMessage("桌面绘制已取消", 2000);
    
    // 重新显示主窗口
    show();
    activateWindow();
}


void MainWindow::closeEvent(QCloseEvent* event)
{
    // 如果托盘存在，关闭窗口时最小化到托盘而非退出
    if (m_trayManager && m_trayManager->isAvailable()) {
        hide();
        m_trayManager->showMessage("白板工具",
            "程序已最小化到系统托盘\n双击托盘图标可恢复窗口",
            QSystemTrayIcon::Information, 2000);
        event->ignore();
        return;
    }

    if (!m_scene->undoStack()->isClean()) {
        auto ret = QMessageBox::question(this, "退出",
            "白板有未保存的更改，确认退出？",
            QMessageBox::Yes | QMessageBox::No);
        if (ret == QMessageBox::No) {
            event->ignore();
            return;
        }
    }
    
    // 使用 AppConfig 保存设置
    AppConfig::instance().setWindowGeometry(geometry());
    if (!m_lastOpenPath.isEmpty()) {
        AppConfig::instance().setLastOpenPath(m_lastOpenPath);
    }
    AppConfig::instance().saveSettings();
    Logger::instance().log(Logger::INFO, "Application closed");
    
    event->accept();
}

void MainWindow::resizeEvent(QResizeEvent* event)
{
    QMainWindow::resizeEvent(event);

    // 更新浮动元素位置
    if (m_modeToggleBtn) {
        m_modeToggleBtn->move(width() - 60, height() - 60);
    }
    if (m_colorPicker) {
        m_colorPicker->move(width() - m_colorPicker->width() - 20,
                           height() / 2 - m_colorPicker->height() / 2);
    }
    // 语音状态标签（左下角，旧版兼容）
    if (m_voiceStatusLabel && m_voiceStatusLabel->isVisible()) {
        m_voiceStatusLabel->move(16, height() - 60);
    }
    // 新版 overlay 随窗口移动
    if (m_voiceWakeOverlay && m_voiceWakeOverlay->isVisible()) {
        m_voiceWakeOverlay->reposition(this);
    }
}

void MainWindow::moveEvent(QMoveEvent* event)
{
    QMainWindow::moveEvent(event);
    if (m_voiceWakeOverlay && m_voiceWakeOverlay->isVisible()) {
        m_voiceWakeOverlay->reposition(this);
    }
}

// ============================================================
// 缩放槽
// ============================================================
void MainWindow::onZoomChanged(qreal scale)
{
    showStatusMessage(
        QString("缩放: %1%").arg(qRound(scale * 100)),
        0 /* 永久显示，直到下次更新 */);
}

// ============================================================
// 录屏槽
// ============================================================
void MainWindow::onStartRecording()
{
    // 检查 FFmpeg 是否可用；不可用时让用户手动指定路径
    if (!m_recorder->isFFmpegAvailable()) {
        int choice = QMessageBox::question(this, "未找到 FFmpeg",
            "未能在系统 PATH 及常见位置找到 FFmpeg。\n\n"
            "录屏功能依赖 FFmpeg。您可以：\n"
            "  ① 点击「指定路径」手动选择 ffmpeg.exe\n"
            "  ② 点击「取消」先安装 FFmpeg\n\n"
            "FFmpeg 下载：https://ffmpeg.org/download.html",
            "指定路径", "取消");
        if (choice != 0) return;  // 用户取消

        QString ffmpegExe = QFileDialog::getOpenFileName(this,
            "选择 ffmpeg.exe 路径",
            "C:\\",
            "FFmpeg 可执行文件 (ffmpeg.exe);;所有文件 (*.*)");
        if (ffmpegExe.isEmpty()) return;

        m_recorder->setFFmpegPath(ffmpegExe);

        // 再次验证用户选择的路径（m_recorder->isFFmpegAvailable() 会优先验证已设置的路径）
        if (!m_recorder->isFFmpegAvailable()) {
            // 如果路径仍然无效，start() 里会发出 error 信号，由 MainWindow 连接处理
        }
    }

    // 弹出格式选择对话框
    QDialog formatDialog(this);
    formatDialog.setWindowTitle("选择录屏格式");
    formatDialog.setMinimumWidth(300);

    QVBoxLayout* layout = new QVBoxLayout(&formatDialog);

    QLabel* formatLabel = new QLabel("请选择视频格式：", &formatDialog);
    layout->addWidget(formatLabel);

    QButtonGroup* formatGroup = new QButtonGroup(&formatDialog);
    QRadioButton* mp4Btn = new QRadioButton("MP4 (H.264) - 推荐，兼容性好", &formatDialog);
    QRadioButton* mkvBtn = new QRadioButton("MKV (H.264) - 支持多音轨", &formatDialog);
    QRadioButton* webmBtn = new QRadioButton("WebM (VP9) - 开源免专利费", &formatDialog);
    QRadioButton* aviBtn = new QRadioButton("AVI (Motion JPEG) - 无损但文件大", &formatDialog);

    mp4Btn->setChecked(true);
    formatGroup->addButton(mp4Btn, 0);
    formatGroup->addButton(mkvBtn, 1);
    formatGroup->addButton(webmBtn, 2);
    formatGroup->addButton(aviBtn, 3);

    layout->addWidget(mp4Btn);
    layout->addWidget(mkvBtn);
    layout->addWidget(webmBtn);
    layout->addWidget(aviBtn);

    QLabel* hintLabel = new QLabel("点击「开始录制」后，FFmpeg 将开始捕获屏幕", &formatDialog);
    hintLabel->setStyleSheet("color: #666; font-size: 11px;");
    layout->addWidget(hintLabel);

    QHBoxLayout* btnLayout = new QHBoxLayout();
    QPushButton* cancelBtn = new QPushButton("取消", &formatDialog);
    QPushButton* startBtn = new QPushButton("开始录制", &formatDialog);
    startBtn->setDefault(true);
    btnLayout->addWidget(cancelBtn);
    btnLayout->addWidget(startBtn);
    layout->addLayout(btnLayout);

    connect(cancelBtn, &QPushButton::clicked, &formatDialog, &QDialog::reject);
    connect(startBtn, &QPushButton::clicked, &formatDialog, &QDialog::accept);

    if (formatDialog.exec() != QDialog::Accepted) return;

    // 根据选择设置格式
    ScreenRecorder::VideoFormat fmt = ScreenRecorder::Format_MP4;
    QString filter;
    switch (formatGroup->checkedId()) {
    case 0: fmt = ScreenRecorder::Format_MP4; filter = "MP4 视频 (*.mp4)"; break;
    case 1: fmt = ScreenRecorder::Format_MKV; filter = "MKV 视频 (*.mkv)"; break;
    case 2: fmt = ScreenRecorder::Format_WebM; filter = "WebM 视频 (*.webm)"; break;
    case 3: fmt = ScreenRecorder::Format_AVI; filter = "AVI 视频 (*.avi)"; break;
    }
    m_recorder->setVideoFormat(fmt);

    // 弹出保存路径选择
    QString ext = ScreenRecorder::formatExtension(fmt);
    QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    QString defaultFile = QString("whiteboard_%1.%2").arg(timestamp).arg(ext);
    QString defaultPath = QDir::toNativeSeparators(
        QDir::homePath() + "/" + defaultFile);
    QString filePath = QFileDialog::getSaveFileName(this,
        "选择录屏保存路径",
        defaultPath,
        filter + ";;所有文件 (*.*)");
    if (filePath.isEmpty()) return;

    // 录制整个主窗口区域
    if (!m_view) {
        QMessageBox::critical(this, "录屏失败", "录制视图未初始化，无法开始录屏。");
        return;
    }

    // 获取录制区域 — 使用 QWidget::mapToGlobal 确保屏幕坐标正确
    QRect captureRect = m_view->geometry();
    QPoint topLeft = m_view->mapToGlobal(QPoint(0, 0));

    // 验证录制区域合法性（防止 FFmpeg gdigrab -22 错误）
    if (captureRect.width() <= 0 || captureRect.height() <= 0) {
        QMessageBox::critical(this, "录屏失败",
            QString("录制区域尺寸无效 (%1 x %2)。\n\n"
                    "可能原因：\n"
                    "  - 主窗口处于最小化状态\n"
                    "  - 录制区域尚未完成布局\n\n"
                    "请确保白板窗口正常显示后再开始录制。")
            .arg(captureRect.width()).arg(captureRect.height()));
        return;
    }
    if (topLeft.x() < -10000 || topLeft.y() < -10000) {
        QMessageBox::critical(this, "录屏失败",
            QString("录制区域坐标异常 (%1, %2)。\n\n"
                    "请确保主窗口在屏幕可见区域内。")
            .arg(topLeft.x()).arg(topLeft.y()));
        return;
    }

    captureRect.moveTo(topLeft);
    m_recorder->setCaptureRegion(captureRect);
    m_recorder->setOutputPath(QDir::toNativeSeparators(filePath));
    m_recorder->setFrameRate(25);

    // 打印录制参数用于诊断
    qDebug().noquote() << "MainWindow: recording region"
                       << captureRect << "output:" << filePath;

    if (!m_recorder->start()) {
        // start() 内部会通过 error 信号输出详细原因，这里补一条弹窗提示
        QMessageBox::critical(this, "录屏失败",
            "无法启动 FFmpeg 录屏进程。\n\n"
            "详细错误已显示在状态栏。\n"
            "请确认 FFmpeg 已正确安装，并确保捕获区域合法。");
    }
}

void MainWindow::onStopRecording()
{
    if (!m_recorder->isIdle()) {
        m_recorder->stop();
    }
}

void MainWindow::onRecordingStateChanged(int state)
{
    ScreenRecorder::State s = static_cast<ScreenRecorder::State>(state);
    // 同步工具栏录屏按钮状态
    if (m_toolBar) m_toolBar->updateRecordingState(static_cast<int>(s));

    switch (s) {
    case ScreenRecorder::Idle:
        if (m_recordStatusLabel) {
            m_recordStatusLabel->setText("● 未录制");
            m_recordStatusLabel->setStyleSheet("color: #888; font-size: 9px;");
        }
        showStatusMessage("录屏已停止", 3000);
        // 隐藏录屏悬浮窗（任务3）
        if (m_recordingWidget) m_recordingWidget->hide();
        break;
    case ScreenRecorder::Recording:
        if (m_recordStatusLabel) {
            m_recordStatusLabel->setText("● 录制中");
            m_recordStatusLabel->setStyleSheet("color: #ff4040; font-size: 9px; font-weight: bold;");
        }
        showStatusMessage("正在录屏...", 0);
        // 显示录屏悬浮窗（任务3）
        if (m_recordingWidget) {
            m_recordingWidget->setStatusText("● 录制中", "#ff4040");
            m_recordingWidget->updatePauseButton(false);  // 更新为暂停图标
            m_recordingWidget->show();
            m_recordingWidget->raise();
        }
        break;
    case ScreenRecorder::Paused:
        if (m_recordStatusLabel) {
            m_recordStatusLabel->setText("⏸ 已暂停");
            m_recordStatusLabel->setStyleSheet("color: #ffaa00; font-size: 9px;");
        }
        showStatusMessage("录屏已暂停", 0);
        // 更新悬浮窗状态
        if (m_recordingWidget) {
            m_recordingWidget->setStatusText("⏸ 已暂停", "#ffaa00");
            m_recordingWidget->updatePauseButton(true);  // 更新为恢复图标
        }
        break;
    }
}

void MainWindow::onRecordingDurationChanged(qint64 ms)
{
    int secs  = static_cast<int>(ms / 1000) % 60;
    int mins  = static_cast<int>(ms / 60000);
    QString timeStr = QString("%1:%2").arg(mins, 2, 10, QChar('0'))
                                       .arg(secs, 2, 10, QChar('0'));
    // 同步工具栏计时器
    if (m_toolBar) m_toolBar->updateRecordingTime(timeStr);

    // 更新录屏悬浮窗时间（任务3）
    if (m_recordingWidget)
        m_recordingWidget->setDuration(ms);

    if (m_recorder->isRecording() || m_recorder->isPaused()) {
        if (m_recordStatusLabel)
            m_recordStatusLabel->setText(QString("● %1").arg(timeStr));
    }
}

// ============================================================
// 显示桌面 - 隐藏白板主窗口，在右侧显示垂直 FloatingToolBar
// 再次调用时恢复白板
// ============================================================
void MainWindow::onShowDesktop()
{
    m_desktopMode = !m_desktopMode;

    if (m_desktopMode) {
        // ── 进入桌面模式 ──────────────────────────────
        // 1. 先折叠 SubPanel，再隐藏工具栏（防止子面板还在）
        if (m_toolBar) {
            m_toolBar->collapseSubPanel();
            m_toolBar->hide();
        }

        // 2. 隐藏主窗口（使整个白板界面消失）
        hide();

        // 3. 如果有桌面绘制层，显示叠加层（带操作提示卡片）
        // 任务11任务1：进入桌面模式时直接显示 overlay + 提示信息
        if (m_desktopDrawingOverlay) {
            m_desktopDrawingOverlay->setDesktopPersistMode(true);
            m_desktopDrawingOverlay->setPassthroughWidgets({m_webToolBar});
            m_desktopDrawingOverlay->showFullScreen();
            m_desktopDrawingOverlay->raise();
        }

        // 4. 确保 FloatingToolBar 以 Qt::Tool|StaysOnTop 独立窗口显示
        if (m_webToolBar) {
            m_webToolBar->setParent(nullptr);
            m_webToolBar->setWindowFlags(Qt::FramelessWindowHint | Qt::Tool | Qt::WindowStaysOnTopHint);

            // 定位到屏幕左侧垂直居中
            QScreen* scr = QApplication::primaryScreen();
            if (scr) {
                QRect sg = scr->availableGeometry();
                m_webToolBar->adjustSize();
                int tbW = m_webToolBar->width() > 0 ? m_webToolBar->width() : 80;
                int tbH = m_webToolBar->height() > 0 ? m_webToolBar->height() : 400;
                int x = sg.left() + 16;
                int y = sg.top() + (sg.height() - tbH) / 2;
                m_webToolBar->move(x, y);
            }
            m_webToolBar->collapseSubPanel();
            m_webToolBar->show();
            m_webToolBar->raise();
            m_webToolBar->activateWindow();
        }

        setCurrentMode("desktop");
        showStatusMessage("已切换到桌面模式", 3000);
    } else {
        // ── 退出桌面模式，恢复白板 ────────────────────
        // 1. 隐藏 FloatingToolBar（仅桌面模式下可见，白板模式不显示）
        if (m_webToolBar) {
            m_webToolBar->hide();
            m_webToolBar->collapseSubPanel();
        }

        // 2. 隐藏桌面绘制层
        if (m_desktopDrawingOverlay) {
            m_desktopDrawingOverlay->hide();
        }

        // 3. 显示主窗口
        show();
        raise();
        activateWindow();
        if (m_fullscreenMode) showFullScreen();
        else showMaximized();

        // 4. 恢复主工具栏（延迟 raise 确保主窗口绘制后仍置顶）
        if (m_toolBar) {
            m_toolBar->show();
            m_toolBar->raise();
            QTimer::singleShot(50, m_toolBar, [this]() {
                if (m_toolBar) m_toolBar->raise();
            });
        }

        showStatusMessage("已恢复白板", 2000);
        setCurrentMode("whiteboard");
    }
}

// ============================================================
// /7/8：功能模式切换实现
// ============================================================
void MainWindow::onSwitchToWhiteboard()
{
    // /6：切换到白板模式，隐藏网页视图，显示白板视图
    
    // 退出桌面模式
    if (m_desktopMode) {
        onShowDesktop();
    }
    
    // 保持无边框，直接全屏显示（不恢复标题栏/按钮）
    if (!isVisible()) show();
    if (m_fullscreenMode) showFullScreen();
    else showMaximized();
    raise();
    activateWindow();
    
    // 切换到白板视图
    if (m_whiteboardIndex >= 0) {
        m_viewStack->setCurrentIndex(m_whiteboardIndex);
    }
    
    // 显示主工具栏，并延迟 raise 确保白板视图绘制后仍保持置顶
    if (m_toolBar) {
        m_toolBar->show();
        m_toolBar->raise();
        // 延迟 50ms 再次 raise，防止主窗口/视图栈绘制后将其覆盖
        QTimer::singleShot(50, m_toolBar, [this]() {
            if (m_toolBar) m_toolBar->raise();
        });
    }

    // FloatingToolBar 仅桌面模式下显示，白板模式下确保隐藏
    if (m_webToolBar) {
        m_webToolBar->hide();
        m_webToolBar->collapseSubPanel();
    }
    
    setCurrentMode("whiteboard");
    showStatusMessage("已切换到白板模式", 2000);
}

void MainWindow::onSwitchToWebpage()
{
    // /6：切换到网页模式，隐藏白板视图，显示网页视图
    
    // 退出桌面模式
    if (m_desktopMode) {
        onShowDesktop();
    }
    
    // 全屏显示，让网页页面占满整个视图区
    if (!isVisible()) show();
    if (m_fullscreenMode) showFullScreen();
    else showMaximized();
    raise();
    
    // 如果还没有网页视图，创建一个（全局唯一，保留状态）
    if (!m_webPageWidget) {
        m_webPageWidget = new WebPageWidget();
        connect(m_webPageWidget, &WebPageWidget::returnToWhiteboardRequested,
                this, &MainWindow::onSwitchToWhiteboard);
        // 连接网页截图信号，使用统一的截图预览窗口
        connect(m_webPageWidget, &WebPageWidget::webpageScreenshotRequested,
                this, [this](const QPixmap& pixmap) {
            if (m_screenshotTool) {
                m_screenshotTool->showWebpagePreview(pixmap);
            }
        });
        m_webpageIndex = m_viewStack->addWidget(m_webPageWidget);
    }
    
    // 切换到网页视图
    if (m_webpageIndex >= 0) {
        m_viewStack->setCurrentIndex(m_webpageIndex);
    }
    
    // 隐藏FloatingToolBar（网页模式下不需要，防止遮挡网页内容）
    if (m_webToolBar) {
        m_webToolBar->hide();
        m_webToolBar->collapseSubPanel();
    }

    // 隐藏主工具栏（避免干扰网页视图）
    if (m_toolBar) {
        m_toolBar->hide();
    }

    // ★ 隐藏所有Dock面板，让网页视图占满整个区域
    if (m_layerDock)      m_layerDock->hide();
    if (m_calligraphyDock) m_calligraphyDock->hide();
    if (m_ougishiDock)    m_ougishiDock->hide();
    if (m_colorDock)       m_colorDock->hide();

    setCurrentMode("webpage");
    showStatusMessage("已切换到网页模式", 2000);
}

void MainWindow::onSwitchToDocument()
{
    // 切换到文档模式，使用独立的 DocumentViewWidget 显示
    // 退出桌面模式
    if (m_desktopMode) {
        onShowDesktop();
    }
    
    // 保持无边框全屏（不恢复标题栏）
    if (!isVisible()) show();
    if (m_fullscreenMode) showFullScreen();
    else showMaximized();
    raise();
    
    // 如果还没有文档视图，创建一个（全局唯一，保留状态）
    if (!m_docViewWidget) {
        m_docViewWidget = new DocumentViewWidget();
        connect(m_docViewWidget, &DocumentViewWidget::returnToWhiteboardRequested,
                this, &MainWindow::onSwitchToWhiteboard);

        // 文档视图请求"在白板打开"：加载文件页面然后插入白板并切换
        connect(m_docViewWidget, &DocumentViewWidget::openInWhiteboardRequested,
                this, [this](const QString& filePath) {
            if (!m_docImporter) return;
            QList<QPixmap> pages = m_docImporter->getDocumentPages(filePath);
            if (!pages.isEmpty()) {
                // 先把页面加载到预览
                m_docViewWidget->loadPages(pages);
            }
        });

        // 文档视图请求将指定页面插入白板
        connect(m_docViewWidget, &DocumentViewWidget::insertPageToWhiteboardRequested,
                this, [this](const QPixmap& page) {
            if (!m_scene || page.isNull()) return;

            auto* item = new QGraphicsPixmapItem(page);
            qreal cx = m_scene->width()  / 2.0;
            qreal cy = m_scene->height() / 2.0;
            item->setPos(cx - page.width() / 2.0, cy - page.height() / 2.0);
            item->setFlag(QGraphicsItem::ItemIsSelectable, true);
            item->setFlag(QGraphicsItem::ItemIsMovable, true);
            m_scene->addItem(item);

            // 插入后切换回白板
            onSwitchToWhiteboard();
            showStatusMessage("文档页面已插入白板", 2000);
        });

        // 文档视图截图请求（任务9 Round2 任务4：与 FloatingToolBar 截图行为一致）
        connect(m_docViewWidget, &DocumentViewWidget::screenshotRequested,
                this, &MainWindow::onScreenshot, Qt::UniqueConnection);

        m_docViewIndex = m_viewStack->addWidget(m_docViewWidget);
    }
    
    // 切换到文档视图
    if (m_docViewIndex >= 0) {
        m_viewStack->setCurrentIndex(m_docViewIndex);
    }
    
    // 隐藏主工具栏（文档视图有自己独立的工具栏）
    if (m_toolBar) {
        m_toolBar->hide();
    }
    
    // 隐藏网页标注工具栏，并收起其展开的子菜单
    if (m_webToolBar) {
        m_webToolBar->hide();
        m_webToolBar->collapseSubPanel();
    }
    
    setCurrentMode("document");
    showStatusMessage("已切换到文档模式", 2000);
}

// ============================================================
// 课件模式切换
// ============================================================
void MainWindow::onSwitchToCourseware()
{
    // 退出桌面模式
    if (m_currentMode == "desktop") {
        if (m_desktopDrawingOverlay) {
            m_desktopDrawingOverlay->hide();
        }
    }

    // 切换视图栈
    if (m_viewStack) {
        m_viewStack->show();
        raise();
    }

    // 如果还没有课件视图，创建它（全局唯一，保留状态）
    if (!m_coursewareWidget) {
        m_coursewareWidget = new CoursewareWidget();
        connect(m_coursewareWidget, &CoursewareWidget::returnToWhiteboardRequested,
                this, &MainWindow::onSwitchToWhiteboard);
        connect(m_coursewareWidget, &CoursewareWidget::insertToWhiteboardRequested,
                this, [this](const QPixmap& pixmap) {
            // 截图插入白板
            onSwitchToWhiteboard();
            // 将图片添加到白板场景
            if (m_scene) {
                QGraphicsPixmapItem* item = m_scene->addPixmap(pixmap);
                item->setZValue(1000);
                // 居中放置
                if (m_view) {
                    QRectF vr = m_view->viewport()->rect();
                    QPointF sceneCenter = m_view->mapToScene(vr.center().toPoint());
                    item->setPos(sceneCenter - QPointF(pixmap.width()/2.0, pixmap.height()/2.0));
                }
            }
        });
        m_coursewareIndex = m_viewStack->addWidget(m_coursewareWidget);
    }

    // 切换到课件视图
    if (m_coursewareIndex >= 0) {
        m_viewStack->setCurrentIndex(m_coursewareIndex);
    }

    // 隐藏主工具栏（课件视图有自己独立的工具栏）
    if (m_toolBar) {
        m_toolBar->hide();
    }
    if (m_webToolBar) {
        m_webToolBar->hide();
    }

    setCurrentMode("courseware");
    showStatusMessage("已切换到课件中心", 2000);
}

void MainWindow::setCurrentMode(const QString& mode)
{
    m_currentMode = mode;
    
    // ── 工具栏模式按钮：当前模式显示蓝色高亮（checked），其余正常 ──
    // 规则：所有按钮保持 enabled（可随时切换），当前模式用蓝色背景区分
    if (m_toolBar) {
        // 全部取消高亮
        const QStringList modeIds = {"whiteboard", "webpage", "show_desktop", "open_file", "courseware"};
        for (const QString& id : modeIds) {
            FlatButton* btn = qobject_cast<FlatButton*>(m_toolBar->getToolButton(id));
            if (btn) {
                btn->setEnabled(true);       // 所有按钮保持可点击
                btn->setChecked(false);      // 先全部取消选中
            }
        }

        // 当前模式按钮高亮（蓝色），而非灰化
        QString curId;
        if      (mode == "whiteboard") curId = "whiteboard";
        else if (mode == "webpage")    curId = "webpage";
        else if (mode == "desktop")    curId = "show_desktop";
        else if (mode == "document")   curId = "open_file";
        else if (mode == "courseware") curId = "courseware";

        if (!curId.isEmpty()) {
            FlatButton* curBtn = qobject_cast<FlatButton*>(m_toolBar->getToolButton(curId));
            if (curBtn) {
                curBtn->setChecked(true);   // 蓝色高亮：当前已选中的模式
            }
        }

        // 桌面模式下额外确保主工具栏被隐藏
        if (mode == "desktop" && m_toolBar) {
            m_toolBar->hide();
        }
    }
    
    // FloatingToolBar 白板按钮始终保持未选中
    if (m_webToolBar) {
        m_webToolBar->setWhiteboardButtonChecked(false);
    }
}

// ============================================================
// nativeEvent - Win+D 显示桌面时，由 changeEvent 自动处理工具栏隐藏/恢复
// 不再拦截 Win+D 热键，让 Windows 自然处理显示桌面行为
// ============================================================
bool MainWindow::nativeEvent(const QByteArray& eventType, void* message, long* result)
{
    Q_UNUSED(eventType); Q_UNUSED(message); Q_UNUSED(result);
    return QMainWindow::nativeEvent(eventType, message, result);
}

void MainWindow::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) {
        // 翻译器切换后，更新窗口标题和工具栏
        setWindowTitle(tr("白板工具"));
        // 刷新工具栏按钮文字（FlatButton 硬编码，需手动 retranslate）
        if (m_toolBar) m_toolBar->retranslateUi();
    }
    // 任务2：Win+D 时窗口最小化，同步隐藏所有工具栏/悬浮窗/桌面绘制覆盖层
    if (event->type() == QEvent::WindowStateChange) {
        if (isMinimized()) {
            // 窗口最小化 → 隐藏所有悬浮 UI
            if (m_toolBar)       m_toolBar->hide();
            if (m_webToolBar)    m_webToolBar->hide();
            if (m_topDock)       m_topDock->hide();
            if (m_recordingWidget) m_recordingWidget->hide();
            if (m_voiceWakeOverlay) m_voiceWakeOverlay->setStateHidden();
            // 桌面绘制覆盖层也隐藏
            if (m_desktopDrawingOverlay) m_desktopDrawingOverlay->hide();
        } else {
            // 窗口恢复 → 根据当前模式恢复对应工具栏
            if (m_currentMode == "whiteboard") {
                if (m_toolBar) {
                    m_toolBar->show();
                    // 延迟 raise，确保视图绘制完成后 ToolBar 仍置顶
                    QTimer::singleShot(50, m_toolBar, [this]() {
                        if (m_toolBar) m_toolBar->raise();
                    });
                }
                if (m_topDock) m_topDock->show();
            } else if (m_currentMode == "desktop") {
                // 桌面模式恢复时显示 FloatingToolBar
                if (m_webToolBar) {
                    m_webToolBar->show();
                    QTimer::singleShot(50, m_webToolBar, [this]() {
                        if (m_webToolBar) { m_webToolBar->raise(); m_webToolBar->activateWindow(); }
                    });
                }
                if (m_topDock) m_topDock->show();
            } else if (m_currentMode == "webpage") {
                if (m_webToolBar) m_webToolBar->show();
                if (m_topDock)    m_topDock->show();
            } else if (m_currentMode == "document") {
                if (m_toolBar) m_toolBar->show();
            } else if (m_currentMode == "courseware") {
                // 课件模式有自己独立的工具栏
            }
            // 恢复录屏悬浮窗（如果正在录制）
            if (m_recorder && (m_recorder->isRecording() || m_recorder->isPaused())) {
                if (m_recordingWidget) {
                    m_recordingWidget->show();
                    m_recordingWidget->raise();
                }
            }
        }
    }
    QMainWindow::changeEvent(event);
}





