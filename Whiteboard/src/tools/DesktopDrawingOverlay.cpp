#include "DesktopDrawingOverlay.h"
#include <QApplication>
#include <QScreen>
#include <QPainter>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QShowEvent>
#include <QTimer>
#include <QDateTime>
#include <QFont>
#include <QLineEdit>

// ============================================================
// 形状绘制辅助函数
// ============================================================
static void drawShape(QPainter& p, const QRectF& rect, ShapeType shape)
{
    switch (shape) {
    case Shape_Rectangle:
        p.drawRect(rect);
        break;
    case Shape_RoundRect:
        p.drawRoundedRect(rect, 15, 15);
        break;
    case Shape_Ellipse:
        p.drawEllipse(rect);
        break;
    case Shape_Triangle:
        {
            QPainterPath path;
            path.moveTo(rect.center().x(), rect.top());
            path.lineTo(rect.bottomLeft());
            path.lineTo(rect.bottomRight());
            path.closeSubpath();
            p.drawPath(path);
        }
        break;
    case Shape_RightTriangle:
        {
            QPainterPath path;
            path.moveTo(rect.left(), rect.top());
            path.lineTo(rect.right(), rect.bottom());
            path.lineTo(rect.left(), rect.bottom());
            path.closeSubpath();
            p.drawPath(path);
        }
        break;
    case Shape_Diamond:
        {
            QPainterPath path;
            path.moveTo(rect.center().x(), rect.top());
            path.lineTo(rect.right(), rect.center().y());
            path.lineTo(rect.center().x(), rect.bottom());
            path.lineTo(rect.left(), rect.center().y());
            path.closeSubpath();
            p.drawPath(path);
        }
        break;
    case Shape_Pentagon:
        {
            QPainterPath path;
            QPointF center = rect.center();
            qreal r = qMin(rect.width(), rect.height()) / 2;
            for (int i = 0; i < 5; ++i) {
                qreal angle = -3.14159/2 + i * 2 * 3.14159 / 5;
                QPointF pt(center.x() + r * cos(angle), center.y() + r * sin(angle));
                if (i == 0) path.moveTo(pt);
                else path.lineTo(pt);
            }
            path.closeSubpath();
            p.drawPath(path);
        }
        break;
    case Shape_Hexagon:
        {
            QPainterPath path;
            QPointF center = rect.center();
            qreal r = qMin(rect.width(), rect.height()) / 2;
            for (int i = 0; i < 6; ++i) {
                qreal angle = -3.14159/2 + i * 2 * 3.14159 / 6;
                QPointF pt(center.x() + r * cos(angle), center.y() + r * sin(angle));
                if (i == 0) path.moveTo(pt);
                else path.lineTo(pt);
            }
            path.closeSubpath();
            p.drawPath(path);
        }
        break;
    case Shape_Star5:
        {
            QPainterPath path;
            QPointF center = rect.center();
            qreal r = qMin(rect.width(), rect.height()) / 2;
            for (int i = 0; i < 10; ++i) {
                qreal angle = -3.14159/2 + i * 3.14159 / 5;
                qreal radius = (i % 2 == 0) ? r : r * 0.4;
                QPointF pt(center.x() + radius * cos(angle), center.y() + radius * sin(angle));
                if (i == 0) path.moveTo(pt);
                else path.lineTo(pt);
            }
            path.closeSubpath();
            p.drawPath(path);
        }
        break;
    case Shape_Arrow:
        {
            QPointF start(rect.left(), rect.center().y());
            QPointF end(rect.right(), rect.center().y());
            p.drawLine(start, end);
            // 箭头
            qreal arrowSize = 15;
            QPointF tip = end;
            qreal angle = atan2(tip.y() - start.y(), tip.x() - start.x());
            QPointF arrowP1(tip.x() - arrowSize * cos(angle - 3.14159/4),
                           tip.y() - arrowSize * sin(angle - 3.14159/4));
            QPointF arrowP2(tip.x() - arrowSize * cos(angle + 3.14159/4),
                           tip.y() - arrowSize * sin(angle + 3.14159/4));
            p.drawLine(tip, arrowP1);
            p.drawLine(tip, arrowP2);
        }
        break;
    case Shape_DoubleArrow:
        {
            // 双向箭头：两个方向都有箭头
            QPointF center = rect.center();
            qreal arrowSize = 15;
            // 画线
            p.drawLine(rect.left(), center.y(), rect.right(), center.y());
            // 左箭头
            qreal angle1 = 3.14159/4;
            p.drawLine(rect.left(), center.y(),
                      rect.left() + arrowSize * cos(angle1), center.y() + arrowSize * sin(angle1));
            p.drawLine(rect.left(), center.y(),
                      rect.left() + arrowSize * cos(angle1), center.y() - arrowSize * sin(angle1));
            // 右箭头
            qreal angle2 = -3.14159/4;
            p.drawLine(rect.right(), center.y(),
                      rect.right() + arrowSize * cos(angle2), center.y() + arrowSize * sin(angle2));
            p.drawLine(rect.right(), center.y(),
                      rect.right() + arrowSize * cos(angle2), center.y() - arrowSize * sin(angle2));
        }
        break;
    case Shape_Cloud:
        {
            // 简化云朵形状
            QPainterPath path;
            QRectF r = rect;
            path.addEllipse(r.left() + r.width()*0.2, r.top(), r.width()*0.3, r.height()*0.6);
            path.addEllipse(r.left() + r.width()*0.4, r.top() - r.height()*0.1, r.width()*0.35, r.height()*0.7);
            path.addEllipse(r.left() + r.width()*0.6, r.top(), r.width()*0.3, r.height()*0.6);
            p.drawPath(path);
        }
        break;
    case Shape_Heart:
        {
            // 心形
            QPainterPath path;
            QRectF r = rect;
            qreal x = r.center().x();
            qreal y = r.center().y();
            qreal w = r.width();
            qreal h = r.height();
            path.moveTo(x, y + h*0.3);
            path.cubicTo(x - w*0.5, y - h*0.3, x - w*0.1, y - h*0.5, x, y - h*0.2);
            path.cubicTo(x + w*0.1, y - h*0.5, x + w*0.5, y - h*0.3, x, y + h*0.3);
            p.drawPath(path);
        }
        break;
    case Shape_Cross:
        {
            // 十字
            qreal w = rect.width() * 0.25;
            QPointF c = rect.center();
            p.drawLine(c.x() - w, c.y(), c.x() + w, c.y());
            p.drawLine(c.x(), rect.top(), c.x(), rect.bottom());
        }
        break;
    case Shape_Line:
    default:
        p.drawLine(rect.topLeft(), rect.bottomRight());
        break;
    }
}

// ============================================================
// DesktopDrawingOverlay - 桌面绘制覆盖层
// 支持画笔、橡皮擦、形状、文本等工具直接在桌面上绘制
// ============================================================
DesktopDrawingOverlay::DesktopDrawingOverlay(QWidget* parent)
    : QWidget(parent,
              Qt::FramelessWindowHint
              | Qt::WindowStaysOnTopHint
              | Qt::Tool
              | Qt::WindowDoesNotAcceptFocus)  // 不抢夺焦点，FloatingToolBar 保持可用
    , m_penColor(Qt::red)
    , m_penWidth(3.0)
    , m_isDrawing(false)
{
    // 真正透明背景：不截取桌面，让底层桌面直接透出
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    // 不接受焦点，保证 FloatingToolBar 等窗口可以正常交互
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    setFocusPolicy(Qt::NoFocus);

    // 全屏显示：与主屏同尺寸
    QScreen* screen = QApplication::primaryScreen();
    if (screen) {
        setFixedSize(screen->size());
    }
    move(0, 0);
    setCursor(Qt::CrossCursor);
    raise();
}

// 工具类型切换：切换到文字工具时允许子控件接收焦点
void DesktopDrawingOverlay::setToolType(DesktopToolType type)
{
    // 切换工具时，如果有未提交的文本输入，先提交
    if (m_toolType == DesktopToolType::Text && type != DesktopToolType::Text) {
        commitTextInput();
    }

    m_toolType = type;

    // 文字工具：去掉 WindowDoesNotAcceptFocus，让 QLineEdit 能真正获得输入焦点
    // 其他工具：恢复 WindowDoesNotAcceptFocus，不与 FloatingToolBar 抢焦点
    Qt::WindowFlags baseFlags = Qt::FramelessWindowHint
                                | Qt::WindowStaysOnTopHint
                                | Qt::Tool;
    if (type == DesktopToolType::Text) {
        setWindowFlags(baseFlags);                          // 不带 WindowDoesNotAcceptFocus
        setAttribute(Qt::WA_ShowWithoutActivating, false);
        setFocusPolicy(Qt::ClickFocus);
    } else {
        setWindowFlags(baseFlags | Qt::WindowDoesNotAcceptFocus);
        setAttribute(Qt::WA_ShowWithoutActivating, true);
        setFocusPolicy(Qt::NoFocus);
    }
    // 重新设置 flags 后需要重新 show 使其生效（保持可见）
    if (isVisible()) {
        show();
        raise();
    }
}

// 自定义全屏显示方法（不激活窗口，FloatingToolBar 保持可用）
void DesktopDrawingOverlay::showFullScreen()
{
    // 不使用 QWidget::showFullScreen()，改为普通 show
    // 以避免激活此窗口、抢走 FloatingToolBar 的焦点
    QScreen* screen = QApplication::primaryScreen();
    if (screen) {
        // ★ 使用 availableGeometry 排除任务栏/系统托盘区域，
        //    不再覆盖整个屏幕导致任务栏被遮挡
        setGeometry(screen->availableGeometry());
    }
    QWidget::show();
    raise();
    // 不调用 activateWindow() / setFocus()，保持 FloatingToolBar 可交互
}

DesktopDrawingOverlay::~DesktopDrawingOverlay()
{
}

void DesktopDrawingOverlay::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    // 透明背景：实际桌面直接透出，只绘制绘制内容
    // 轻微半透明涂层（让用户知道绘制覆盖层已激活）
    p.fillRect(rect(), QColor(0, 0, 0, 8));
    
    // 绘制历史路径（画笔/橡皮擦）
    for (int i = 0; i < m_paths.size(); ++i) {
        if (m_pathTypes.at(i) == DesktopToolType::Pen) {
            QPen pen(m_pathColors.at(i), m_pathWidths.at(i),
                     Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            p.setPen(pen);
            p.drawPath(m_paths.at(i));
        } else if (m_pathTypes.at(i) == DesktopToolType::Eraser) {
            // 橡皮擦历史：透明清除
            p.setCompositionMode(QPainter::CompositionMode_Clear);
            QPen erasePen(Qt::transparent, m_pathWidths.at(i),
                          Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            p.setPen(erasePen);
            p.drawPath(m_paths.at(i));
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        }
    }
    
    // 绘制历史形状
    for (int i = 0; i < m_shapeRects.size(); ++i) {
        QPen pen(m_shapeColors.at(i), m_shapeWidths.at(i));
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        
        QRectF rect = m_shapeRects.at(i);
        ShapeType shape = m_shapeTypes.at(i);
        
        // 绘制各种形状
        drawShape(p, rect, shape);
    }
    
    // 绘制历史文本
    for (int i = 0; i < m_textPoints.size(); ++i) {
        QFont font = p.font();
        font.setFamily("Microsoft YaHei");
        font.setPixelSize(24);
        p.setFont(font);
        p.setPen(m_textColors.at(i));
        p.drawText(m_textPoints.at(i), m_texts.at(i));
    }
    
    // 绘制当前正在绘制的路径（画笔/橡皮擦）
    if (m_isDrawing && !m_currentPath.isEmpty() &&
        (m_toolType == DesktopToolType::Pen || m_toolType == DesktopToolType::Eraser)) {
        if (m_toolType == DesktopToolType::Eraser) {
            // 橡皮擦：透明清除
            p.setCompositionMode(QPainter::CompositionMode_Clear);
            QPen erasePen(Qt::transparent, m_penWidth,
                          Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            p.setPen(erasePen);
            p.drawPath(m_currentPath);
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        } else {
            QPen pen(m_penColor, m_penWidth,
                     Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            p.setPen(pen);
            p.drawPath(m_currentPath);
        }
    }
    
    // 绘制当前正在绘制的形状预览
    if (m_isDrawing && (m_toolType == DesktopToolType::Shape)) {
        QPen pen(m_penColor, m_penWidth);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        
        QRectF rect = QRectF(m_startPoint, m_currentPoint).normalized();
        // 使用统一的形状绘制函数
        drawShape(p, rect, m_shapeType);
    }
    
    // 绘制橡皮擦光标预览
    if (m_toolType == DesktopToolType::Eraser && !m_isDrawing) {
        drawEraserPreview(p);
    }

    // ── 任务11 任务1：桌面模式首次显示操作提示 ────────────────
    if (m_showDesktopHint && m_desktopPersistMode) {
        // 半透明毛玻璃提示卡片
        p.setRenderHint(QPainter::Antialiasing, false);
        QRect hintBg(0, 0, 520, 90);
        hintBg.moveCenter(rect().center());
        hintBg.moveTop(rect().center().y() - 120);

        // 背景
        p.fillRect(hintBg, QColor(30, 30, 30, 200));

        // 标题
        QFont titleFont("Microsoft YaHei", 15, QFont::Bold);
        p.setFont(titleFont);
        p.setPen(Qt::white);
        p.drawText(hintBg.adjusted(20, 12, -20, -50), Qt::AlignLeft | Qt::AlignVCenter,
                    "🖥  桌面标注模式");

        // 操作说明
        QFont descFont("Microsoft YaHei", 12);
        p.setFont(descFont);
        p.setPen(QColor(200, 200, 200));
        p.drawText(hintBg.adjusted(20, 40, -20, -10), Qt::AlignLeft | Qt::AlignVCenter,
                    "点击左侧工具 → 直接在桌面绘制  |  ESC 退出桌面模式");

        m_showDesktopHint = false;  // 只显示一次
    }
}

void DesktopDrawingOverlay::drawEraserPreview(QPainter& painter)
{
    // 绘制橡皮擦光标
    QPoint mousePos = QCursor::pos();
    QPen pen(Qt::gray, 1);
    pen.setStyle(Qt::DashLine);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(mousePos, (int)m_penWidth, (int)m_penWidth);
}

// ============================================================
// 穿透检测：鼠标是否在 passthroughWidgets 区域内
// ============================================================
bool DesktopDrawingOverlay::isInPassthroughArea(const QPoint& globalPos) const
{
    for (QWidget* w : m_passthroughWidgets) {
        if (!w || !w->isVisible()) continue;
        QRect wRect = w->frameGeometry();  // global geometry
        if (wRect.contains(globalPos)) return true;
    }
    return false;
}

void DesktopDrawingOverlay::mousePressEvent(QMouseEvent* event)
{
    // 若鼠标在 FloatingToolBar 等穿透区域内，转发事件给对应 widget
    if (isInPassthroughArea(event->globalPos())) {
        for (QWidget* w : m_passthroughWidgets) {
            if (!w || !w->isVisible()) continue;
            QRect wRect = w->frameGeometry();
            if (wRect.contains(event->globalPos())) {
                QPoint localPos = w->mapFromGlobal(event->globalPos());
                QMouseEvent fwdEvent(event->type(), localPos, event->globalPos(),
                                     event->button(), event->buttons(), event->modifiers());
                QApplication::sendEvent(w, &fwdEvent);
                event->accept();
                return;
            }
        }
        event->accept();
        return;
    }

    // ── 任务11 任务3：文字输入时，鼠标点击 FloatingToolBar 区域也要转发 ──
    // 文字输入激活时，若点击穿透区域，直接转发而不触发文字输入
    if (m_textInput && m_textInput->isVisible()) {
        // 文字工具激活时，鼠标点击任何位置都先检查是否在穿透区域
        // 若在穿透区域则转发，不启动文字输入
        if (isInPassthroughArea(event->globalPos())) {
            for (QWidget* w : m_passthroughWidgets) {
                if (!w || !w->isVisible()) continue;
                QRect wRect = w->frameGeometry();
                if (wRect.contains(event->globalPos())) {
                    QPoint localPos = w->mapFromGlobal(event->globalPos());
                    QMouseEvent fwdEvent(event->type(), localPos, event->globalPos(),
                                         event->button(), event->buttons(), event->modifiers());
                    QApplication::sendEvent(w, &fwdEvent);
                    event->accept();
                    return;
                }
            }
            event->accept();
            return;
        }
    }

    if (event->button() == Qt::LeftButton) {
        m_isDrawing = true;
        m_startPoint = event->pos();
        m_currentPoint = event->pos();
        
        if (m_toolType == DesktopToolType::Pen || m_toolType == DesktopToolType::Eraser) {
            m_lastPoint = event->pos();
            m_currentPath = QPainterPath();
            m_currentPath.moveTo(m_lastPoint);
        }
        update();
    }
}

void DesktopDrawingOverlay::mouseMoveEvent(QMouseEvent* event)
{
    // 若鼠标在穿透区域内，转发事件，并显示可点击光标
    if (isInPassthroughArea(event->globalPos())) {
        bool forwarded = false;
        for (QWidget* w : m_passthroughWidgets) {
            if (!w || !w->isVisible()) continue;
            QRect wRect = w->frameGeometry();
            if (wRect.contains(event->globalPos())) {
                // 将事件转发到对应穿透窗口，让该窗口可以正常处理悬停/点击
                QPoint localPos = w->mapFromGlobal(event->globalPos());
                QMouseEvent fwdEvent(event->type(), localPos, event->globalPos(),
                                     event->button(), event->buttons(), event->modifiers());
                QApplication::sendEvent(w, &fwdEvent);
                forwarded = true;
                break;
            }
        }
        if (m_isDrawing) {
            m_isDrawing = false;  // 鼠标移入穿透区则中断绘制
        }
        // 移入工具栏区域时显示箭头光标（可点击）
        // 任务10 任务4：桌面文字输入时，鼠标移到 FloatingToolBar 上变手型
        if (forwarded) {
            // 已转发到目标窗口（FloatingToolBar），设置手型光标
            if (cursor().shape() != Qt::PointingHandCursor) {
                setCursor(Qt::PointingHandCursor);
            }
        } else {
            // 在穿透区域但未转发（可能在边缘），设为普通箭头
            if (cursor().shape() != Qt::ArrowCursor) {
                setCursor(Qt::ArrowCursor);
            }
        }
        event->accept();
        return;
    }

    // 移出穿透区域，恢复工具光标
    Qt::CursorShape expectedCursor = Qt::CrossCursor;
    if (m_toolType == DesktopToolType::Eraser) {
        expectedCursor = Qt::SizeAllCursor;
    } else if (m_toolType == DesktopToolType::Text) {
        expectedCursor = Qt::IBeamCursor;
    }
    if (cursor().shape() != expectedCursor) {
        setCursor(expectedCursor);
    }

    if (m_isDrawing) {
        m_currentPoint = event->pos();

        if (m_toolType == DesktopToolType::Pen || m_toolType == DesktopToolType::Eraser) {
            m_currentPath.lineTo(m_currentPoint);
            m_lastPoint = m_currentPoint;
        }
        update();
    } else if (m_toolType == DesktopToolType::Eraser) {
        // 橡皮擦未按下时也显示光标预览
        update();
    }
}

void DesktopDrawingOverlay::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && m_isDrawing) {
        m_isDrawing = false;
        
        if (m_toolType == DesktopToolType::Pen || m_toolType == DesktopToolType::Eraser) {
            // 保存路径
            if (!m_currentPath.isEmpty()) {
                m_paths.append(m_currentPath);
                m_pathColors.append(m_penColor);
                m_pathWidths.append(m_penWidth);
                m_pathTypes.append(m_toolType);
                m_currentPath = QPainterPath();
            }
        } else if (m_toolType == DesktopToolType::Shape) {
            // 保存形状
            QRectF rect = QRectF(m_startPoint, m_currentPoint).normalized();
            if (rect.width() > 5 || rect.height() > 5) {
                m_shapeRects.append(rect);
                m_shapeTypes.append(m_shapeType);
                m_shapeColors.append(m_penColor);
                m_shapeWidths.append(m_penWidth);
            }
        } else if (m_toolType == DesktopToolType::Text) {
            // 在点击位置直接显示内嵌输入框
            showTextInputAt(m_startPoint.toPoint());
        }
        
        update();
    }
}

void DesktopDrawingOverlay::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) {
        // ESC 取消绘制，不保存
        emit cancelled();
        hide();
    } else if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        if (m_desktopPersistMode) {
            // 桌面持久模式：Enter 仅提交当前文字输入框，不返回白板
            if (m_textInput) {
                commitTextInput();
            }
            // 不 emit drawingFinished，不 hide()，继续停留在桌面视图
        } else {
            // 普通模式（非持久）：Enter 确认保存，截取当前绘制内容插入白板
            QPixmap result(size());
            result.fill(Qt::transparent);
            render(&result, QPoint(), QRegion(rect()));
            emit drawingFinished(result);
            hide();
        }
    } else if (event->key() == Qt::Key_Z
               && (event->modifiers() & Qt::ControlModifier)) {
        // Ctrl+Z 撤销
        if (!m_paths.isEmpty()) {
            m_paths.removeLast();
            m_pathColors.removeLast();
            m_pathWidths.removeLast();
            m_pathTypes.removeLast();
            update();
        } else if (!m_shapeRects.isEmpty()) {
            m_shapeRects.removeLast();
            m_shapeTypes.removeLast();
            m_shapeColors.removeLast();
            m_shapeWidths.removeLast();
            update();
        } else if (!m_textPoints.isEmpty()) {
            m_textPoints.removeLast();
            m_texts.removeLast();
            m_textColors.removeLast();
            update();
        }
    } else if (event->key() == Qt::Key_C
               && !(event->modifiers() & Qt::ControlModifier)) {
        // C 键清空画布
        clearDrawing();
    }
}

void DesktopDrawingOverlay::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    // 显示时初始化绘制画布（透明背景，无需截取桌面）
    if (m_drawingPixmap.isNull() || m_drawingPixmap.size() != size()) {
        m_drawingPixmap = QPixmap(size());
        m_drawingPixmap.fill(Qt::transparent);
    }
    // 任务11 任务1：每次显示桌面叠加层时重置提示标志
    m_showDesktopHint = true;
    update();
}

void DesktopDrawingOverlay::clearDrawing()
{
    m_paths.clear();
    m_pathColors.clear();
    m_pathWidths.clear();
    m_pathTypes.clear();
    m_currentPath = QPainterPath();
    
    m_shapeRects.clear();
    m_shapeTypes.clear();
    m_shapeColors.clear();
    m_shapeWidths.clear();
    
    m_textPoints.clear();
    m_texts.clear();
    m_textColors.clear();
    
    m_drawingPixmap.fill(Qt::transparent);
    update();
}

// ============================================================
// 内嵌文字输入：在桌面视图上直接输入文字
// ============================================================

void DesktopDrawingOverlay::showTextInputAt(const QPoint& globalPos)
{
    // 先提交旧输入框（如有）
    commitTextInput();

    // 记录文字输入位置（用于绘制）
    m_textInputPoint = globalPos;

    // 创建内嵌输入框
    m_textInput = new QLineEdit(this);
    m_textInput->setPlaceholderText("输入文字...");
    m_textInput->setAlignment(Qt::AlignLeft);
    m_textInput->setAttribute(Qt::WA_InputMethodEnabled, true);

    // 字体大小跟随笔宽（笔宽越大，字越大）
    int fontSize = qMax(12, static_cast<int>(m_penWidth * 3));
    QFont font = m_textInput->font();
    font.setPointSize(fontSize);
    m_textInput->setFont(font);

    // 输入框样式：透明背景，带底部下划线（模拟书写效果）
    QString hexColor = m_penColor.name();
    m_textInput->setStyleSheet(QString(
        "QLineEdit {"
        "  background:transparent;"
        "  border:none;"
        "  border-bottom:2px solid %1;"
        "  color:%1;"
        "  padding:2px 4px;"
        "  min-width:120px;"
        "}"
    ).arg(hexColor));

    // 移动到点击位置
    m_textInput->move(globalPos);
    m_textInput->resize(180, fontSize + 16);
    m_textInput->show();
    m_textInput->raise();

    // 回车 → 确认输入
    connect(m_textInput, &QLineEdit::returnPressed, this, &DesktopDrawingOverlay::commitTextInput);

    // 失焦 → 自动确认，使用 QueuedConnection 避免在创建时触发
    connect(m_textInput, &QLineEdit::editingFinished,
            this, &DesktopDrawingOverlay::commitTextInput,
            Qt::QueuedConnection);

    // 在下一事件循环再 setFocus，先激活 overlay 窗口再让 lineedit 获焦
    QTimer::singleShot(50, this, [this]() {
        if (!m_textInput) return;
        // 先激活 overlay 本身（让系统将焦点转移到这个窗口）
        activateWindow();
        raise();
        // 再把焦点给 lineedit，输入法（IME）才能正确跟随
        m_textInput->setFocus(Qt::OtherFocusReason);
        m_textInput->raise();
    });
}

void DesktopDrawingOverlay::commitTextInput()
{
    if (!m_textInput) return;

    // 先断开所有信号，防止析构时再次触发 editingFinished → commitTextInput
    m_textInput->disconnect();

    QString text = m_textInput->text().trimmed();
    if (!text.isEmpty()) {
        m_textPoints.append(m_textInputPoint);
        m_texts.append(text);
        m_textColors.append(m_penColor);
        update();
    }

    // 将焦点归还给 overlay 本身，确保下次点击能正确接收到鼠标事件
    m_textInput->deleteLater();
    m_textInput = nullptr;
    setFocus(Qt::OtherFocusReason);

    // ── 任务12 任务1：文字输入提交后，恢复 WindowDoesNotAcceptFocus ──
    // 让 overlay 不再抢夺焦点，FloatingToolBar 等窗口可正常交互
    Qt::WindowFlags baseFlags = Qt::FramelessWindowHint
                                | Qt::WindowStaysOnTopHint
                                | Qt::Tool
                                | Qt::WindowDoesNotAcceptFocus;
    setWindowFlags(baseFlags);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    setFocusPolicy(Qt::NoFocus);
    if (isVisible()) {
        show();
        raise();
    }
}
