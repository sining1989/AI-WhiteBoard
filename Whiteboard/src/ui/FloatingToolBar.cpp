#include "FloatingToolBar.h"
#include <QGraphicsOpacityEffect>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QParallelAnimationGroup>
#include <QSequentialAnimationGroup>
#include <QTransform>
#include <QMouseEvent>
#include <QDebug>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>
#include <QFrame>
#include <QMenu>
#include <QFileDialog>
#include <QStandardPaths>
#include <QProcess>
#include <QMessageBox>
#include <QPointer>
#include <QScreen>
#include <QGuiApplication>
#include <QTimer>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <functional>
#include <memory>

// 橡皮擦梯度定义
const int FloatingToolBar::kEraserSteps[3] = {20, 40, 60};  // 与文档视图标注橡皮擦一致

// ============================================================
// FloatingToolBar 实现
// ============================================================
FloatingToolBar::FloatingToolBar(QWidget* parent)
    : QWidget(parent)
    , m_anchor(Anchor::Left)
    , m_dockMargin(20)
    , m_opacity(1.0f)
    , m_contentWidget(nullptr)
    , m_slideAnim(nullptr)
    , m_fadeAnim(nullptr)
    , m_animGroup(nullptr)
    , m_collapseAnim(nullptr)
    , m_collapseOpacityAnim(nullptr)
    , m_collapseAnimGroup(nullptr)
    , m_isDragging(false)
    , m_dragHandle(nullptr)
    , m_toolsContainer(nullptr)
    , m_expandedSubPanel(nullptr)
{
    // 悬浮窗口标志：始终在最前、可拖拽
    setWindowFlags(Qt::FramelessWindowHint | Qt::Tool | Qt::WindowStaysOnTopHint);
    setAttribute(Qt::WA_TranslucentBackground, false);

    // 半透明风格背景（任务8：统一半透明风格）
    setStyleSheet(R"(
        QWidget {
            background: rgba(255, 255, 255, 240);
            border-radius: 12px;
            border: 1px solid rgba(200, 200, 220, 150);
        }
        QToolButton {
            background: transparent;
            border: none;
            border-radius: 6px;
            padding: 6px;
            min-width: 32px;
            min-height: 32px;
        }
        QToolButton:hover {
            background: rgba(66, 133, 244, 0.1);
        }
        QToolButton:pressed {
            background: rgba(66, 133, 244, 0.2);
        }
        QToolButton:checked {
            background: rgba(66, 133, 244, 0.15);
        }
    )");

    // 删除顶部拖拽手柄，改为直接拖拽整个窗口移动
    m_dragHandle = nullptr;  // 禁用拖拽手柄

    // 工具按钮容器
    m_toolsContainer = new QWidget(this);
    m_toolsContainer->setStyleSheet("background: transparent;");

    // 垂直布局
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(4, 4, 4, 4);
    mainLayout->setSpacing(4);
    mainLayout->addWidget(m_dragHandle);
    mainLayout->addWidget(m_toolsContainer);
    setLayout(mainLayout);

    // 初始化动画
    m_slideAnim = new QPropertyAnimation(this, "pos", this);
    m_fadeAnim = new QPropertyAnimation(this, "windowOpacity", this);

    m_animGroup = new QParallelAnimationGroup(this);
    m_animGroup->addAnimation(m_slideAnim);
    m_animGroup->addAnimation(m_fadeAnim);

    connect(m_animGroup, &QParallelAnimationGroup::finished,
            this, &FloatingToolBar::animationFinished);

    // ── 折叠动画初始化 ─────────────────────────────────────
    m_collapseAnim = new QPropertyAnimation(this, "size", this);
    m_collapseAnim->setEasingCurve(QEasingCurve::OutCubic);

    m_collapseOpacityAnim = new QPropertyAnimation(this, "windowOpacity", this);
    m_collapseOpacityAnim->setEasingCurve(QEasingCurve::OutCubic);

    m_collapseAnimGroup = new QParallelAnimationGroup(this);
    m_collapseAnimGroup->addAnimation(m_collapseAnim);
    m_collapseAnimGroup->addAnimation(m_collapseOpacityAnim);

    // ── 折叠按钮（默认隐藏，折叠后显示）─────────────────────
    m_collapseIconBtn = new QToolButton(this);
    m_collapseIconBtn->setFixedSize(52, 52);
    m_collapseIconBtn->setText("🛠");
    m_collapseIconBtn->setToolTip("展开工具栏");
    m_collapseIconBtn->setCursor(Qt::PointingHandCursor);
    m_collapseIconBtn->setStyleSheet(R"(
        QToolButton {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:1,
                stop:0 rgba(66,133,244,230), stop:1 rgba(25,118,210,220));
            border: 2px solid rgba(255,255,255,180);
            border-radius: 26px;
            font-size: 22px;
            color: white;
        }
        QToolButton:hover {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:1,
                stop:0 rgba(100,160,255,240), stop:1 rgba(66,133,244,230));
            border-color: white;
        }
        QToolButton:pressed {
            background: rgba(25,118,210,240);
        }
    )");
    m_collapseIconBtn->hide();
    connect(m_collapseIconBtn, &QToolButton::clicked, this, &FloatingToolBar::onCollapseButtonClicked);

    // ── 添加功能分类按钮（画笔/形状/工具/文字）──────────────
    setupCategoryButtons();
}

FloatingToolBar::~FloatingToolBar()
{
}

void FloatingToolBar::setContentWidget(QWidget* widget)
{
    if (m_contentWidget) {
        m_contentWidget->setParent(nullptr);
    }
    m_contentWidget = widget;
    if (widget) {
        widget->setParent(this);
        widget->show();
        updateGeometry();
    }
}

void FloatingToolBar::setAnchor(Anchor anchor)
{
    if (m_anchor == anchor) return;
    m_anchor = anchor;
    updatePosition();
}

void FloatingToolBar::setDockMargin(int margin)
{
    m_dockMargin = margin;
    updatePosition();
}

void FloatingToolBar::showWithAnimation(int duration)
{
    show();
    startAnimation(true, duration);
}

void FloatingToolBar::hideWithAnimation(int duration)
{
    startAnimation(false, duration);
}

void FloatingToolBar::toggleWithAnimation(int duration)
{
    if (isVisible() && m_animGroup->state() != QAbstractAnimation::Running) {
        hideWithAnimation(duration);
    } else if (!isVisible()) {
        showWithAnimation(duration);
    } else if (m_animGroup->state() == QAbstractAnimation::Running) {
        // 反转动画方向
        m_animGroup->setDirection(
            m_animGroup->direction() == QAbstractAnimation::Forward
                ? QAbstractAnimation::Backward
                : QAbstractAnimation::Forward);
    }
}

void FloatingToolBar::startAnimation(bool bShow, int duration)
{
    m_animGroup->stop();
    m_animGroup->setDirection(bShow ? QAbstractAnimation::Forward : QAbstractAnimation::Backward);

    // 设置滑动动画
    m_slideAnim->setDuration(duration);
    m_slideAnim->setEasingCurve(QEasingCurve::OutCubic);
    m_slideAnim->setStartValue(bShow ? m_hidePosition : m_showPosition);
    m_slideAnim->setEndValue(bShow ? m_showPosition : m_hidePosition);

    // 设置透明度动画
    m_fadeAnim->setDuration(duration);
    m_fadeAnim->setEasingCurve(QEasingCurve::Linear);
    m_fadeAnim->setStartValue(bShow ? 0.0 : 1.0);
    m_fadeAnim->setEndValue(bShow ? 1.0 : 0.0);

    if (!isVisible() && bShow) {
        show();
        raise();
    }

    m_animGroup->start();
}

void FloatingToolBar::updatePosition()
{
    if (!parentWidget()) return;

    QSize parentSize = parentWidget()->size();
    QSize thisSize = size();

    // 计算显示位置
    switch (m_anchor) {
    case Anchor::Left:
        m_showPosition = QPoint(m_dockMargin, (parentSize.height() - thisSize.height()) / 2);
        m_hidePosition = QPoint(-thisSize.width() - 10, m_showPosition.y());
        break;
    case Anchor::Right:
        m_showPosition = QPoint(parentSize.width() - thisSize.width() - m_dockMargin,
                               (parentSize.height() - thisSize.height()) / 2);
        m_hidePosition = QPoint(parentSize.width() + 10, m_showPosition.y());
        break;
    case Anchor::Top:
        m_showPosition = QPoint((parentSize.width() - thisSize.width()) / 2, m_dockMargin);
        m_hidePosition = QPoint(m_showPosition.x(), -thisSize.height() - 10);
        break;
    case Anchor::Bottom:
        m_showPosition = QPoint((parentSize.width() - thisSize.width()) / 2,
                               parentSize.height() - thisSize.height() - m_dockMargin);
        m_hidePosition = QPoint(m_showPosition.x(), parentSize.height() + 10);
        break;
    }

    // 设置初始位置为隐藏位置
    move(m_hidePosition);
}

void FloatingToolBar::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (m_contentWidget) {
        m_contentWidget->resize(size());
    }
    updatePosition();
}

void FloatingToolBar::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    emit visibilityChanged(true);
}

void FloatingToolBar::setOpacity(float opacity)
{
    m_opacity = qBound(0.0f, opacity, 1.0f);
    QGraphicsOpacityEffect* effect = new QGraphicsOpacityEffect(this);
    effect->setOpacity(m_opacity);
    setGraphicsEffect(effect);
}

// ============================================================
// 拖拽功能实现
// 已删除拖拽手柄，通过整体拖拽实现移动
// ============================================================
bool FloatingToolBar::eventFilter(QObject* obj, QEvent* event)
{
    // 已删除 m_dragHandle，拖拽功能由 mousePress/Move/Release 处理
    Q_UNUSED(obj);
    return QWidget::eventFilter(obj, event);
}

void FloatingToolBar::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        m_isDragging = true;
        m_dragStartPos = event->globalPos();
        m_windowStartPos = pos();
        event->accept();
    } else {
        QWidget::mousePressEvent(event);
    }
}

void FloatingToolBar::mouseMoveEvent(QMouseEvent* event)
{
    if (m_isDragging && (event->buttons() & Qt::LeftButton)) {
        QPoint delta = event->globalPos() - m_dragStartPos;
        move(m_windowStartPos + delta);
        event->accept();
    } else {
        QWidget::mouseMoveEvent(event);
    }
}

void FloatingToolBar::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        m_isDragging = false;
        event->accept();

        // 拖拽结束后检测是否靠近屏幕四角，靠近则折叠
        if (!m_collapsed && isNearCorner(event->globalPos())) {
            snapToNearestCorner();
            QTimer::singleShot(100, this, [this]() { collapse(250); });
        }
    } else {
        QWidget::mouseReleaseEvent(event);
    }
}

// 已删除 updateDragHandleCursor

void FloatingToolBar::addToolButton(const QString& toolId, const QString& icon, const QString& tooltip)
{
    QToolButton* btn = new QToolButton(m_toolsContainer);
    btn->setText(icon);
    btn->setToolTip(tooltip);
    btn->setProperty("toolId", toolId);
    btn->setCheckable(true);
    btn->setCursor(Qt::PointingHandCursor);

    // 设置图标字体
    QFont iconFont("Segoe UI Symbol", 14);
    iconFont.setStyleStrategy(QFont::PreferQuality);
    btn->setFont(iconFont);

    // 添加到现有布局
    if (QVBoxLayout* layout = qobject_cast<QVBoxLayout*>(m_toolsContainer->layout())) {
        layout->addWidget(btn);
    } else {
        QVBoxLayout* newLayout = new QVBoxLayout(m_toolsContainer);
        newLayout->setContentsMargins(2, 2, 2, 2);
        newLayout->setSpacing(2);
        newLayout->addWidget(btn);
        m_toolsContainer->setLayout(newLayout);
    }

    // 连接点击信号
    connect(btn, &QToolButton::clicked, this, [this, btn, toolId]() {
        // 取消其他按钮的选中状态
        QList<QToolButton*> siblings = m_toolsContainer->findChildren<QToolButton*>();
        for (QToolButton* sibling : siblings) {
            if (sibling != btn) sibling->setChecked(false);
        }
        btn->setChecked(true);
        emit toolSelected(toolId);
    });
}

// ── 功能分类按钮设置 ─────────────────────────────────────────
void FloatingToolBar::setupCategoryButtons()
{
    if (!m_toolsContainer) return;

    // 清除现有按钮
    QLayout* oldLayout = m_toolsContainer->layout();
    if (oldLayout) {
        QLayoutItem* item;
        while ((item = oldLayout->takeAt(0)) != nullptr) {
            delete item->widget();
            delete item;
        }
        delete oldLayout;
    }

    // 垂直布局
    QVBoxLayout* vl = new QVBoxLayout(m_toolsContainer);
    vl->setContentsMargins(4, 2, 4, 2);
    vl->setSpacing(4);

    // ── 展开状态管理（使用 QObject 绑定生命周期到容器）──────
    // 通过 QObject property 存储展开状态，随容器析构自动释放
    QWidget* expandedPanel = nullptr;     // 当前展开的子面板
    QString  openCategory;                // 当前展开的分类 id
    // 把指针存在 QObject 里管理（用属性传递给 lambda）
    // 实际上用局部指针是安全的，因为所有按钮都是 m_toolsContainer 的子 widget
    // m_toolsContainer 析构时所有子 widget（包括 panel）都会被删除
    // 我们只需要保持指向当前展开 panel 的指针

    // 通用：创建一个统一外观的分类主按钮（图标+文字，垂直）
    auto makeFlatCatBtn = [this](const QString& icon, const QString& label) -> QToolButton* {
        QToolButton* btn = new QToolButton(m_toolsContainer);
        btn->setFixedSize(60, 50);
        btn->setText(icon + "\n" + label);
        btn->setToolTip(label);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setCheckable(true);
        btn->setStyleSheet(R"(
            QToolButton {
                background: rgba(255,255,255,240);
                border: 1px solid rgba(210,210,210,180);
                border-radius: 8px;
                font-size: 9px;
                color: #444;
                padding: 4px 2px 2px 2px;
                text-align: center;
            }
            QToolButton:hover {
                background: rgba(232,240,254,220);
                border-color: rgba(66,133,244,120);
                color: #1976d2;
            }
            QToolButton:checked {
                background: rgba(66,133,244,200);
                border-color: #1976d2;
                color: white;
            }
            QToolButton:pressed {
                background: rgba(66,133,244,160);
            }
        )");
        return btn;
    };


    // 先声明共享状态，再定义 makeSubBtn（避免 lambda 捕获顺序问题）
    auto sharedExpandedPanel = std::make_shared<QPointer<QWidget>>();
    auto sharedOpenCategory  = std::make_shared<QString>();
    auto sharedOpenBtn      = std::make_shared<QPointer<QToolButton>>();

    // 子工具按钮工厂（展开列表里用）
    // pair.first=toolId, pair.second=显示文字（含emoji）
    using SubBtnFactory = std::function<QToolButton*(const QString&, const QString&)>;
    SubBtnFactory makeSubBtn = [=](const QString& toolId, const QString& displayText) -> QToolButton* {
        QToolButton* btn = new QToolButton();  // parent 稍后设置
        btn->setFixedSize(80, 34);
        btn->setText(displayText);
        btn->setToolTip(displayText);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(R"(
            QToolButton {
                background: rgba(248,250,255,240);
                border: 1px solid rgba(200,210,230,160);
                border-radius: 6px;
                font-size: 10px;
                color: #333;
                text-align: left;
                padding-left: 8px;
            }
            QToolButton:hover {
                background: rgba(232,240,254,220);
                border-color: rgba(66,133,244,120);
                color: #1976d2;
            }
            QToolButton:pressed {
                background: rgba(66,133,244,160);
                color: white;
            }
        )");
        QString id = toolId;
        // 选择后自动关闭面板（通过 sharedExpandedPanel 引用）
        connect(btn, &QToolButton::clicked, this, [this, id, sharedExpandedPanel, sharedOpenCategory, sharedOpenBtn]() {
            // 橡皮擦大小选项: eraser_XX
            if (id.startsWith("eraser_")) {
                int sz = id.mid(7).toInt();
                if (sz > 0) {
                    m_eraserSize = sz;
                    emit eraserSizeChanged(sz);
                }
            } else {
                emit toolSelected(id);
            }
            // 自动收起：淡出动画后 deleteLater
            QWidget* panel = sharedExpandedPanel->data();
            if (panel) {
                QPropertyAnimation* fadeOut = new QPropertyAnimation(panel, "windowOpacity", panel);
                fadeOut->setDuration(120);
                fadeOut->setStartValue(1.0);
                fadeOut->setEndValue(0.0);
                fadeOut->setEasingCurve(QEasingCurve::OutCubic);
                connect(fadeOut, &QPropertyAnimation::finished, panel, [panel]() {
                    if (panel) { panel->hide(); panel->deleteLater(); }
                });
                fadeOut->start(QAbstractAnimation::DeleteWhenStopped);
                // 取消分类按钮的选中状态
                QToolButton* curBtn = sharedOpenBtn->data();
                if (curBtn) curBtn->setChecked(false);
                *sharedExpandedPanel = nullptr;
                sharedOpenCategory->clear();
                sharedOpenBtn->clear();
            }
        });
        return btn;
    };

    // 折叠展开辅助函数（子面板带伸缩动画）
    auto toggleExpand = [=](QToolButton* catBtn, const QString& catId,
                             const QList<QPair<QString,QString>>& subTools) mutable {
        QWidget* curPanel = sharedExpandedPanel->data();
        const QString& curCat = *sharedOpenCategory;

        // 如果当前展开的是同一个分类，则收起（带淡出动画）
        if (curPanel && curCat == catId) {
            // 淡出+收缩动画
            QPropertyAnimation* fadeOut = new QPropertyAnimation(curPanel, "windowOpacity", curPanel);
            fadeOut->setDuration(160);
            fadeOut->setStartValue(1.0);
            fadeOut->setEndValue(0.0);
            fadeOut->setEasingCurve(QEasingCurve::OutCubic);
            QWidget* panelRef = curPanel;
            connect(fadeOut, &QPropertyAnimation::finished, panelRef, [panelRef]() {
                if (panelRef) { panelRef->hide(); panelRef->deleteLater(); }
            });
            fadeOut->start(QAbstractAnimation::DeleteWhenStopped);

            *sharedExpandedPanel = nullptr;
            sharedOpenCategory->clear();
            sharedOpenBtn->clear();
            catBtn->setChecked(false);
            return;
        }

        // 关闭之前展开的面板（带淡出动画）
        if (curPanel) {
            QPropertyAnimation* fadeOut = new QPropertyAnimation(curPanel, "windowOpacity", curPanel);
            fadeOut->setDuration(120);
            fadeOut->setStartValue(1.0);
            fadeOut->setEndValue(0.0);
            fadeOut->setEasingCurve(QEasingCurve::OutCubic);
            QWidget* panelRef = curPanel;
            connect(fadeOut, &QPropertyAnimation::finished, panelRef, [panelRef]() {
                if (panelRef) { panelRef->hide(); panelRef->deleteLater(); }
            });
            fadeOut->start(QAbstractAnimation::DeleteWhenStopped);
            *sharedExpandedPanel = nullptr;

            if (QToolButton* prevBtn = sharedOpenBtn->data()) {
                prevBtn->setChecked(false);
            }
        }

        // 展开新面板（在按钮右侧显示，带滑入淡入动画）
        catBtn->setChecked(true);
        *sharedOpenCategory = catId;
        *sharedOpenBtn = catBtn;

        // 创建独立面板
        QWidget* panel = new QWidget(this);
        panel->setObjectName("subPanel_" + catId);
        panel->setWindowFlags(Qt::FramelessWindowHint | Qt::Tool | Qt::WindowStaysOnTopHint);
        panel->setAttribute(Qt::WA_TranslucentBackground);
        panel->setStyleSheet(R"(
            QWidget {
                background: rgba(252, 254, 255, 248);
                border: 1px solid rgba(180, 200, 240, 160);
                border-radius: 10px;
                padding: 2px;
            }
        )");

        QVBoxLayout* pl = new QVBoxLayout(panel);
        pl->setContentsMargins(5, 5, 5, 5);
        pl->setSpacing(2);

        for (const auto& t : subTools) {
            QToolButton* sb = makeSubBtn(t.first, t.second);
            sb->setParent(panel);
            pl->addWidget(sb);
        }

        // 计算显示位置（在按钮右侧，顶对齐）
        QPoint btnTopRight = catBtn->mapToGlobal(catBtn->rect().topRight());
        panel->adjustSize();
        QRect screenGeo = QGuiApplication::primaryScreen()->geometry();

        int panelX = btnTopRight.x() + 6;
        int panelY = btnTopRight.y();

        // 智能定位：右侧放不下则放左侧
        if (panelX + panel->width() > screenGeo.right()) {
            int leftX = catBtn->mapToGlobal(catBtn->rect().topLeft()).x() - panel->width() - 6;
            panelX = (leftX >= screenGeo.left()) ? leftX : screenGeo.right() - panel->width() - 4;
        }
        // 垂直方向：不超出屏幕底部
        if (panelY + panel->height() > screenGeo.bottom())
            panelY = screenGeo.bottom() - panel->height() - 4;
        if (panelY < screenGeo.top()) panelY = screenGeo.top() + 4;

        // 从 panelX - 12 滑入到 panelX（向右滑入），同时淡入
        int slideOffset = 12;
        panel->move(panelX - slideOffset, panelY);
        panel->setWindowOpacity(0.0);
        panel->show();
        panel->raise();

        // 滑入动画
        QPropertyAnimation* slideAnim = new QPropertyAnimation(panel, "pos", panel);
        slideAnim->setDuration(200);
        slideAnim->setStartValue(QPoint(panelX - slideOffset, panelY));
        slideAnim->setEndValue(QPoint(panelX, panelY));
        slideAnim->setEasingCurve(QEasingCurve::OutCubic);

        // 淡入动画
        QPropertyAnimation* fadeAnim = new QPropertyAnimation(panel, "windowOpacity", panel);
        fadeAnim->setDuration(180);
        fadeAnim->setStartValue(0.0);
        fadeAnim->setEndValue(1.0);
        fadeAnim->setEasingCurve(QEasingCurve::OutCubic);

        QParallelAnimationGroup* group = new QParallelAnimationGroup(panel);
        group->addAnimation(slideAnim);
        group->addAnimation(fadeAnim);
        group->start(QAbstractAnimation::DeleteWhenStopped);

        *sharedExpandedPanel = panel;
    };

    // ── 画笔分类（任务7：统一图标+文字格式）────────────────────
    QToolButton* penBtn = makeFlatCatBtn("✏", "画笔");
    vl->addWidget(penBtn);
    {
        QList<QPair<QString,QString>> penTools = {
            {"pen",       "✏ 钢笔"},
            {"brush",     "🖌 毛笔"},
            {"highlight", "🖍 荧光笔"}
        };
        connect(penBtn, &QToolButton::clicked, this, [=]() mutable {
            toggleExpand(penBtn, "pen", penTools);
        });
    }

    // ── 橡皮擦（3档，与文档视图标注橡皮擦一致）─────────────────────
    QToolButton* eraserBtn = makeFlatCatBtn("⬜", "橡皮擦");
    vl->addWidget(eraserBtn);
    {
        QList<QPair<QString,QString>> eraserSizes = {
            {"eraser_20", "○ 小20px"},
            {"eraser_40", "● 中40px"},
            {"eraser_60", "⬤ 大60px"}
        };
        connect(eraserBtn, &QToolButton::clicked, this, [=]() mutable {
            emit toolSelected("eraser");
            toggleExpand(eraserBtn, "eraser", eraserSizes);
        });
    }

    // ── 文字按钮（任务10 任务3：删除子菜单，点击直接触发文字工具）─────
    QToolButton* textBtn = makeFlatCatBtn("T", "文字");
    textBtn->setCheckable(true);
    vl->addWidget(textBtn);
    connect(textBtn, &QToolButton::clicked, this, [this, textBtn]() {
        collapseSubPanel();  // 收起子面板
        // 取消其他按钮选中状态
        QList<QToolButton*> allBtns = m_toolsContainer->findChildren<QToolButton*>(
            QString(), Qt::FindDirectChildrenOnly);
        for (auto* b : allBtns) {
            if (b != textBtn && b->isCheckable()) b->setChecked(false);
        }
        textBtn->setChecked(true);
        emit toolSelected("text");
    });

    // ── 分割线 ──────────────────────────────────────────────
    QFrame* sep1 = new QFrame(m_toolsContainer);
    sep1->setFrameShape(QFrame::HLine);
    sep1->setFrameShadow(QFrame::Sunken);
    sep1->setStyleSheet("QFrame { background: rgba(200,200,200,180); max-height: 1px; margin: 2px 4px; border: none; }");
    vl->addWidget(sep1);

    // ── 选择工具按钮 ──────────────────────────────────────────
    QToolButton* selectBtn = makeFlatCatBtn("↖", "选择");
    selectBtn->setCheckable(true);
    connect(selectBtn, &QToolButton::clicked, this, [this, selectBtn]() {
        // 取消其他按钮选中
        QList<QToolButton*> allBtns = m_toolsContainer->findChildren<QToolButton*>(
            QString(), Qt::FindDirectChildrenOnly);
        for (auto* b : allBtns) {
            if (b != selectBtn && b->isCheckable()) b->setChecked(false);
        }
        selectBtn->setChecked(true);
        emit toolSelected("select");
    });
    vl->addWidget(selectBtn);

    // ── 截图按钮 ─────────────────────────────────────────────
    QToolButton* screenshotBtn = makeFlatCatBtn("📷", "截图");
    screenshotBtn->setCheckable(false);
    connect(screenshotBtn, &QToolButton::clicked, this, [this]() {
        collapseSubPanel();  // 收起子菜单
        emit screenshotRequested();
    });
    vl->addWidget(screenshotBtn);

    // ── 虚拟键盘按钮 ─────────────────────────────────────────
    QToolButton* kbBtn = makeFlatCatBtn("⌨", "键盘");
    kbBtn->setCheckable(false);
    connect(kbBtn, &QToolButton::clicked, this, [this]() {
        collapseSubPanel();  // 收起子菜单

        // ── osk.exe 查找策略 ─────────────────────────────────────
        // 1. 优先 exe 同级目录（debug/release）
        // 2. 系统 System32/osk.exe
        // 3. 系统 TabTip.exe（触摸屏键盘）
        // 4. 让用户选择系统目录下的其他虚拟键盘程序
        bool started = false;
        QString kbPath;

        // 1. exe 同级目录的 osk.exe
        QStringList localPaths;
        localPaths << QCoreApplication::applicationDirPath() + "/osk.exe"
                   << QCoreApplication::applicationDirPath() + "/OSK.exe";
        for (const QString& p : localPaths) {
            if (QFileInfo(p).exists()) {
                kbPath = p;
                break;
            }
        }

        // 2. 系统 osk.exe
        if (kbPath.isEmpty()) {
            QString sysRoot = QString::fromLocal8Bit(qgetenv("SystemRoot"));
            if (sysRoot.isEmpty()) sysRoot = "C:/Windows";
            QString sysOsk = sysRoot + "/System32/osk.exe";
            if (QFileInfo(sysOsk).exists()) {
                kbPath = sysOsk;
            }
        }

        // 3. 系统 TabTip.exe（触摸屏键盘）
        if (kbPath.isEmpty()) {
            QStringList tabPaths;
            tabPaths << "C:/Program Files/Common Files/microsoft shared/ink/TabTip.exe"
                     << "C:/Program Files (x86)/Common Files/microsoft shared/ink/TabTip.exe";
            for (const QString& p : tabPaths) {
                if (QFileInfo(p).exists()) {
                    kbPath = p;
                    break;
                }
            }
        }

        // 4. 找到了就启动
        if (!kbPath.isEmpty()) {
            started = QProcess::startDetached(kbPath, QStringList());
        }

        if (!started) {
            // 让用户手动选择虚拟键盘程序
            QString chosen = QFileDialog::getOpenFileName(
                nullptr,
                "选择虚拟键盘程序",
                "C:/Program Files",
                "可执行文件 (*.exe);;所有文件 (*.*)");
            if (!chosen.isEmpty()) {
                started = QProcess::startDetached(chosen, QStringList());
                // 用户选择后自动复制到本地 exe 目录供下次使用
                if (started) {
                    QString destPath = QCoreApplication::applicationDirPath() + "/osk.exe";
                    QFile::copy(chosen, destPath);
                }
            }
        }

        if (!started) {
            QMessageBox::information(nullptr, "虚拟键盘",
                "无法启动虚拟键盘，请手动打开。\n"
                "方法：控制面板 → 轻松访问 → 使用屏幕键盘");
        }
    });
    vl->addWidget(kbBtn);

    // 文档按钮已移除（任务3），文档功能仅通过工具栏主界面访问

    vl->addStretch(); // 底部弹性

    // ── 分割线 ──────────────────────────────────────────────
    QFrame* sep2 = new QFrame(m_toolsContainer);
    sep2->setFrameShape(QFrame::HLine);
    sep2->setFrameShadow(QFrame::Sunken);
    sep2->setStyleSheet("QFrame { background: rgba(200,200,200,180); max-height: 1px; margin: 2px 4px; border: none; }");
    vl->addWidget(sep2);

    // 白板按钮（默认不要被选中）
    QToolButton* wbBtn = makeFlatCatBtn("🎨", "白板");
    wbBtn->setCheckable(true);
    wbBtn->setChecked(false);  // 默认不选中
    connect(wbBtn, &QToolButton::clicked, this, [this, wbBtn]() {
        collapseSubPanel();  // 收起子菜单
        // 取消其他按钮选中
        QList<QToolButton*> allBtns = m_toolsContainer->findChildren<QToolButton*>(
            QString(), Qt::FindDirectChildrenOnly);
        for (auto* b : allBtns) {
            if (b != wbBtn && b->isCheckable()) b->setChecked(false);
        }
        wbBtn->setChecked(true);
        emit whiteboardButtonClicked();
    });
    vl->addWidget(wbBtn);
}

QToolButton* FloatingToolBar::makeCategoryBtn(const QString& icon, const QString& tooltip)
{
    // 兼容旧接口：创建统一风格的按钮（图标+标签）
    QToolButton* btn = new QToolButton(m_toolsContainer);
    btn->setText(icon + "\n" + tooltip);
    btn->setToolTip(tooltip);
    btn->setFixedSize(56, 48);
    btn->setCursor(Qt::PointingHandCursor);
    btn->setCheckable(true);
    btn->setStyleSheet(R"(
        QToolButton {
            background: rgba(255,255,255,240);
            border: 1px solid rgba(210,210,210,180);
            border-radius: 8px;
            font-size: 9px;
            color: #444;
            padding: 3px 2px 2px 2px;
            text-align: center;
        }
        QToolButton:hover {
            background: rgba(232,240,254,220);
            border-color: rgba(66,133,244,120);
            color: #1976d2;
        }
        QToolButton:checked {
            background: rgba(66,133,244,200);
            border-color: #1976d2;
            color: white;
        }
        QToolButton:pressed { background: rgba(66,133,244,160); }
    )");
    return btn;
}

void FloatingToolBar::setEraserSize(int size)
{
    m_eraserSize = size;
}

// 设置白板按钮选中状态
void FloatingToolBar::setWhiteboardButtonChecked(bool checked)
{
    // 查找白板按钮并设置选中状态
    QList<QToolButton*> allBtns = findChildren<QToolButton*>();
    for (QToolButton* btn : allBtns) {
        if (btn->toolTip() == "白板") {
            btn->setChecked(checked);
            break;
        }
    }
}


// 收起当前展开的子面板
void FloatingToolBar::collapseSubPanel()
{
    if (m_expandedSubPanel) {
        QWidget* panel = m_expandedSubPanel;
        m_expandedSubPanel = nullptr;
        
        QPropertyAnimation* fadeOut = new QPropertyAnimation(panel, "windowOpacity", panel);
        fadeOut->setDuration(120);
        fadeOut->setStartValue(1.0);
        fadeOut->setEndValue(0.0);
        fadeOut->setEasingCurve(QEasingCurve::OutCubic);
        connect(fadeOut, &QPropertyAnimation::finished, panel, [panel]() {
            if (panel) { panel->hide(); panel->deleteLater(); }
        });
        fadeOut->start(QAbstractAnimation::DeleteWhenStopped);
    }
}

void FloatingToolBar::onEraserSizeSelected(const QString& toolId)
{
    // toolId 格式: "eraser_XX" 其中 XX 是像素值
    if (toolId.startsWith("eraser_")) {
        int sz = toolId.mid(7).toInt();
        if (sz > 0) {
            m_eraserSize = sz;
            emit eraserSizeChanged(sz);
        }
    }
}

// 注意：eraserSizeChanged 是 slot（旧版兼容），现在为空实现
// 真正的 eraserSizeChanged 是 signal，在 header 中声明

// ============================================================
// 折叠/展开功能实现
// ============================================================

bool FloatingToolBar::isNearCorner(const QPoint& globalPos, int threshold) const
{
    QScreen* screen = QGuiApplication::primaryScreen();
    if (!screen) return false;
    QRect screenRect = screen->availableGeometry();

    // 判断是否靠近四个角
    bool nearLeft   = (globalPos.x() - screenRect.left())  < threshold;
    bool nearRight  = (screenRect.right()  - globalPos.x()) < threshold;
    bool nearTop    = (globalPos.y() - screenRect.top())    < threshold;
    bool nearBottom = (screenRect.bottom() - globalPos.y()) < threshold;

    return (nearLeft || nearRight) && (nearTop || nearBottom);
}

void FloatingToolBar::snapToNearestCorner()
{
    QScreen* screen = QGuiApplication::primaryScreen();
    if (!screen) return;
    QRect sr = screen->availableGeometry();
    QPoint cp = geometry().center();

    // 判断最近角落并吸附
    bool snapLeft   = (cp.x() < sr.center().x());
    bool snapTop    = (cp.y() < sr.center().y());

    const int margin = 12;
    QPoint target;
    if (snapLeft && snapTop) {
        target = sr.topLeft() + QPoint(margin, margin);
    } else if (!snapLeft && snapTop) {
        target = sr.topRight()    - QPoint(width() + margin, -margin);
    } else if (snapLeft && !snapTop) {
        target = sr.bottomLeft()  - QPoint(-margin, height() + margin);
    } else {
        target = sr.bottomRight() - QPoint(width() + margin, height() + margin);
    }
    move(target);
}

void FloatingToolBar::collapse(int duration)
{
    if (m_collapsed) return;
    m_collapsed = true;

    // 保存当前展开状态
    m_expandedSize = size();
    m_posBeforeCollapse = pos();

    // 停止进行中的动画
    m_collapseAnimGroup->stop();

    // 隐藏所有内容控件（任务10：已删除 m_dragHandle）
    if (m_toolsContainer) m_toolsContainer->hide();

    // 目标尺寸：圆形按钮 56x56
    const QSize collapsedSize(56, 56);

    // 计算折叠后的位置（保持角落位置，使图标保持在同一角）
    QScreen* screen = QGuiApplication::primaryScreen();
    QRect sr = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
    QPoint cp = geometry().center();
    bool snapLeft = (cp.x() < sr.center().x());
    bool snapTop  = (cp.y() < sr.center().y());

    const int margin = 12;
    QPoint collapsedPos;
    if (snapLeft && snapTop) {
        collapsedPos = sr.topLeft() + QPoint(margin, margin);
    } else if (!snapLeft && snapTop) {
        collapsedPos = QPoint(sr.right() - collapsedSize.width() - margin, sr.top() + margin);
    } else if (snapLeft && !snapTop) {
        collapsedPos = QPoint(sr.left() + margin, sr.bottom() - collapsedSize.height() - margin);
    } else {
        collapsedPos = sr.bottomRight() - QPoint(collapsedSize.width() + margin, collapsedSize.height() + margin);
    }

    // 位移动画（pos）
    QPropertyAnimation* posAnim = new QPropertyAnimation(this, "pos", this);
    posAnim->setDuration(duration);
    posAnim->setEasingCurve(QEasingCurve::OutCubic);
    posAnim->setStartValue(pos());
    posAnim->setEndValue(collapsedPos);

    // 修复崩溃 - 使用局部动画变量，避免悬挂指针
    // 创建局部动画，确保 parent 生命周期正确
    QPropertyAnimation* collapseAnim = new QPropertyAnimation(this, "size");
    collapseAnim->setDuration(duration);
    collapseAnim->setEasingCurve(QEasingCurve::OutCubic);
    collapseAnim->setStartValue(m_expandedSize);
    collapseAnim->setEndValue(collapsedSize);

    QPropertyAnimation* opacityAnim = new QPropertyAnimation(this, "windowOpacity");
    opacityAnim->setDuration(duration);
    opacityAnim->setEasingCurve(QEasingCurve::OutCubic);
    opacityAnim->setStartValue(1.0);
    opacityAnim->setEndValue(0.92);

    // 一并执行
    // 临时把 pos 动画加进去（注意动画 parent 为 this 自动清理）
    QParallelAnimationGroup* fullCollapse = new QParallelAnimationGroup(this);
    fullCollapse->addAnimation(posAnim);
    fullCollapse->addAnimation(collapseAnim);
    fullCollapse->addAnimation(opacityAnim);

    connect(fullCollapse, &QParallelAnimationGroup::finished, this, [this, collapsedSize]() {
        // 折叠完成后显示图标按钮
        setFixedSize(collapsedSize);
        m_collapseIconBtn->move(2, 2);
        m_collapseIconBtn->setFixedSize(collapsedSize.width() - 4, collapsedSize.height() - 4);
        m_collapseIconBtn->show();
        m_collapseIconBtn->raise();
        update();
    });

    fullCollapse->start(QAbstractAnimation::DeleteWhenStopped);
}

void FloatingToolBar::expand(int duration)
{
    if (!m_collapsed) return;
    m_collapsed = false;

    // 隐藏折叠图标
    m_collapseIconBtn->hide();

    // 恢复固定尺寸限制（改为 setMinimumSize 允许 resize）
    setMinimumSize(0, 0);
    setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);

    // 计算展开后的目标位置（使工具栏仍在角落附近但完整可见）
    QScreen* screen = QGuiApplication::primaryScreen();
    QRect sr = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);
    QPoint cp = pos() + QPoint(width()/2, height()/2);
    bool snapLeft = (cp.x() < sr.center().x());
    bool snapTop  = (cp.y() < sr.center().y());

    const int margin = 12;
    QPoint expandedPos;
    if (snapLeft && snapTop) {
        expandedPos = sr.topLeft() + QPoint(margin, margin);
    } else if (!snapLeft && snapTop) {
        expandedPos = QPoint(sr.right() - m_expandedSize.width() - margin, sr.top() + margin);
    } else if (snapLeft && !snapTop) {
        expandedPos = QPoint(sr.left() + margin, sr.bottom() - m_expandedSize.height() - margin);
    } else {
        expandedPos = sr.bottomRight() - QPoint(m_expandedSize.width() + margin, m_expandedSize.height() + margin);
    }

    // pos 动画
    QPropertyAnimation* posAnim = new QPropertyAnimation(this, "pos", this);
    posAnim->setDuration(duration);
    posAnim->setEasingCurve(QEasingCurve::OutCubic);
    posAnim->setStartValue(pos());
    posAnim->setEndValue(expandedPos);

    // 尺寸动画（从折叠尺寸恢复）
    QPropertyAnimation* sizeAnim = new QPropertyAnimation(this, "size", this);
    sizeAnim->setDuration(duration);
    sizeAnim->setEasingCurve(QEasingCurve::OutCubic);
    sizeAnim->setStartValue(size());
    sizeAnim->setEndValue(m_expandedSize);

    // 透明度
    QPropertyAnimation* fadeAnim = new QPropertyAnimation(this, "windowOpacity", this);
    fadeAnim->setDuration(duration);
    fadeAnim->setEasingCurve(QEasingCurve::OutCubic);
    fadeAnim->setStartValue(0.92);
    fadeAnim->setEndValue(1.0);

    QParallelAnimationGroup* fullExpand = new QParallelAnimationGroup(this);
    fullExpand->addAnimation(posAnim);
    fullExpand->addAnimation(sizeAnim);
    fullExpand->addAnimation(fadeAnim);

    connect(fullExpand, &QParallelAnimationGroup::finished, this, [this]() {
        // 展开完成后显示内容控件（任务10：已删除 m_dragHandle）
        if (m_toolsContainer) m_toolsContainer->show();
        adjustSize();
        update();
    });

    fullExpand->start(QAbstractAnimation::DeleteWhenStopped);
}

void FloatingToolBar::onCollapseButtonClicked()
{
    expand(280);
}

void FloatingToolBar::paintEvent(QPaintEvent* event)
{
    QWidget::paintEvent(event);

    if (m_collapsed) {
        // 折叠状态下绘制圆形背景（图标按钮自己会绘制，这里画阴影）
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        // 外阴影
        QColor shadowColor(0, 0, 0, 60);
        for (int i = 4; i >= 1; --i) {
            p.setPen(Qt::NoPen);
            p.setBrush(shadowColor);
            shadowColor.setAlpha(shadowColor.alpha() / 2);
            p.drawEllipse(rect().adjusted(i, i, -i + 2, -i + 2));
        }
    }
}
