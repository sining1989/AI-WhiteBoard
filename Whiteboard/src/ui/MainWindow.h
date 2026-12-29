#pragma once
#include <QMainWindow>
#include <QDockWidget>
#include <QTabWidget>
#include <QToolButton>
#include <QPropertyAnimation>
#include <QSystemTrayIcon>
#include <QAbstractNativeEventFilter>

class WhiteboardScene;
class WhiteboardView;
class LayerPanel;
class ToolBar;
class ColorPicker;
class CalligraphyPanel;
class OugishiPanel;
class ExportManager;
class WebPageWidget;
class ShapeLibrary;
class EraserTool;
class RulerTool;
class ProtractorTool;
class CompassTool;
class TriangleRulerTool;
class MagnifierTool;
class MaskTool;
class SelectTool;
class TextTool;
class BrushTool;
class PenStyleTool;
class ScreenRecorder;
class ScreenshotTool;
class FloatingToolBar;
class DocumentViewWidget;
class CoursewareWidget;
class TopDockWidget;
class DocumentImporter;
class SleepOverlay;
class RecordingFloatingWidget;
class SettingsDialog;

class QComboBox;
class QLabel;
class QStackedWidget;
class DesktopDrawingOverlay;
class SystemTrayManager;
class VoiceAssistant;
class VoiceWakeOverlay;

// ============================================================
// 主窗口
// 整合所有功能模块，提供统一的白板操作界面
// ============================================================
class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr, Qt::WindowFlags flags = 0);
    ~MainWindow();

protected:
    void closeEvent(QCloseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void moveEvent(QMoveEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool nativeEvent(const QByteArray& eventType, void* message, long* result) override;
    void changeEvent(QEvent* event) override;  // 响应语言切换（QEvent::LanguageChange）

private slots:
    // 文件操作
    void onNewBoard();
    void onSaveBoard();
    void onOpenBoard();
    void onStyleChanged(const QString& styleName);  // 风格切换
    void onExport();

    // 工具切换
    void onToolPen();
    void onToolBrush();
    void onToolEraser();
    void onToolText();
    void onToolRuler();
    void onToolProtractor();
    void onToolCompass();
    void onToolTriangleRuler();
    void onToolMagnifier();
    void onToolMask();
    void onToolShape();
    void onToolShape(const QString& shapeId);  // 带形状类型的重载
    void onToolSelect();

    // 笔触风格切换（下拉框选择）
    void onPenStyleChanged(int index);

    // 撤销/重做
    void onUndo();
    void onRedo();

    // 视图
    void onZoomIn();
    void onZoomOut();
    void onZoomReset();
    void onFitWindow();
    void onZoomChanged(qreal scale);

    // 录屏
    void onStartRecording();
    void onStopRecording();
    void onRecordingStateChanged(int state);
    void onRecordingDurationChanged(qint64 ms);

    // 截图
    void onScreenshot();

    // 桌面绘制
    void onDesktopDrawing();
    void onDesktopDrawingFinished(const QPixmap& pixmap);
    void onDesktopDrawingCancelled();

    // 功能模块
    void onOpenWebPage();
    void onOpenDocument();
    void onToggleLayerPanel();
    void onToggleCalligraphyPanel();
    void onToggleOugishiPanel();   // 毛笔书法面板
    void onToggleToolBar();           // 切换工具栏显示
    void onTogglePresentationMode();   // 演示模式（隐藏所有UI）
    void onToggleFullscreen();          // 全屏切换
    void onToolBarVisibilityChanged(bool visible);
    void onMenuAction(const QString& actionId);  // 白板菜单动作
    void onShowDesktop();               // 显示桌面（隐藏白板+显示垂直FloatingToolBar）
    
    // 颜色/笔宽
    void onColorChanged(const QColor& color);
    void onPenWidthChanged(int width);

private:
    // /7/8：功能模式切换（白板/网页/文档/桌面/课件互斥）
    void onSwitchToWhiteboard();        // 切换到白板模式
    void onSwitchToWebpage();           // 切换到网页模式
    void onSwitchToDocument();          // 切换到文档模式
    void onSwitchToCourseware();        // 切换到课件模式
    void setCurrentMode(const QString& mode);  // 设置当前模式并更新UI灰化状态

    void setupUI();
    void setupToolBar();
    void setupDockPanels();
    void setupStatusBar();
    void setupConnections();
    void updateUndoRedoActions();
    void updateTitle();

    // 核心组件
    WhiteboardScene*    m_scene;
    WhiteboardView*     m_view;
    ExportManager*      m_exportManager;
    ShapeLibrary*       m_shapeLibrary;

    // /6：视图管理（QStackedWidget 管理白板/网页/文档/桌面/课件视图）
    QStackedWidget*     m_viewStack;
    WebPageWidget*      m_webPageWidget;    // 网页标注组件
    DocumentViewWidget* m_docViewWidget;   // 文档查看组件
    CoursewareWidget*   m_coursewareWidget; // 课件组件
    int                 m_whiteboardIndex;  // 白板视图索引
    int                 m_webpageIndex;     // 网页视图索引
    int                 m_docViewIndex;     // 文档视图索引
    int                 m_coursewareIndex;  // 课件视图索引

    // 工具
    EraserTool*         m_eraserTool;
    RulerTool*          m_rulerTool;
    ProtractorTool*     m_protractorTool;
    CompassTool*        m_compassTool;
    TriangleRulerTool*  m_triangleRulerTool;
    MagnifierTool*      m_magnifierTool;
    MaskTool*           m_maskTool;
    SelectTool*         m_selectTool;
    TextTool*           m_textTool;
    BrushTool*          m_brushTool;    // 保留旧接口（兼容）
    PenStyleTool*       m_penStyleTool; // 统一画笔工具

    // 面板
    LayerPanel*         m_layerPanel;
    ColorPicker*        m_colorPicker;
    CalligraphyPanel*   m_calligraphyPanel;
    OugishiPanel*       m_ougishiPanel;    // 毛笔书法面板
    ToolBar*            m_toolBar;

    // 笔触风格选择器（嵌入工具栏下方）
    QComboBox*          m_penStyleCombo;

    // 录屏
    ScreenRecorder*     m_recorder;
    QAction*            m_recordAction;
    QLabel*             m_recordStatusLabel;

    // 截图工具
    ScreenshotTool*     m_screenshotTool;

    // 桌面绘制覆盖层
    DesktopDrawingOverlay* m_desktopDrawingOverlay;

    // 文档导入
    DocumentImporter*   m_docImporter;

    // Dock组件
    QDockWidget*        m_layerDock;
    QDockWidget*        m_calligraphyDock;
    QDockWidget*        m_ougishiDock;     // 毛笔书法面板 Dock
    QDockWidget*        m_colorDock;

    // 演示模式
    bool                m_presentationMode;
    QToolButton*        m_modeToggleBtn;      // 演示模式切换按钮
    QPropertyAnimation* m_uiFadeAnim;        // UI淡出动画

    // 全屏模式
    bool                m_fullscreenMode;

    // 桌面模式（隐藏白板主窗口，只显示FloatingToolBar）
    bool                m_desktopMode;

    // 功能模式互斥状态（whiteboard/webpage/document/desktop）
    QString             m_currentMode;

    // 撤销重做动作
    QAction*            m_undoAction        = nullptr;
    QAction*            m_redoAction        = nullptr;

    // 悬浮工具栏（网页标注等）
    FloatingToolBar*    m_webToolBar;

    // 顶部悬浮工具栏（缩放、背景、录屏）
    TopDockWidget*      m_topDock;

    // 休眠叠加层
    SleepOverlay*       m_sleepOverlay;

    // 录屏悬浮控制窗（任务3）
    RecordingFloatingWidget* m_recordingWidget;

    // 设置对话框
    SettingsDialog* m_settingsDialog;

    // 状态消息悬浮窗口（任务7）
    class StatusFloatingWidget* m_statusWidget;

    // 辅助方法（任务7）
    void showStatusMessage(const QString& msg, int timeoutMs = 3000);

    // 系统托盘
    SystemTrayManager*  m_trayManager = nullptr;
    void setupSystemTray();

    // 语音助手
    VoiceAssistant*     m_voiceAssistant = nullptr;
    QLabel*             m_voiceStatusLabel = nullptr;  // 语音状态指示气泡（保留兼容）
    VoiceWakeOverlay*   m_voiceWakeOverlay = nullptr;  // 新：波纹动画 Overlay
    void setupVoiceAssistant();
    void onVoiceCommand(const QString& cmd);
    void showVoiceStatus(const QString& msg);

    QString             m_currentFilePath;
    
    // 记住最后打开的路径
    QString             m_lastOpenPath;
};
