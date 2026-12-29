#include "ToolBar.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QPropertyAnimation>
#include <QParallelAnimationGroup>
#include <QGraphicsDropShadowEffect>
#include <QApplication>
#include <QScreen>
#include <QDebug>
#include <QLabel>
#include <QEvent>
#include <QRectF>
#include <QMenu>
#include <QAction>
#include <QActionGroup>
#include <QToolButton>
#include <QComboBox>
#include <QColorDialog>
#include <QSpinBox>

// ============================================================
// 颜色常量（现代简洁设计）
// ============================================================
static const QColor kAccent(66, 133, 244);       // Google Blue
static const QColor kAccentLight(232, 240, 254);  // 浅蓝悬停
static const QColor kAccentDark(25, 118, 210);   // 深蓝选中
static const QColor kBgNormal(255, 255, 255);     // 白色背景
static const QColor kBgHover(248, 249, 250);     // 悬停背景
static const QColor kBorder(226, 230, 234);      // 边框灰
static const QColor kBorderHover(200, 205, 210); // 悬停边框
static const QColor kIconNormal(80, 80, 80);      // 普通文字
static const QColor kIconHover(66, 133, 244);    // 悬停图标
static const QColor kIconSelected(255, 255, 255); // 选中图标
static const QColor kTextNormal(60, 65, 70);     // 普通文字
static const QColor kTextSelected(255, 255, 255); // 选中文字
static const QColor kTextHover(66, 133, 244);    // 悬停文字

// 笔宽和橡皮擦梯度数组定义
const int ToolBar::kPenWidthSteps[5]  = {1, 3, 6, 12, 20};
const int ToolBar::kEraserSteps[3]    = {20, 40, 60};  // 与文档视图标注橡皮擦一致

// ============================================================
// FlatButton 实现 - 现代简洁设计
// ============================================================
FlatButton::FlatButton(const QString& toolName, const QString& icon,
                       const QString& tooltip, QWidget* parent, bool initialChecked)
    : QWidget(parent)
    , m_toolName(toolName)
    , m_icon(icon)
    , m_tooltip(tooltip)
    , m_label(toolName)
    , m_checked(initialChecked)
    , m_enabled(true)
    , m_hovered(false)
    , m_pressed(false)
    , m_pressScale(1.0)
{
    setFixedSize(48, 46);  // 垂直布局：稍高
    setToolTip(tooltip);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover, true);

    m_pressAnim = new QPropertyAnimation(this, "pressScale", this);
    m_pressAnim->setDuration(100);
    m_pressAnim->setEasingCurve(QEasingCurve::OutCubic);
}

void FlatButton::setLabel(const QString& label)
{
    m_label = label;
    update();
}

void FlatButton::setChecked(bool c)
{
    if (m_checked != c) {
        m_checked = c;
        update();
    }
}

void FlatButton::setEnabled(bool enabled)
{
    if (m_enabled != enabled) {
        m_enabled = enabled;
        // 禁用时改变光标样式
        setCursor(enabled ? Qt::PointingHandCursor : Qt::ForbiddenCursor);
        update();
    }
}

void FlatButton::enterEvent(QEvent* e)
{
    m_hovered = true;
    update();
    QWidget::enterEvent(e);
}

void FlatButton::leaveEvent(QEvent* e)
{
    m_hovered = false;
    update();
    QWidget::leaveEvent(e);
}

void FlatButton::mousePressEvent(QMouseEvent* e)
{
    if (!m_enabled) { e->ignore(); return; }
    if (e->button() == Qt::LeftButton) {
        m_pressed = true;
        m_pressAnim->stop();
        m_pressAnim->setStartValue(m_pressScale);
        m_pressAnim->setEndValue(0.95);
        m_pressAnim->start();
        update();
    }
    QWidget::mousePressEvent(e);
}

void FlatButton::mouseReleaseEvent(QMouseEvent* e)
{
    if (!m_enabled) { e->ignore(); return; }
    if (e->button() == Qt::LeftButton && m_pressed) {
        m_pressed = false;
        m_pressAnim->stop();
        m_pressAnim->setStartValue(m_pressScale);
        m_pressAnim->setEndValue(1.0);
        m_pressAnim->start();

        if (rect().contains(e->pos())) {
            emit clicked();
            if (m_clickHandler) m_clickHandler();
        }
        update();
    }
    QWidget::mouseReleaseEvent(e);
}

void FlatButton::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // 禁用时整体半透明灰化
    if (!m_enabled) {
        p.setOpacity(0.38);
    }

    // 缩放变换（按下弹性动画）
    if (!qFuzzyCompare(m_pressScale, 1.0)) {
        p.translate(width() / 2.0, height() / 2.0);
        p.scale(m_pressScale, m_pressScale);
        p.translate(-width() / 2.0, -height() / 2.0);
    }

    // 圆角矩形背景
    QPainterPath path;
    path.addRoundedRect(rect().adjusted(1, 1, -1, -1), 8, 8);

    // 背景颜色
    QColor bgColor;
    QColor textColor;
    QColor borderColor;

    if (m_checked) {
        bgColor = kAccent;
        textColor = kTextSelected;
        borderColor = kAccentDark;
    } else if (m_hovered) {
        bgColor = kBgHover;
        textColor = kTextHover;
        borderColor = kBorderHover;
    } else {
        bgColor = kBgNormal;
        textColor = kTextNormal;
        borderColor = kBorder;
    }

    p.fillPath(path, bgColor);

    // 边框
    p.setPen(QPen(borderColor, 1.0));
    p.drawPath(path);

    // 垂直布局：图标在上（约60%高度区域），文字在下（约40%高度区域）
    int iconAreaH = qRound(height() * 0.58);
    int textAreaH = height() - iconAreaH;

    // 绘制图标（居中）
    QFont iconFont("Segoe UI Symbol", 14);
    p.setFont(iconFont);
    p.setPen(textColor);
    QRectF iconRect(0, 2, width(), iconAreaH - 2);
    p.drawText(iconRect, Qt::AlignCenter, m_icon);

    // 绘制文字（居中）
    QFont textFont("Microsoft YaHei UI", 8);
    p.setFont(textFont);
    QRectF textRect(2, iconAreaH, width() - 4, textAreaH - 2);
    p.drawText(textRect, Qt::AlignHCenter | Qt::AlignVCenter, m_label);
}

// ============================================================
// ToolButtonWidget - 子面板中的工具按钮（无 Q_OBJECT）
// ============================================================
class ToolButtonWidget : public QWidget
{
public:
    ToolButtonWidget(const QString& toolName, const QString& icon,
                    const QString& label, QWidget* parent)
        : QWidget(parent), m_toolName(toolName), m_clicked(false), m_hovered(false)
    {
        setFixedHeight(26);   // 稍高一点，方便点击
        setFixedWidth(100);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover, true);

        QHBoxLayout* hl = new QHBoxLayout(this);
        hl->setContentsMargins(5, 2, 5, 2);
        hl->setSpacing(5);

        m_iconLabel = new QLabel(icon, this);
        m_iconLabel->setFont(QFont("Segoe UI Symbol", 10));
        m_iconLabel->setFixedSize(18, 18);
        m_iconLabel->setAlignment(Qt::AlignCenter);

        m_textLabel = new QLabel(label, this);
        QFont textFont("Microsoft YaHei UI", 9);
        textFont.setWeight(QFont::Normal);
        m_textLabel->setFont(textFont);
        m_textLabel->setStyleSheet("color: #333; background: transparent;");

        hl->addWidget(m_iconLabel);
        hl->addWidget(m_textLabel);
        hl->addStretch();
    }

    QString toolName() const { return m_toolName; }

    void setClickHandler(std::function<void()> handler) {
        m_handler = handler;
    }

    // 设置颜色图标（绘制纯色圆形，替代 emoji）
    void setIconColor(const QColor& color) {
        QPixmap pm(20, 20);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        // 绘制圆形色块，带细边框和渐变内阴影
        QRadialGradient grad(10, 10, 8, 8, 8);
        grad.setColorAt(0, color.lighter(115));
        grad.setColorAt(1, color);
        p.setPen(QPen(QColor(0,0,0,60), 1.2));
        p.setBrush(grad);
        p.drawEllipse(2, 2, 15, 15);
        m_iconLabel->setPixmap(pm);
        m_iconLabel->setText("");
    }

protected:
    void mousePressEvent(QMouseEvent*) override {
        m_clicked = true;
        update();
        if (m_handler) m_handler();
        m_clicked = false;
        update();
    }

    void enterEvent(QEvent*) override {
        m_hovered = true;
        // hover 时改变文字颜色
        if (m_textLabel) m_textLabel->setStyleSheet("color: #1565c0; background: transparent;");
        update();
    }

    void leaveEvent(QEvent*) override {
        m_hovered = false;
        if (m_textLabel) m_textLabel->setStyleSheet("color: #333; background: transparent;");
        update();
    }

    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        QPainterPath path;
        path.addRoundedRect(rect().adjusted(1, 1, -1, -1), 6, 6);

        if (m_clicked) {
            p.fillPath(path, QColor(66, 133, 244, 50));
            p.setPen(QPen(QColor(66, 133, 244, 100), 1));
            p.drawPath(path);
        } else if (m_hovered) {
            // hover：浅蓝渐变背景
            QLinearGradient grad(0, 0, 0, height());
            grad.setColorAt(0, QColor(232, 240, 254, 200));
            grad.setColorAt(1, QColor(210, 228, 252, 200));
            p.fillPath(path, grad);
            p.setPen(QPen(QColor(66, 133, 244, 80), 1));
            p.drawPath(path);
        } else {
            p.fillPath(path, Qt::transparent);
        }
    }

private:
    QString m_toolName;
    bool m_clicked;
    bool m_hovered;
    QLabel* m_iconLabel = nullptr;
    QLabel* m_textLabel = nullptr;
    std::function<void()> m_handler;
};

// ============================================================
// SubToolPanel 实现 - 现代简洁风格
// ============================================================
SubToolPanel::SubToolPanel(QWidget* parent)
    : QWidget(parent, Qt::FramelessWindowHint | Qt::Tool | Qt::WindowStaysOnTopHint)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setWindowOpacity(0.0);

    m_slideAnim = new QPropertyAnimation(this, "pos", this);
    m_slideAnim->setDuration(180);
    {
        QEasingCurve c(QEasingCurve::OutBack);
        c.setOvershoot(0.6);  // 轻微回弹，不过度
        m_slideAnim->setEasingCurve(c);
    }

    m_fadeAnim = new QPropertyAnimation(this, "windowOpacity", this);
    m_fadeAnim->setDuration(140);
    m_fadeAnim->setEasingCurve(QEasingCurve::OutCubic);

    m_group = new QParallelAnimationGroup(this);
    m_group->addAnimation(m_slideAnim);
    m_group->addAnimation(m_fadeAnim);

    // 点击面板外关闭
    qApp->installEventFilter(this);
}

// 水平布局构建（用于颜色选择等）
void SubToolPanel::buildHorizontalButtons()
{
    // 清空旧按钮
    QLayout* old = layout();
    if (old) {
        QLayoutItem* item;
        while ((item = old->takeAt(0)) != nullptr) {
            delete item->widget();
            delete item;
        }
        delete old;
    }

    // 横向布局
    QHBoxLayout* hl = new QHBoxLayout(this);
    hl->setContentsMargins(6, 6, 6, 6);
    hl->setSpacing(6);

    // 颜色名映射（简化显示）
    static const QMap<QString, QString> colorNameMap = {
        {"color_black", "黑"}, {"color_red", "红"}, {"color_orange", "橙"},
        {"color_yellow", "黄"}, {"color_green", "绿"}, {"color_blue", "蓝"},
        {"color_purple", "紫"}, {"color_white", "白"}
    };

    // 颜色名称 -> QColor 映射（用于绘制颜色方块）
    static const QMap<QString, QColor> colorMap = {
        {"color_black",   QColor(0, 0, 0)},
        {"color_red",     QColor(255, 0, 0)},
        {"color_orange",  QColor(255, 165, 0)},
        {"color_yellow",  QColor(255, 255, 0)},
        {"color_green",   QColor(0, 180, 0)},
        {"color_blue",    QColor(0, 0, 255)},
        {"color_purple",  QColor(128, 0, 128)},
        {"color_white",   QColor(255, 255, 255)}
    };

    for (const auto& t : m_tools) {
        QString toolName = t.first;
        QString iconAndLabel = t.second;

        // 解析 "icon text" 格式，支持颜色面板的 "⚫ 黑" 和笔宽的 "· 极细·1"
        QString icon = iconAndLabel;
        QString label;
        int spaceIdx = iconAndLabel.indexOf(' ');
        if (spaceIdx > 0) {
            icon = iconAndLabel.left(spaceIdx);
            label = iconAndLabel.mid(spaceIdx + 1);
        } else {
            label = colorNameMap.value(toolName, toolName);
        }

        // 创建水平布局的按钮
        ToolButtonWidget* btn = new ToolButtonWidget(toolName, icon, label, this);
        btn->setFixedHeight(26);
        btn->setFixedWidth(35);  // 水平颜色按钮宽度减半（70→35）
        btn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

        // 如果是颜色工具，用绘制的颜色方块替代 emoji 图标
        if (colorMap.contains(toolName)) {
            btn->setIconColor(colorMap.value(toolName));
        }

        btn->setClickHandler([this, toolName]() {
            m_currentTool = toolName;
            emit toolSelected(toolName);
            dismiss();
        });
        hl->addWidget(btn);
    }
}

void SubToolPanel::setTools(const QList<QPair<QString,QString>>& tools)
{
    m_tools = tools;
}

// 设置水平布局模式
void SubToolPanel::setHorizontalLayout(bool horizontal)
{
    if (m_horizontalLayout != horizontal) {
        m_horizontalLayout = horizontal;
        if (!m_tools.isEmpty()) {
            buildButtons();  // 重新构建按钮
        }
    }
}

void SubToolPanel::buildButtons()
{
    // 根据布局模式选择不同的构建方式
    if (m_horizontalLayout) {
        buildHorizontalButtons();
    } else {
        buildVerticalButtons();
    }
    adjustSize();
}

void SubToolPanel::buildVerticalButtons()
{
    // 清空旧按钮
    QLayout* old = layout();
    if (old) {
        QLayoutItem* item;
        while ((item = old->takeAt(0)) != nullptr) {
            delete item->widget();
            delete item;
        }
        delete old;
    }

    // 纵向布局
    QVBoxLayout* vl = new QVBoxLayout(this);
    vl->setContentsMargins(6, 6, 6, 6);
    vl->setSpacing(2);

    // 工具名映射（任务1：用于 fallback，当 t.second 不含空格时使用）
    static const QMap<QString, QString> nameMap = {
        {"pen", "钢笔"}, {"brush", "毛笔"}, {"highlight", "荧光"},
        {"eraser", "橡皮"}, {"ruler", "直尺"}, {"triangle_ruler", "三角"},
        {"protractor", "量角"}, {"compass", "圆规"}, {"text", "文字"},
        {"calligraphy", "书法"},
        {"shape_line", "直线"}, {"shape_rect", "矩形"}, {"shape_ellipse", "椭圆"},
        {"shape_triangle", "三角"}, {"shape_diamond", "菱形"}, {"shape_star", "星形"},
        {"shape_arrow", "箭头"}, {"shape_cloud", "云朵"}, {"shape_heart", "心形"},
        {"shape_cross", "十字"},
        {"magnifier", "放大"}, {"mask", "遮罩"},
        {"eraser_8", "细8"}, {"eraser_16", "小16"}, {"eraser_28", "中28"},
        {"eraser_45", "大45"}, {"eraser_70", "特大"},
        {"pw_1","极细·1"}, {"pw_3","细–3"}, {"pw_6","中—6"},
        {"pw_12","粗━12"}, {"pw_20","特粗20"}
    };

    // 颜色名称 -> QColor 映射（用于绘制颜色方块）
    static const QMap<QString, QColor> colorMap = {
        {"color_black",   QColor(0, 0, 0)},
        {"color_red",     QColor(255, 0, 0)},
        {"color_orange",  QColor(255, 165, 0)},
        {"color_yellow",  QColor(255, 255, 0)},
        {"color_green",   QColor(0, 180, 0)},
        {"color_blue",    QColor(0, 0, 255)},
        {"color_purple",  QColor(128, 0, 128)},
        {"color_white",   QColor(255, 255, 255)}
    };

    for (const auto& t : m_tools) {
        QString toolName = t.first;
        QString iconAndLabel = t.second;

        // 解析 "icon text" 格式（categoryTools 已改为此格式）
        QString icon = iconAndLabel;
        QString label;
        int spaceIdx = iconAndLabel.indexOf(' ');
        if (spaceIdx > 0) {
            icon = iconAndLabel.left(spaceIdx);
            label = iconAndLabel.mid(spaceIdx + 1);
        } else {
            label = nameMap.value(toolName, toolName);
        }

        ToolButtonWidget* btn = new ToolButtonWidget(toolName, icon, label, this);

        // 如果是颜色工具，用绘制的颜色方块替代 emoji 图标
        if (colorMap.contains(toolName)) {
            btn->setIconColor(colorMap.value(toolName));
        }

        btn->setClickHandler([this, toolName]() {
            m_currentTool = toolName;
            emit toolSelected(toolName);
            dismiss();
        });
        vl->addWidget(btn);
    }
}

bool SubToolPanel::eventFilter(QObject* obj, QEvent* e)
{
    if (e->type() == QEvent::HoverEnter) {
        if (QWidget* w = qobject_cast<QWidget*>(obj)) {
            w->setProperty("hovered", true);
            w->update();
        }
    } else if (e->type() == QEvent::HoverLeave) {
        if (QWidget* w = qobject_cast<QWidget*>(obj)) {
            w->setProperty("hovered", false);
            w->update();
        }
    } else if (isVisible() && e->type() == QEvent::MouseButtonPress) {
        QMouseEvent* me = static_cast<QMouseEvent*>(e);
        QPoint globalPos = me->globalPos();
        if (!geometry().contains(globalPos)) {
            dismiss();
        }
    }
    return QWidget::eventFilter(obj, e);
}

void SubToolPanel::popup(const QPoint& anchorGlobalBottomCenter)
{
    buildButtons();

    // 计算弹出位置：向上展开，水平居中于锚点
    int x = anchorGlobalBottomCenter.x() - width() / 2;
    int endY = anchorGlobalBottomCenter.y() - height() - 6;
    int startY = anchorGlobalBottomCenter.y();

    move(x, startY);
    show();
    raise();

    m_group->stop();
    m_slideAnim->setStartValue(QPoint(x, startY));
    m_slideAnim->setEndValue(QPoint(x, endY));
    m_fadeAnim->setStartValue(0.0);
    m_fadeAnim->setEndValue(1.0);
    m_group->start();
}

void SubToolPanel::dismiss()
{
    m_group->stop();
    m_slideAnim->setStartValue(pos());
    m_slideAnim->setEndValue(QPoint(pos().x(), pos().y() + 15));
    m_fadeAnim->setStartValue(windowOpacity());
    m_fadeAnim->setEndValue(0.0);
    connect(m_group, &QParallelAnimationGroup::finished, this, [this]() {
        hide();
        disconnect(m_group, nullptr, this, nullptr);
    });
    m_group->start();
}

void SubToolPanel::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // 外阴影区域（软阴影效果）
    for (int i = 4; i >= 1; --i) {
        QPainterPath shadow;
        shadow.addRoundedRect(rect().adjusted(i+1, i+1, -(i+1), -(i+1)), 11, 11);
        p.fillPath(shadow, QColor(0, 0, 30, 8 * (5 - i)));
    }

    // 主背景：白色半透明渐变，圆角
    QPainterPath path;
    path.addRoundedRect(rect().adjusted(4, 4, -4, -4), 10, 10);

    QLinearGradient bgGrad(0, 0, 0, height());
    bgGrad.setColorAt(0, QColor(255, 255, 255, 252));
    bgGrad.setColorAt(1, QColor(248, 250, 255, 250));
    p.fillPath(path, bgGrad);

    // 边框：浅蓝灰色
    p.setPen(QPen(QColor(200, 210, 230, 180), 1.0));
    p.drawPath(path);

    // 顶部高光线（增加质感）
    QPainterPath topLine;
    topLine.addRoundedRect(rect().adjusted(5, 5, -5, -(height()-6)), 9, 9);
    p.setPen(QPen(QColor(255, 255, 255, 180), 1.0));
    p.drawPath(topLine);
}

// ============================================================
// ToolBar 实现 - 水平底部工具栏（参考图风格）
// ============================================================
ToolBar::ToolBar(QWidget* parent)
    : QWidget(parent)
    , m_currentTool("pen")
{
    setWindowFlags(Qt::FramelessWindowHint | Qt::Tool | Qt::WindowStaysOnTopHint);
    setAttribute(Qt::WA_TranslucentBackground);

    // 柔和投影效果
    QGraphicsDropShadowEffect* shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(24);
    shadow->setColor(QColor(0, 0, 0, 40));
    shadow->setOffset(0, 4);
    setGraphicsEffect(shadow);

    m_subPanel = new SubToolPanel();
    connect(m_subPanel, &SubToolPanel::toolSelected, this, &ToolBar::onSubToolSelected);

    // 笔宽面板 & 橡皮擦面板在 setupLayout 中创建（需要关联按钮位置）
    setupLayout();
}

ToolBar::~ToolBar()
{
    delete m_subPanel;
    delete m_eraserPanel;
    delete m_subPenWidthPanel;
    delete m_colorPanel;  // 删除颜色选择面板
}

void ToolBar::setupLayout()
{
    // 外层：给阴影留边距
    QHBoxLayout* outer = new QHBoxLayout(this);
    outer->setContentsMargins(16, 10, 16, 14);

    // 内层背景容器 - 胶囊形状（任务8：统一半透明风格）
    QWidget* bg = new QWidget(this);
    bg->setObjectName("toolbarBg");
    bg->setStyleSheet(R"(
        #toolbarBg {
            background: rgba(255, 255, 255, 240);
            border-radius: 24px;
            border: 1px solid rgba(200, 200, 220, 150);
        }
    )");
    outer->addWidget(bg);

    // 内层水平布局
    QHBoxLayout* hl = new QHBoxLayout(bg);
    hl->setContentsMargins(10, 6, 10, 6);
    hl->setSpacing(3);

    // ── 分隔线辅助函数 ─────────────────────────────────────
    auto addSep = [&]() {
        QWidget* sep = new QWidget(bg);
        sep->setFixedSize(1, 36);
        sep->setStyleSheet("background: rgba(226, 230, 234, 255);");
        hl->addWidget(sep);
    };

    // ── 撤销 / 重做 / 清空（放在一起，任务8）──────────────
    addMainButton("undo",  "↩", "撤销");
    addMainButton("redo",  "↪", "重做");
    addMainButton("clear", "🗑", "清空");

    addSep();

    // ── 画笔分类 + 颜色 + 笔宽（水平排列，笔宽点击弹出垂直菜单）──────
    {
        // 画笔分类按钮
        FlatButton* drawBtn = new FlatButton("drawing", "✏", "画笔", bg);
        drawBtn->setLabel("画笔");
        m_mainButtons["drawing"] = drawBtn;
        connect(drawBtn, &FlatButton::clicked, this, [this]() { onMainButtonClicked("drawing"); });
        hl->addWidget(drawBtn);

        // 颜色按钮（任务3：改为 FlatButton 上下布局，点击弹出颜色选择面板）
        m_colorBtn = new FlatButton("color", "🎨", "颜色", bg);
        m_colorBtn->setLabel("颜色");
        m_mainButtons["color"] = m_colorBtn;

        // 创建颜色选择弹出面板（任务1：垂直布局，与画笔等风格一致）
        m_colorPanel = new SubToolPanel();
        // 颜色列表改为垂直布局显示
        QList<QPair<QString,QString>> colorTools = {
            {"color_black",   "⚫ 黑"}, {"color_red",     "🔴 红"},
            {"color_orange",  "🟠 橙"}, {"color_yellow",  "🟡 黄"},
            {"color_green",   "🟢 绿"}, {"color_blue",    "🔵 蓝"},
            {"color_purple",  "🟣 紫"}, {"color_white",   "⚪ 白"}
        };
        m_colorPanel->setTools(colorTools);
        // 使用垂直布局（默认模式，不调用 setHorizontalLayout）
        connect(m_colorPanel, &SubToolPanel::toolSelected, this, [this](const QString& id) {
            // 解析颜色
            if (id.startsWith("color_")) {
                QString colorName = id.mid(6);
                QColor c;
                if (colorName == "black")   c = Qt::black;
                else if (colorName == "red")   c = Qt::red;
                else if (colorName == "orange") c = QColor(255,165,0);
                else if (colorName == "yellow") c = Qt::yellow;
                else if (colorName == "green") c = Qt::green;
                else if (colorName == "blue")  c = Qt::blue;
                else if (colorName == "purple") c = QColor(128,0,128);
                else if (colorName == "white")  c = Qt::white;
                else c = Qt::black;

                setCurrentColor(c);
                emit colorChanged(c);
                // 关闭面板
                m_colorPanel->hide();
            }
        });

        // 点击颜色按钮弹出颜色选择面板
        connect(m_colorBtn, &FlatButton::clicked, this, [this, bg]() {
            QPoint globalBtnCenter = m_colorBtn->mapToGlobal(
                QPoint(m_colorBtn->width() / 2, 0));
            m_colorPanel->popup(globalBtnCenter);
        });
        hl->addWidget(m_colorBtn);

        // 笔宽按钮（点击弹出垂直 SubToolPanel）
        FlatButton* widthBtn = new FlatButton("penwidth", "━", "笔宽", bg);
        widthBtn->setLabel("笔宽");
        m_mainButtons["penwidth"] = widthBtn;

        // 笔宽弹出面板（任务1：改为图标+文字格式）
        m_subPenWidthPanel = new SubToolPanel();
        QList<QPair<QString,QString>> penWidthTools = {
            {"pw_1",  "· 极细·1"},
            {"pw_3",  "– 细–3"},
            {"pw_6",  "— 中—6"},
            {"pw_12", "━ 粗━12"},
            {"pw_20", "█ 特粗20"}
        };
        m_subPenWidthPanel->setTools(penWidthTools);
        connect(m_subPenWidthPanel, &SubToolPanel::toolSelected, this, [this](const QString& id) {
            static const QMap<QString,int> pwMap = {
                {"pw_1",1},{"pw_3",3},{"pw_6",6},{"pw_12",12},{"pw_20",20}
            };
            int w = pwMap.value(id, 3);
            m_penWidth = w;
            for (int i = 0; i < 5; ++i) {
                if (kPenWidthSteps[i] == w) { m_penWidthStepIdx = i; break; }
            }
            if (m_widthSpin) m_widthSpin->setValue(w);
            emit penWidthChanged(w);
        });

        connect(widthBtn, &FlatButton::clicked, this, [this, widthBtn]() {
            QPoint anchor = widthBtn->mapToGlobal(QPoint(widthBtn->width() / 2, 0));
            m_subPenWidthPanel->popup(anchor);
        });
        hl->addWidget(widthBtn);

        // 隐藏的 SpinBox 保持接口兼容
        m_widthSpin = new QSpinBox(bg);
        m_widthSpin->setRange(1, 30);
        m_widthSpin->setValue(kPenWidthSteps[m_penWidthStepIdx]);
        m_widthSpin->setVisible(false);
    }

    addSep();

    // ── 橡皮擦（点击后弹出垂直大小面板，任务4）─────────────
    {
        FlatButton* eraserBtn = new FlatButton("eraser", "◯", "橡皮擦", bg);
        eraserBtn->setLabel("橡皮擦");
        m_mainButtons["eraser"] = eraserBtn;
        m_toolButtons["eraser"] = eraserBtn;

        // 创建橡皮擦大小浮动面板（3档，与文档视图标注橡皮擦一致）
        m_eraserPanel = new SubToolPanel();
        QList<QPair<QString,QString>> eraserSizes;
        static const char* eraserSizeLabels[3] = {"○ 小20px", "● 中40px", "⬤ 大60px"};
        static const char* eraserSizeIds[3]    = {"eraser_20","eraser_40","eraser_60"};
        for (int i = 0; i < 3; ++i) {
            eraserSizes.append({QString(eraserSizeIds[i]), QString(eraserSizeLabels[i])});
        }
        m_eraserPanel->setTools(eraserSizes);
        // 使用垂直布局（默认模式）
        connect(m_eraserPanel, &SubToolPanel::toolSelected, this, [this](const QString& id) {
            // 解析大小："eraser_XX" -> XX
            int sz = id.mid(7).toInt();
            if (sz > 0) {
                m_eraserSize = sz;
                if (m_eraserSizeSpin) m_eraserSizeSpin->setValue(sz);
                emit eraserSizeChanged(sz);
            }
        });

        // 隐藏的SpinBox保持接口兼容
        m_eraserSizeSpin = new QSpinBox(bg);
        m_eraserSizeSpin->setRange(5, 100);
        m_eraserSizeSpin->setValue(kEraserSteps[m_eraserStepIdx]);
        m_eraserSizeSpin->setVisible(false);

        connect(eraserBtn, &FlatButton::clicked, this, [this, eraserBtn]() {
            // 切换橡皮擦工具
            onMainButtonClicked("eraser");
            // 弹出大小面板：锚定在橡皮擦按钮正上方
            QPoint globalBtnCenter = eraserBtn->mapToGlobal(
                QPoint(eraserBtn->width() / 2, 0));
            m_eraserPanel->popup(globalBtnCenter);
        });

        hl->addWidget(eraserBtn);
    }

    addSep();

    // ── 形状分类 ───────────────────────────────────────────
    addMainButton("shapes", "□", "形状", false);

    addSep();

    // ── 工具分类（直尺/量角器/圆规/放大镜/遮罩，任务9）──────
    addMainButton("tools", "📏", "工具", false);

    addSep();

    // ── 选择 ────────────────────────────────────────────────
    addMainButton("select", "🖱", "选择");

    addSep();

    // ── 文字分类 ────────────────────────────────────────────
    addMainButton("textcat", "T", "文字", false);

    addSep();

    // ── 功能模式切换（白板/网页/桌面/文档 归为一类）──────
    // 分组容器：浅色背景圆角区域
    QWidget* modeGroup = new QWidget(bg);
    modeGroup->setStyleSheet(
        "QWidget {"
        "  background: rgba(66,133,244,18);"
        "  border-radius: 10px;"
        "  padding: 2px 4px;"
        "}"
    );
    QHBoxLayout* modeLayout = new QHBoxLayout(modeGroup);
    modeLayout->setContentsMargins(4, 2, 4, 2);
    modeLayout->setSpacing(2);

    auto addModeBtn = [&](const QString& id, const QString& icon, const QString& label, bool initialChecked) {
        FlatButton* btn = new FlatButton(id, icon, label, modeGroup, initialChecked);
        btn->setLabel(label);
        btn->setFixedSize(100, 46);
        modeLayout->addWidget(btn);
        m_mainButtons[id] = btn;
        m_toolButtons[id] = btn;  // 所有模式按钮都加入 m_toolButtons（供 setToolHighlight 使用）
        connect(btn, &FlatButton::clicked, this, [this, id]() { onMainButtonClicked(id); });
    };

    addModeBtn("whiteboard",  "🎨", "白板", true);   // 初始为 checked（白板模式）
    addModeBtn("webpage",     "🌐", "网页", false);
    addModeBtn("show_desktop", "🖥", "桌面", false);
    addModeBtn("open_file",  "📄", "文档", false);
    addModeBtn("courseware",  "🧪", "课件", false);

    hl->addWidget(modeGroup);
    addSep();

    // ── 缩放+背景按钮组（统一48×46尺寸）────────────────────────
    {
        QWidget* zoomBgPanel = new QWidget(bg);
        zoomBgPanel->setStyleSheet("background: transparent;");
        QHBoxLayout* zl = new QHBoxLayout(zoomBgPanel);
        zl->setContentsMargins(0, 0, 0, 0);
        zl->setSpacing(1);

        // 缩放按钮
        QStringList zoomInfos = {"zoom_in,+,放大", "zoom_out,−,缩小", "zoom_reset,⇲,重置"};
        for (const QString& info : zoomInfos) {
            QStringList parts = info.split(",");
            QString id = parts[0];
            QString icon = parts[1];
            QString label = parts[2];

            FlatButton* btn = new FlatButton(id, icon, label, bg);
            btn->setLabel(label);
            btn->setFixedSize(48, 46);  // 统一尺寸
            m_mainButtons[id] = btn;

            if (id == "zoom_in") {
                connect(btn, &FlatButton::clicked, this, &ToolBar::zoomInRequested);
            } else if (id == "zoom_out") {
                connect(btn, &FlatButton::clicked, this, &ToolBar::zoomOutRequested);
            } else if (id == "zoom_reset") {
                connect(btn, &FlatButton::clicked, this, &ToolBar::zoomResetRequested);
            }
            zl->addWidget(btn);
        }

        // 背景按钮
        FlatButton* bgBtn = new FlatButton("background", "▦", "背景", bg);
        bgBtn->setLabel("背景");
        bgBtn->setFixedSize(48, 46);
        bgBtn->setToolTip("背景样式");
        m_mainButtons["background"] = bgBtn;
        zl->addWidget(bgBtn);

        // 背景菜单
        QMenu* bgMenu = new QMenu(bg);
        bgMenu->setStyleSheet(R"(
            QMenu {
                background: rgba(255, 255, 255, 252);
                border: 1px solid rgba(226, 230, 234, 200);
                border-radius: 8px;
                padding: 4px;
            }
            QMenu::item {
                padding: 6px 24px 6px 12px;
                font-size: 12px;
                font-family: Microsoft YaHei UI;
                color: #333;
            }
            QMenu::item:selected {
                background: rgba(232, 240, 254, 200);
                color: #1976d2;
            }
        )");

        static const QList<QPair<QString,int>> bgOptions = {
            {"米字格", 0}, {"网格", 1}, {"点阵", 2},
            {"黑板", 3}, {"暗格", 4}, {"黑横线", 5}, {"浅灰", 6},
            {"纯白", 7}
        };
        for (const auto& opt : bgOptions) {
            QAction* a = bgMenu->addAction(opt.first);
            a->setData(opt.second);
            connect(a, &QAction::triggered, this, [this, a]() {
                emit backgroundStyleChanged(a->data().toInt());
            });
        }

        connect(bgBtn, &FlatButton::clicked, this, [bgBtn, bgMenu]() {
            QPoint pos = bgBtn->mapToGlobal(QPoint(0, -bgMenu->sizeHint().height() - 6));
            bgMenu->popup(pos);
        });

        hl->addWidget(zoomBgPanel);
    }

    addSep();

    // ── 白板菜单按钮 ───────────────────────────────────────
    FlatButton* menuBtn = addMainButton("menu", "☰", "更多", true);
    if (menuBtn) {
        QMenu* wbMenu = new QMenu();
        wbMenu->setStyleSheet(R"(
            QMenu {
                background: rgba(255, 255, 255, 252);
                border: 1px solid rgba(226, 230, 234, 200);
                border-radius: 8px;
                padding: 4px;
            }
            QMenu::item {
                padding: 6px 24px 6px 12px;
                font-size: 12px;
                font-family: Microsoft YaHei UI;
                color: #333;
            }
            QMenu::item:selected {
                background: rgba(232, 240, 254, 200);
                color: #1976d2;
            }
            QMenu::separator {
                height: 1px;
                background: rgba(226, 230, 234, 150);
                margin: 4px 8px;
            }
        )");

        // 文件子菜单
        QMenu* fileSub = wbMenu->addMenu("📁 文件");
        {
            QAction* a = fileSub->addAction("🆕 新建白板");
            a->setData("new");
            connect(a, &QAction::triggered, this, [this, a]() { emit menuAction(a->data().toString()); });
        }
        {
            QAction* a = fileSub->addAction("📄 打开文档");
            a->setData("open_doc");
            connect(a, &QAction::triggered, this, [this, a]() { emit menuAction(a->data().toString()); });
        }
        {
            QAction* a = fileSub->addAction("💾 保存");
            a->setData("save");
            connect(a, &QAction::triggered, this, [this, a]() { emit menuAction(a->data().toString()); });
        }
        fileSub->addSeparator();
        {
            QAction* a = fileSub->addAction("📤 导出...");
            a->setData("export");
            connect(a, &QAction::triggered, this, [this, a]() { emit menuAction(a->data().toString()); });
        }
        // 已删除打开选项；任务7：已删除退出选项

        wbMenu->addSeparator();

        // 截图
        {
            QAction* a = wbMenu->addAction("📷 截图");
            a->setData("screenshot");
            connect(a, &QAction::triggered, this, [this, a]() { emit menuAction(a->data().toString()); });
        }

        // 录屏：任务8 直接显示录屏操作窗口，删除子菜单
        {
            QAction* a = wbMenu->addAction("🎬 录屏");
            a->setData("recording_direct");
            connect(a, &QAction::triggered, this, [this, a]() { emit menuAction(a->data().toString()); });
        }

        wbMenu->addSeparator();

        // 视图（已移除缩放选项）
        QMenu* viewSub = wbMenu->addMenu("👁 视图");
        {
            QAction* a = viewSub->addAction("⊞ 适合窗口");
            a->setData("fit_window");
            connect(a, &QAction::triggered, this, [this, a]() { emit menuAction(a->data().toString()); });
        }
        {
            QAction* a = viewSub->addAction("⛶ 全屏");
            a->setData("fullscreen");
            connect(a, &QAction::triggered, this, [this, a]() { emit menuAction(a->data().toString()); });
        }
        {
            QAction* a = viewSub->addAction("🖵 演示模式");
            a->setData("presentation");
            connect(a, &QAction::triggered, this, [this, a]() { emit menuAction(a->data().toString()); });
        }
        wbMenu->addSeparator();
        {
            QAction* a = viewSub->addAction("📚 图层面板");
            a->setData("layer_panel");
            connect(a, &QAction::triggered, this, [this, a]() { emit menuAction(a->data().toString()); });
        }
        {
            QAction* a = viewSub->addAction("📝 书法字帖面板");
            a->setData("calligraphy_panel");
            connect(a, &QAction::triggered, this, [this, a]() { emit menuAction(a->data().toString()); });
        }
        {
            QAction* a = viewSub->addAction("🖌 毛笔书法");
            a->setData("ougishi_panel");
            connect(a, &QAction::triggered, this, [this, a]() { emit menuAction(a->data().toString()); });
        }

        wbMenu->addSeparator();

        // 设置
        {
            QAction* a = wbMenu->addAction("⚙ 设置");
            a->setData("settings");
            connect(a, &QAction::triggered, this, [this, a]() { emit menuAction(a->data().toString()); });
        }

        wbMenu->addSeparator();

        // 系统操作
        {
            QAction* a = wbMenu->addAction("🗑 隐藏白板");
            a->setData("hide_whiteboard");
            connect(a, &QAction::triggered, this, [this, a]() { emit menuAction(a->data().toString()); });
        }
        {
            QAction* a = wbMenu->addAction("💤 休眠");
            a->setData("sleep");
            connect(a, &QAction::triggered, this, [this, a]() { emit menuAction(a->data().toString()); });
        }
        {
            QAction* a = wbMenu->addAction("❌ 退出白板");
            a->setData("quit");
            connect(a, &QAction::triggered, this, [this, a]() { emit menuAction(a->data().toString()); });
        }

        wbMenu->addSeparator();

        // 关于
        {
            QAction* a = wbMenu->addAction("ℹ 关于");
            a->setData("about");
            connect(a, &QAction::triggered, this, [this, a]() { emit menuAction(a->data().toString()); });
        }

        menuBtn->setClickHandler([menuBtn, wbMenu]() {
            // 菜单位置：按钮上方弹出，不遮挡工具栏
            QPoint pos = menuBtn->mapToGlobal(QPoint(menuBtn->width() / 2, 0));
            pos.ry() -= wbMenu->sizeHint().height();
            // 确保菜单在屏幕范围内
            if (pos.y() < 0) {
                pos = menuBtn->mapToGlobal(QPoint(menuBtn->width() / 2, menuBtn->height()));
            }
            wbMenu->popup(pos);
        });
    }
}

FlatButton* ToolBar::addMainButton(const QString& id, const QString& icon,
                                   const QString& label, bool isTool)
{
    // 找到内层布局
    QWidget* bg = findChild<QWidget*>("toolbarBg");
    QHBoxLayout* hl = bg ? qobject_cast<QHBoxLayout*>(bg->layout()) : nullptr;
    if (!hl) return nullptr;

    FlatButton* btn = new FlatButton(id, icon, label, bg);
    btn->setLabel(label);
    hl->addWidget(btn);
    m_mainButtons[id] = btn;

    if (isTool) {
        // 直接工具：点击即选中
        m_toolButtons[id] = btn;
        connect(btn, &FlatButton::clicked, this, [this, id]() {
            onMainButtonClicked(id);
        });
    } else {
        // 分类按钮：点击展开子面板
        connect(btn, &FlatButton::clicked, this, [this, id]() {
            onMainButtonClicked(id);
        });
    }
    return btn;
}

void ToolBar::onMainButtonClicked(const QString& id)
{
    // 定义分类 -> 子工具映射（任务1：统一使用图标+文字格式）
    static const QMap<QString, QList<QPair<QString,QString>>> categoryTools = {
        {"drawing", {
            {"pen",       "✏ 钢笔"},
            {"brush",     "🖌 毛笔"},
            {"highlight", "🖍 荧光笔"}
        }},
        {"shapes", {
            {"shape_line",     "— 直线"},
            {"shape_rect",     "□ 矩形"},
            {"shape_ellipse",  "○ 椭圆"},
            {"shape_triangle", "△ 三角形"},
            {"shape_diamond",  "◇ 菱形"},
            {"shape_star",     "★ 星形"},
            {"shape_arrow",    "→ 箭头"},
            {"shape_cloud",    "☁ 云朵"},
            {"shape_heart",    "♥ 心形"},
            {"shape_cross",    "+ 十字"}
        }},
        {"tools", {
            {"ruler",          "📏 直尺"},
            {"triangle_ruler", "△ 三角尺"},
            {"protractor",     "📐 量角器"},
            {"compass",        "⭕ 圆规"},
            {"magnifier",      "🔍 放大镜"},
            {"mask",           "🎯 遮罩"}
        }},
        {"textcat", {
            {"text",        "T 文字"},
            {"calligraphy", "📝 书法"}
        }}
    };

    if (categoryTools.contains(id)) {
        // 是分类按钮
        FlatButton* btn = m_mainButtons.value(id, nullptr);
        if (!btn) return;

        if (m_subPanel->isVisible() && m_activeCategoryId == id) {
            // 再次点击同一分类 -> 收起
            m_subPanel->dismiss();
            m_activeCategoryId.clear();
            btn->setChecked(false);
            return;
        }

        // 取消其他分类高亮
        for (auto& b : m_mainButtons) b->setChecked(false);
        btn->setChecked(true);
        m_activeCategoryId = id;

        // 更新子工具列表
        m_subPanel->setTools(categoryTools[id]);

        // 弹出位置：按钮的底部中心
        QPoint globalBtnCenter = btn->mapToGlobal(
            QPoint(btn->width() / 2, 0)
        );
        m_subPanel->popup(globalBtnCenter);

    } else {
        // 直接工具按钮
        if (m_subPanel->isVisible()) {
            m_subPanel->dismiss();
            m_activeCategoryId.clear();
        }
        // open_file 改为切换到文档视图（不弹对话框）
        if (id == "open_file") {
            emit menuAction("switch_document");
            return;
        }
        if (id == "show_desktop") {
            emit menuAction("show_desktop");
            return;
        }
        if (id == "courseware") {
            emit menuAction("courseware");
            return;
        }
        m_currentTool = id;
        setToolHighlight(id);
        emit toolSelected(id);
    }
}

void ToolBar::onSubToolSelected(const QString& toolName)
{
    m_currentTool = toolName;

    // 清除所有主按钮高亮，只保留当前活跃分类
    for (auto it = m_mainButtons.begin(); it != m_mainButtons.end(); ++it) {
        if (it.key() != m_activeCategoryId) {
            it.value()->setChecked(false);
        }
    }

    emit toolSelected(toolName);
}

void ToolBar::setToolHighlight(const QString& tool)
{
    // 清除所有主按钮
    for (auto it = m_mainButtons.begin(); it != m_mainButtons.end(); ++it) {
        it.value()->setChecked(false);
    }

    // 高亮对应的直接工具按钮
    if (m_mainButtons.contains(tool)) {
        m_mainButtons[tool]->setChecked(true);
    }
}

QWidget* ToolBar::getToolButton(const QString& tool)
{
    return m_mainButtons.value(tool, nullptr);
}

// 设置模式按钮选中状态（白板/网页/文档/桌面互斥）
void ToolBar::setModeButtonChecked(const QString& id, bool checked)
{
    if (m_mainButtons.contains(id)) {
        FlatButton* btn = m_mainButtons[id];
        if (btn) {
            btn->setChecked(checked);
        }
    }
}

void ToolBar::positionAtScreenBottom()
{
    QScreen* screen = QApplication::primaryScreen();
    if (!screen) return;
    QRect screenGeom = screen->availableGeometry();

    adjustSize();
    int x = screenGeom.x() + (screenGeom.width() - width()) / 2;
    int y = screenGeom.y() + screenGeom.height() - height() - 16;
    move(x, y);
}

void ToolBar::collapseSubPanel()
{
    if (m_subPanel && m_subPanel->isVisible()) {
        m_subPanel->dismiss();
    }
    m_activeCategoryId.clear();
}

// ============================================================
// 拖拽移动
// ============================================================
void ToolBar::mousePressEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton) {
        m_dragging = true;
        m_dragStart = e->globalPos();
        m_winStart  = pos();
        e->accept();
    }
}

void ToolBar::mouseMoveEvent(QMouseEvent* e)
{
    if (m_dragging && (e->buttons() & Qt::LeftButton)) {
        move(m_winStart + (e->globalPos() - m_dragStart));
        e->accept();
    }
}

void ToolBar::mouseReleaseEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton) {
        m_dragging = false;
        e->accept();
    }
}

bool ToolBar::eventFilter(QObject* obj, QEvent* e)
{
    // 颜色按钮已改为 FlatButton + 弹出面板，移除旧的对话框处理
    return QWidget::eventFilter(obj, e);
}

void ToolBar::setCurrentColor(const QColor& color)
{
    m_currentColor = color;
    // 颜色按钮改为 FlatButton，背景颜色通过更新 tooltip 显示
    if (m_colorBtn) {
        m_colorBtn->setToolTip(QString("颜色: %1\n点击选择更多颜色").arg(color.name()));
    }
}

void ToolBar::setEraserSize(int size)
{
    m_eraserSize = size;
    if (m_eraserSizeSpin) {
        m_eraserSizeSpin->setValue(size);
    }
    // 同步梯度档位（m_eraserBtns 在新版中已废弃，仅更新档位索引）
    // 3档：{20, 40, 60}
    int bestIdx = 0;
    int bestDiff = qAbs(kEraserSteps[0] - size);
    for (int i = 1; i < 3; ++i) {
        int diff = qAbs(kEraserSteps[i] - size);
        if (diff < bestDiff) { bestDiff = diff; bestIdx = i; }
    }
    m_eraserStepIdx = bestIdx;
    // m_eraserBtns 已不再使用，无需更新
}

void ToolBar::updateRecordingState(int state)
{
    // 录屏控制已移至主菜单，此函数保留为空（接口兼容）
    Q_UNUSED(state);
}

void ToolBar::updateRecordingTime(const QString& timeStr)
{
    // 录屏控制已移至主菜单，此函数保留为空（接口兼容）
    Q_UNUSED(timeStr);
}

// ── 语言切换：重新翻译工具栏按钮标签 ────────────────────────────────────
void ToolBar::retranslateUi()
{
    // id -> 翻译后的 label（源文本是中文，Qt 翻译器负责转换）
    static const QList<QPair<QString,const char*>> kLabels = {
        {"undo",        QT_TR_NOOP("撤销")},
        {"redo",        QT_TR_NOOP("重做")},
        {"clear",       QT_TR_NOOP("清空")},
        {"drawing",     QT_TR_NOOP("画笔")},
        {"color",       QT_TR_NOOP("颜色")},
        {"eraser",      QT_TR_NOOP("橡皮擦")},
        {"shapes",      QT_TR_NOOP("形状")},
        {"tools",       QT_TR_NOOP("工具")},
        {"select",      QT_TR_NOOP("选择")},
        {"textcat",     QT_TR_NOOP("文字")},
        {"whiteboard",  QT_TR_NOOP("白板")},
        {"webpage",     QT_TR_NOOP("网页")},
        {"show_desktop",QT_TR_NOOP("桌面")},
        {"open_file",   QT_TR_NOOP("文档")},
        {"courseware",  QT_TR_NOOP("课件")},
        {"zoom_in",     QT_TR_NOOP("放大")},
        {"zoom_out",    QT_TR_NOOP("缩小")},
        {"zoom_reset",  QT_TR_NOOP("重置")},
        {"background",  QT_TR_NOOP("背景")},
        {"menu",        QT_TR_NOOP("更多")},
        {"screenshot",  QT_TR_NOOP("截图")},
        {"fullscreen",  QT_TR_NOOP("全屏")},
    };

    for (const auto& kv : kLabels) {
        FlatButton* btn = m_mainButtons.value(kv.first, nullptr);
        if (btn) {
            btn->setLabel(tr(kv.second));
            btn->update();
        }
    }
}

void ToolBar::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QWidget::changeEvent(event);
}

