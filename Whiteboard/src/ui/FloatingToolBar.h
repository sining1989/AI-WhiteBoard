#pragma once
#include <QWidget>
#include <QPropertyAnimation>
#include <QParallelAnimationGroup>
#include <QMouseEvent>
#include <QMenu>
#include <QToolButton>
#include <QPointer>

// ============================================================
// FloatingToolBar - 悬浮工具栏（可拖拽、带滑入/滑出动画）
// 拖拽到屏幕四角时自动折叠为图标按钮，点击图标重新展开
// ============================================================
class FloatingToolBar : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(float opacity READ opacity WRITE setOpacity)

public:
    enum class Anchor {
        Left,   // 固定在左侧
        Right,  // 固定在右侧
        Top,    // 固定在顶部
        Bottom  // 固定在底部
    };

    explicit FloatingToolBar(QWidget* parent = nullptr);
    ~FloatingToolBar();

    // 动画控制
    void showWithAnimation(int duration = 300);
    void hideWithAnimation(int duration = 300);
    void toggleWithAnimation(int duration = 300);

    // 锚点设置
    void setAnchor(Anchor anchor);
    Anchor anchor() const { return m_anchor; }

    // 停靠位置
    void setDockMargin(int margin);

    // 工具栏内容
    void setContentWidget(QWidget* widget);

    float opacity() const { return m_opacity; }
    void setOpacity(float opacity);

    // 折叠/展开控制
    bool isCollapsed() const { return m_collapsed; }
    void collapse(int duration = 250);   // 折叠为图标
    void expand(int duration = 250);     // 展开为完整工具栏

signals:
    void visibilityChanged(bool visible);
    void animationFinished();
    void toolSelected(const QString& toolName);  // 工具选中信号
    void showWhiteboardRequested();              // 请求显示白板
    void screenshotRequested();                  // 截图请求
    void openFileRequested();                    // 打开文件请求
    void eraserSizeChanged(int size);           // 橡皮擦大小变更
    void whiteboardButtonClicked();              // 白板按钮点击

public slots:
    void collapseSubPanel();                     // 收起子面板
    void addToolButton(const QString& toolId, const QString& icon, const QString& tooltip);
    void setEraserSize(int size);
    void setWhiteboardButtonChecked(bool checked);

private slots:
    void onEraserSizeSelected(const QString& toolId);
    void onCollapseButtonClicked();

private:
    void setupCategoryButtons();
    QToolButton* makeCategoryBtn(const QString& icon, const QString& tooltip);
    bool isNearCorner(const QPoint& globalPos, int threshold = 120) const;
    void snapToNearestCorner();

protected:
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    bool eventFilter(QObject* obj, QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    void updatePosition();
    void startAnimation(bool show, int duration);
    void updateDragHandleCursor(const QPoint& pos);

    Anchor m_anchor;
    int m_dockMargin;
    float m_opacity;

    QWidget* m_contentWidget;
    QPropertyAnimation* m_slideAnim;
    QPropertyAnimation* m_fadeAnim;
    QParallelAnimationGroup* m_animGroup;

    // 折叠/展开动画
    QPropertyAnimation* m_collapseAnim;
    QPropertyAnimation* m_collapseOpacityAnim;
    QParallelAnimationGroup* m_collapseAnimGroup;

    // 折叠状态
    bool m_collapsed = false;
    QSize m_expandedSize;
    QPoint m_posBeforeCollapse;
    QToolButton* m_collapseIconBtn = nullptr;

    // 隐藏/显示时的目标位置
    QPoint m_showPosition;
    QPoint m_hidePosition;
    float m_showOpacity;
    float m_hideOpacity;

    // 拖拽相关
    QPoint m_dragStartPos;
    QPoint m_windowStartPos;
    bool m_isDragging;
    QWidget* m_dragHandle;

    // 工具按钮容器
    QWidget* m_toolsContainer;

    // 当前展开的子面板指针（任务7）
    QPointer<QWidget> m_expandedSubPanel;

    // 橡皮擦大小（3档，与文档视图标注橡皮擦一致）
    int m_eraserSize = 40;
    static const int kEraserSteps[3];
};
