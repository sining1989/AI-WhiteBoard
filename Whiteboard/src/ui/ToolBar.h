#pragma once
#include <QWidget>
#include <QPropertyAnimation>
#include <QParallelAnimationGroup>
#include <QMouseEvent>
#include <QColor>
#include <functional>
#include <QMap>

// ============================================================
// ToolCategory - 工具分类枚举
// ============================================================
enum class ToolCategory {
    Drawing,     // 绘图工具：画笔、毛笔、橡皮擦
    Shapes,      // 形状工具：直线、矩形、椭圆等
    Tools,       // 测量工具：直尺、量角器、圆规
    Text,        // 文本工具
    Selection,
    Action
};

// ============================================================
// FlatButton - 统一风格的扁平按钮（现代简洁设计）
// ============================================================
class FlatButton : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal pressScale READ pressScale WRITE setPressScale)

public:
    using ClickHandler = std::function<void()>;

    FlatButton(const QString& toolName, const QString& icon,
               const QString& tooltip, QWidget* parent = nullptr, bool initialChecked = false);
    ~FlatButton() = default;

    void setClickHandler(ClickHandler h) { m_clickHandler = h; }
    QString toolName() const { return m_toolName; }
    void setChecked(bool c);
    bool isChecked() const { return m_checked; }

    // 设置按钮是否可用（不可用时灰化）
    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }

    // 设置按钮文本
    void setLabel(const QString& label);

    qreal pressScale() const { return m_pressScale; }
    void setPressScale(qreal s) { m_pressScale = s; update(); }

signals:
    void clicked();

protected:
    void enterEvent(QEvent* e) override;
    void leaveEvent(QEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void paintEvent(QPaintEvent* e) override;

private:
    QString       m_toolName;
    QString       m_icon;
    QString       m_tooltip;
    QString       m_label;
    bool          m_checked  = false;
    bool          m_hovered  = false;
    bool          m_pressed  = false;
    bool          m_enabled  = true;
    qreal         m_pressScale = 1.0;
    QPropertyAnimation* m_pressAnim = nullptr;
    ClickHandler  m_clickHandler;
};

// ============================================================
// SubToolPanel - 向上弹出的子工具面板（现代简洁风格）
// ============================================================
class SubToolPanel : public QWidget
{
    Q_OBJECT
public:
    explicit SubToolPanel(QWidget* parent = nullptr);

    void setTools(const QList<QPair<QString,QString>>& tools);  // {toolName, icon}
    void setHorizontalLayout(bool horizontal);  // 设置水平布局
    void popup(const QPoint& anchorGlobalBottomCenter);
    void dismiss();

    QString currentTool() const { return m_currentTool; }

signals:
    void toolSelected(const QString& toolName);

protected:
    void paintEvent(QPaintEvent* e) override;
    bool eventFilter(QObject* obj, QEvent* e) override;

private:
    void buildButtons();
    void buildHorizontalButtons();  // 水平布局按钮构建
    void buildVerticalButtons();    // 垂直布局按钮构建

    QList<QPair<QString,QString>> m_tools;
    QString m_currentTool;
    bool m_horizontalLayout = false;  // 水平布局标志

    QPropertyAnimation* m_slideAnim  = nullptr;
    QPropertyAnimation* m_fadeAnim   = nullptr;
    QParallelAnimationGroup* m_group = nullptr;
};

// ============================================================
// ToolBar - 水平底部工具栏（可拖拽，参考图风格）
// ============================================================
class ToolBar : public QWidget
{
    Q_OBJECT
public:
    explicit ToolBar(QWidget* parent = nullptr);
    ~ToolBar();

    QString currentTool() const { return m_currentTool; }
    void setToolHighlight(const QString& tool);
    QWidget* getToolButton(const QString& tool);

    // 定位到屏幕底部中央
    void positionAtScreenBottom();

    // 设置当前颜色（由 MainWindow 调用以同步 ColorPicker）
    void setCurrentColor(const QColor& color);

    // 设置橡皮擦大小
    void setEraserSize(int size);
    int eraserSize() const { return m_eraserSize; }

    // 获取当前笔宽
    int penWidth() const { return m_penWidth; }

    // 设置模式按钮选中状态（白板/网页/文档/桌面互斥）
    void setModeButtonChecked(const QString& id, bool checked);

    // 折叠/隐藏弹出子面板
    void collapseSubPanel();

signals:
    void toolSelected(const QString& toolName);
    void menuAction(const QString& actionId);  // 白板菜单动作
    void visibilityChanged(bool visible);
    void zoomInRequested();          // 放大请求
    void zoomOutRequested();          // 缩小请求
    void zoomResetRequested();        // 重置缩放请求
    void backgroundStyleChanged(int styleIndex);  // 背景样式变化
    void colorChanged(const QColor& color);       // 画笔颜色变化
    void penWidthChanged(int width);               // 笔宽变化
    void eraserSizeChanged(int size);             // 橡皮擦大小变化

public slots:
    // 录屏状态更新（由 MainWindow 调用，用于更新菜单项文字等）
    void updateRecordingState(int state);   // 0=Idle 1=Recording 2=Paused
    void updateRecordingTime(const QString& timeStr);  // "01:23"

    // 语言切换后重新翻译按钮标签
    void retranslateUi();

    // 拖拽

private slots:
    void onMainButtonClicked(const QString& toolOrCategory);
    void onSubToolSelected(const QString& toolName);

private:
    void setupLayout();
    FlatButton* addMainButton(const QString& id, const QString& icon,
                              const QString& label, bool isTool = true);

    // 拖拽
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    bool eventFilter(QObject* obj, QEvent* e) override;
    void changeEvent(QEvent* e) override;  // 响应 QEvent::LanguageChange

    QString        m_currentTool;
    ToolCategory   m_openCategory = ToolCategory::Drawing;
    bool           m_subPanelOpen = false;

    // 主按钮映射
    QMap<QString, FlatButton*>  m_mainButtons;   // id -> button
    QMap<QString, QWidget*>     m_toolButtons;   // toolName -> button (for highlight)

    SubToolPanel*  m_subPanel  = nullptr;
    SubToolPanel*  m_eraserPanel = nullptr;       // 橡皮擦大小弹出面板
    SubToolPanel*  m_subPenWidthPanel = nullptr;  // 笔宽弹出面板
    QString        m_activeCategoryId;            // 当前展开的分类 id

    // 当前绘图属性（供颜色按钮/粗细控件使用）
    QColor         m_currentColor = Qt::black;
    int            m_penWidth = 3;
    int            m_eraserSize = 40;  // 默认中档(40px)，与文档视图一致

    // 子控件指针（setupLayout 中创建，供 setCurrentColor 等方法更新）
    class FlatButton* m_colorBtn = nullptr;      // 颜色按钮（任务3：改为 FlatButton）
    class SubToolPanel* m_colorPanel = nullptr;  // 颜色选择弹出面板（任务3）
    class QSpinBox* m_widthSpin = nullptr;       // 保留（setEraserSize等接口需要）
    class QSpinBox* m_eraserSizeSpin = nullptr;  // 保留（setEraserSize等接口需要）

    // 笔宽梯度按钮（5档）
    static const int kPenWidthSteps[5];       // 在 .cpp 中定义: {1,3,6,12,20}
    class QToolButton* m_penWidthBtns[5]     = {nullptr};
    int m_penWidthStepIdx = 1;               // 默认第2档(3px)

    // 橡皮擦梯度按钮（3档，与文档视图标注橡皮擦一致）
    static const int kEraserSteps[3];        // 在 .cpp 中定义: {20,40,60}
    class QToolButton* m_eraserBtns[3]      = {nullptr};
    int m_eraserStepIdx = 1;                 // 默认第2档(40px)

    // 拖拽
    QPoint  m_dragStart;
    QPoint  m_winStart;
    bool    m_dragging = false;
};
