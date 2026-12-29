#include "WhiteboardView.h"
#include "WhiteboardScene.h"
#include "tools/CalligraphyMode.h"
#include "tools/DrawingTool.h"
#include "modules/calligraphy/CalligraphyTemplate.h"
#include "modules/undo/EraserTool.h"
#include <QWheelEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QTimer>
#include <QtMath>

WhiteboardView::WhiteboardView(WhiteboardScene* scene, QWidget* parent)
    : QGraphicsView(scene, parent)
    , m_scene(scene)
    , m_scale(1.0)
    , m_panning(false)
    , m_showGrid(true)
    , m_gridSize(30)  // 默认网格尺寸 30px
    , m_backgroundStyle(BackgroundStyle::Grid)  // 默认背景
    , m_calligraphyAnimPhase(0)
{
    setRenderHint(QPainter::Antialiasing, true);
    setRenderHint(QPainter::SmoothPixmapTransform, true);
    setRenderHint(QPainter::TextAntialiasing, true);
    setViewportUpdateMode(QGraphicsView::BoundingRectViewportUpdate);
    setOptimizationFlag(QGraphicsView::DontAdjustForAntialiasing, false);
    // DontSavePainterState: 设为false以避免画笔状态残留导致拖影
    setOptimizationFlag(QGraphicsView::DontSavePainterState, false);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorUnderMouse);
    setDragMode(QGraphicsView::NoDrag);
    // 设置背景刷为透明以确保 drawBackground 完全控制绘制
    setBackgroundBrush(Qt::transparent);
    // 隐藏滚动条
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    // 书法模式动画计时器：每50ms刷新一次（20fps），驱动笔画提示呼吸效果
    m_calligraphyTimer = new QTimer(this);
    m_calligraphyTimer->setInterval(50);
    connect(m_calligraphyTimer, &QTimer::timeout, this, [this]() {
        if (m_scene->isCalligraphyEnabled()) {
            m_calligraphyAnimPhase = (m_calligraphyAnimPhase + 3) % 100;
            // 仅更新书法叠加区域
            QRectF cRect = m_scene->calligraphyRect();
            if (!cRect.isNull()) {
                // 将场景坐标转换为视口坐标并触发局部刷新
                QRect vRect = mapFromScene(cRect).boundingRect().adjusted(-5, -5, 5, 5);
                viewport()->update(vRect);
            }
        } else {
            m_calligraphyTimer->stop();
        }
    });

    // 连接书法模式开关信号，自动启停计时器
    connect(scene, &WhiteboardScene::calligraphyStrokeFinished, this, [this]() {
        if (!m_calligraphyTimer->isActive()) {
            m_calligraphyTimer->start();
        }
    });

    // 书法模式开启时启动动画计时器，关闭时停止
    connect(scene, &WhiteboardScene::calligraphyEnabledChanged, this, [this](bool enabled) {
        if (enabled) {
            m_calligraphyTimer->start();
        } else {
            m_calligraphyTimer->stop();
        }
    });
}

void WhiteboardView::wheelEvent(QWheelEvent* event)
{
    // 直接使用滚轮缩放，无需 Ctrl 键
    qreal factor = 1.0 + event->angleDelta().y() / 1200.0;
    scaleView(factor);
    event->accept();
}

void WhiteboardView::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::MiddleButton ||
        (event->button() == Qt::LeftButton && event->modifiers() & Qt::AltModifier)) {
        m_panning = true;
        m_panStart = event->pos();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    QGraphicsView::mousePressEvent(event);
}

void WhiteboardView::mouseMoveEvent(QMouseEvent* event)
{
    if (m_panning) {
        QPoint delta = event->pos() - m_panStart;
        m_panStart = event->pos();
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() - delta.y());
        event->accept();
        return;
    }
    QGraphicsView::mouseMoveEvent(event);
}

void WhiteboardView::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_panning && (event->button() == Qt::MiddleButton ||
        event->button() == Qt::LeftButton)) {
        m_panning = false;
        setCursor(Qt::ArrowCursor);
        event->accept();
        return;
    }
    QGraphicsView::mouseReleaseEvent(event);
    // 鼠标释放后强制刷新视口，消除选择/移动操作产生的拖影残留
    viewport()->update();
}

void WhiteboardView::drawBackground(QPainter* painter, const QRectF& rect)
{
    // 根据背景样式绘制（不填白色底色，只绘制样式本身）
    switch (m_backgroundStyle) {
    case BackgroundStyle::Grid:
        // 白色底 + 灰色网格
        painter->fillRect(rect, Qt::white);
        if (m_showGrid) drawGridBackground(painter, rect);
        break;

    case BackgroundStyle::SolidWhite:
        // 纯白背景：填充白色
        painter->fillRect(rect, Qt::white);
        break;

    case BackgroundStyle::SolidGray:
        painter->fillRect(rect, QColor(240, 240, 240));
        break;

    case BackgroundStyle::Blackboard:
        drawBlackboardBackground(painter, rect);
        break;

    case BackgroundStyle::DotGrid:
        // 白色底 + 点阵网格
        painter->fillRect(rect, Qt::white);
        if (m_showGrid) drawDotGridBackground(painter, rect);
        break;

    case BackgroundStyle::MiZiGe:
        // 米黄纸色 + 米字格
        painter->fillRect(rect, QColor(255, 252, 245));
        if (m_showGrid) drawMiZiGeBackground(painter, rect);
        break;

    // ---- 黑白系背景 ----
    case BackgroundStyle::BlackWhite:
        drawBlackWhiteGridBackground(painter, rect);
        break;

    case BackgroundStyle::BlackWhiteRuled:
        drawBlackWhiteRuledBackground(painter, rect);
        break;
    }

    // ======== 书法模式：叠加绘制练习区 ========
    if (m_scene->isCalligraphyEnabled()) {
        drawCalligraphyOverlay(painter);
    }
}

void WhiteboardView::drawForeground(QPainter* painter, const QRectF& rect)
{
    WhiteboardScene* scene = qobject_cast<WhiteboardScene*>(this->scene());
    if (scene) {
        // 1. 绘制所有已放置的 overlay 工具（直尺/三角尺/量角器/圆规同时可见）
        for (DrawingTool* tool : scene->overlayTools()) {
            if (tool && tool->isVisible()) {
                tool->onPaintOverlay(painter, rect);
            }
        }

        // 2. 若当前活动工具不是 overlay 类型（如放大镜/遮罩），则单独绘制
        DrawingTool* active = scene->activeTool();
        if (active && !active->isOverlayTool()) {
            active->onPaintOverlay(painter, rect);
        }

        // 橡皮擦光标显示（当选择橡皮擦工具时）
        EraserTool* eraser = scene->eraserTool();
        if (eraser && scene->currentTool() == WhiteboardScene::Tool_Eraser) {
            drawEraserCursor(painter, scene);
        }
    }
}

void WhiteboardView::drawEraserCursor(QPainter* painter, WhiteboardScene* scene)
{
    if (!scene) return;

    QPointF cursorPos = scene->eraserCursorPos();
    if (cursorPos.isNull()) return;

    EraserTool* eraser = scene->eraserTool();
    if (!eraser) return;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);

    qreal size = eraser->eraserSize();

    // 橡皮擦光标样式
    QColor fillColor(255, 200, 200, 80);
    QColor borderColor(200, 80, 80, 200);

    painter->setPen(QPen(borderColor, 1.5));
    painter->setBrush(fillColor);
    painter->drawEllipse(cursorPos, size / 2, size / 2);

    painter->restore();
}

void WhiteboardView::drawGridBackground(QPainter* painter, const QRectF& rect)
{
    painter->save();

    // 根据视图缩放比例调整网格线宽度，保持视觉一致性
    qreal effectiveWidth = 0.5 / m_scale;
    QPen gridPen(QColor(220, 220, 220), effectiveWidth);
    painter->setPen(gridPen);

    int gridSize = m_gridSize > 0 ? m_gridSize : 30;  // 使用可调尺寸
    int majorGridSize = gridSize * 5;                  // 大格 = 5倍小格

    qreal left = qFloor(rect.left() / gridSize) * gridSize;
    qreal top = qFloor(rect.top() / gridSize) * gridSize;

    QVector<QLineF> lines;
    for (qreal x = left; x < rect.right(); x += gridSize)
        lines.append(QLineF(x, rect.top(), x, rect.bottom()));
    for (qreal y = top; y < rect.bottom(); y += gridSize)
        lines.append(QLineF(rect.left(), y, rect.right(), y));

    painter->drawLines(lines);

    // 绘制更粗的大格
    QPen majorGridPen(QColor(200, 200, 200), 1.0 / m_scale);
    painter->setPen(majorGridPen);
    left = qFloor(rect.left() / majorGridSize) * majorGridSize;
    top = qFloor(rect.top() / majorGridSize) * majorGridSize;
    for (qreal x = left; x < rect.right(); x += majorGridSize)
        painter->drawLine(QPointF(x, rect.top()), QPointF(x, rect.bottom()));
    for (qreal y = top; y < rect.bottom(); y += majorGridSize)
        painter->drawLine(QPointF(rect.left(), y), QPointF(rect.right(), y));

    painter->restore();
}

void WhiteboardView::drawDotGridBackground(QPainter* painter, const QRectF& rect)
{
    painter->save();
    painter->setPen(Qt::NoPen);

    // 根据缩放比例调整点大小，保持视觉一致性
    qreal dotRadius = qMax(1.0, 1.5 / m_scale);
    painter->setBrush(QColor(180, 180, 180));

    int dotSpacing = m_gridSize > 0 ? m_gridSize : 30;  // 使用可调尺寸
    qreal left = qFloor(rect.left() / dotSpacing) * dotSpacing;
    qreal top = qFloor(rect.top() / dotSpacing) * dotSpacing;

    for (qreal x = left; x < rect.right(); x += dotSpacing) {
        for (qreal y = top; y < rect.bottom(); y += dotSpacing) {
            painter->drawEllipse(QPointF(x, y), dotRadius, dotRadius);
        }
    }
    painter->restore();
}

void WhiteboardView::drawMiZiGeBackground(QPainter* painter, const QRectF& rect)
{
    painter->save();

    // 根据缩放比例调整线宽
    QPen gridPen(QColor(200, 180, 160), 1.0 / m_scale);
    painter->setPen(gridPen);

    qreal w = rect.width();
    qreal h = rect.height();
    qreal x = rect.left();
    qreal y = rect.top();

    // 边框
    QPen framePen(QColor(200, 180, 160), 2.0 / m_scale);
    painter->setPen(framePen);
    painter->drawRect(rect.adjusted(2, 2, -2, -2));

    // 横中线
    painter->setPen(gridPen);
    painter->drawLine(QPointF(x, y + h/2), QPointF(x + w, y + h/2));
    // 竖中线
    painter->drawLine(QPointF(x + w/2, y), QPointF(x + w/2, y + h));

    // 对角线
    painter->drawLine(QPointF(x, y), QPointF(x + w, y + h));
    painter->drawLine(QPointF(x + w, y), QPointF(x, y + h));

    painter->restore();
}

void WhiteboardView::drawBlackboardBackground(QPainter* painter, const QRectF& rect)
{
    painter->fillRect(rect, QColor(34, 94, 68));  // 黑板绿色

    // 添加一些粉笔灰尘效果
    painter->save();
    QPen dustPen(QColor(255, 255, 255, 30), 2);
    painter->setPen(dustPen);
    
    // 随机添加一些噪点线条模拟粉笔痕迹
    qsrand(12345);
    for (int i = 0; i < 20; i++) {
        qreal x1 = rect.left() + qrand() % (int)rect.width();
        qreal y1 = rect.top() + qrand() % (int)rect.height();
        qreal x2 = x1 + (qrand() % 100 - 50);
        qreal y2 = y1 + (qrand() % 50 - 25);
        painter->drawLine(QPointF(x1, y1), QPointF(x2, y2));
    }
    painter->restore();
}

void WhiteboardView::scaleView(qreal factor)
{
    qreal newScale = m_scale * factor;
    if (newScale < 0.05 || newScale > 20.0) return;
    m_scale = newScale;
    scale(factor, factor);
    emit zoomChanged(m_scale);
}

void WhiteboardView::setBackgroundStyle(BackgroundStyle style)
{
    if (m_backgroundStyle != style) {
        m_backgroundStyle = style;
        viewport()->update();
        emit backgroundStyleChanged(style);
    }
}

void WhiteboardView::setGridVisible(bool visible)
{
    if (m_showGrid != visible) {
        m_showGrid = visible;
        viewport()->update();
    }
}

void WhiteboardView::setGridSize(int size)
{
    if (size < 5) size = 5;
    if (size > 200) size = 200;
    if (m_gridSize != size) {
        m_gridSize = size;
        viewport()->update();
    }
}

void WhiteboardView::zoomIn() { scaleView(1.2); }
void WhiteboardView::zoomOut() { scaleView(1.0 / 1.2); }
void WhiteboardView::resetZoom()
{
    resetTransform();
    m_scale = 1.0;
    // 发出缩放变化信号，使 MainWindow 显示 "缩放: 100%"
    emit zoomChanged(m_scale);
}
void WhiteboardView::fitToWindow()
{
    fitInView(m_scene->sceneRect(), Qt::KeepAspectRatio);
    m_scale = transform().m11();
}

// ============================================================
// 书法练习区叠加绘制
// 绘制：半透明背景 + 米字格 + 范字底图 + 当前笔画彩色提示
// ============================================================
void WhiteboardView::drawCalligraphyOverlay(QPainter* painter)
{
    QRectF rect = m_scene->calligraphyRect();
    if (rect.isNull()) return;

    CalligraphyMode* mode = m_scene->calligraphyMode();

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::TextAntialiasing, true);

    // ---- 1. 半透明白底（衬托范字）----
    painter->fillRect(rect, QColor(255, 252, 240, 200));

    // ---- 2. 米字格辅助线 ----
    QPen guidePen(QColor(180, 160, 120, 160), 1.0, Qt::DashLine);
    painter->setPen(guidePen);
    qreal cx = rect.center().x();
    qreal cy = rect.center().y();
    // 外框
    QPen framePen(QColor(140, 100, 60, 200), 2.0);
    painter->setPen(framePen);
    painter->drawRect(rect);
    // 十字线
    painter->setPen(guidePen);
    painter->drawLine(QPointF(cx, rect.top()), QPointF(cx, rect.bottom()));
    painter->drawLine(QPointF(rect.left(), cy), QPointF(rect.right(), cy));
    // 对角线
    painter->drawLine(rect.topLeft(),     rect.bottomRight());
    painter->drawLine(rect.topRight(),    rect.bottomLeft());

    // ---- 3. 范字底图（半透明） ----
    // 注意：currentTemplate() 返回值拷贝，必须先存入局部变量再使用，避免悬空引用
    CharTemplate tmpl;
    if (mode) {
        tmpl = mode->currentTemplate();   // 安全的值拷贝
    }

    if (!tmpl.character.isEmpty()) {
        QFont font = tmpl.font;
        font.setPixelSize(static_cast<int>(rect.height() * 0.82));
        painter->setFont(font);
        painter->setOpacity(0.18);
        painter->setPen(QColor(80, 80, 200));
        painter->drawText(rect, Qt::AlignCenter, tmpl.character);
        painter->setOpacity(1.0);
    }

    // ---- 4. 已完成笔画标记（轻灰提示线） ----
    if (mode && mode->isEnabled()) {
        int current = mode->currentStrokeIndex();
        // tmpl 已在上方拷贝，直接复用
        for (int i = 0; i < current && i < tmpl.strokes.size(); ++i) {
            const StrokeInfo& si = tmpl.strokes[i];  // tmpl 是局部变量，引用安全
            // 将 [0,100] 空间映射到 rect
            QTransform t;
            t.translate(rect.left(), rect.top());
            t.scale(rect.width() / 100.0, rect.height() / 100.0);
            QPainterPath mapped = t.map(si.path);
            QPen donePen(QColor(si.color.red(), si.color.green(), si.color.blue(), 80),
                         rect.width() * 0.025, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            painter->setPen(donePen);
            painter->drawPath(mapped);
        }

        // ---- 5. 当前笔画高亮提示（呼吸动画 + 粗彩色线 + 箭头） ----
        if (current < tmpl.strokes.size()) {
            const StrokeInfo& hint = tmpl.strokes[current];
            QTransform t;
            t.translate(rect.left(), rect.top());
            t.scale(rect.width() / 100.0, rect.height() / 100.0);
            QPainterPath mapped = t.map(hint.path);

            // 呼吸动画：利用动画相位计算透明度脉冲（0~1之间正弦波）
            qreal pulse = 0.5 + 0.5 * qSin(m_calligraphyAnimPhase * M_PI * 2.0 / 100.0);
            // 光晕效果（先画粗透明线，透明度随动画变化）
            int glowAlpha = static_cast<int>(40 + pulse * 60);  // 40~100
            QPen glowPen(QColor(hint.color.red(), hint.color.green(), hint.color.blue(), glowAlpha),
                         rect.width() * 0.07, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            painter->setPen(glowPen);
            painter->drawPath(mapped);

            // 主笔画提示线（固定不透明）
            QPen hintPen(hint.color, rect.width() * 0.03, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            painter->setPen(hintPen);
            painter->drawPath(mapped);

            // 起始点圆圈（随动画脉冲大小变化）
            if (!mapped.isEmpty()) {
                QPointF start = mapped.pointAtPercent(0.0);
                qreal circleR = rect.width() * (0.035 + pulse * 0.015);  // 脉冲半径
                QPen startPen(hint.color, 2.0);
                painter->setPen(startPen);
                painter->setBrush(QColor(hint.color.red(), hint.color.green(),
                                         hint.color.blue(), static_cast<int>(140 + pulse * 60)));
                painter->drawEllipse(start, circleR, circleR);
                // "▶" 方向指示箭头
                QPointF p1 = mapped.pointAtPercent(0.0);
                QPointF p2 = mapped.pointAtPercent(qMin(0.15, 1.0));
                QPointF dir = p2 - p1;
                qreal len = qSqrt(dir.x()*dir.x() + dir.y()*dir.y());
                if (len > 0.1) {
                    dir /= len;
                    qreal r = rect.width() * 0.038;
                    QPolygonF arrow;
                    QPointF perp(-dir.y() * r * 0.6, dir.x() * r * 0.6);
                    arrow << p1 + dir * r * 1.2
                          << p1 - dir * r * 0.6 + perp
                          << p1 - dir * r * 0.6 - perp;
                    painter->setBrush(hint.color);
                    painter->setPen(Qt::NoPen);
                    painter->drawPolygon(arrow);
                }
            }
        }
    }

    // ---- 6. 标题标签 ----
    // 复用上方已拷贝的局部 tmpl，不再重复调用 currentTemplate()
    if (!tmpl.character.isEmpty()) {
        int current = mode ? mode->currentStrokeIndex() : 0;
        int total   = tmpl.strokes.size();
        QString label = QString("「%1」%2  第%3/%4笔")
            .arg(tmpl.character)
            .arg(CalligraphyTemplate::styleName(tmpl.style))
            .arg(current + 1).arg(total);
        QFont lf("SimSun", 1);
        lf.setPixelSize(qMax(10, (int)(rect.height() * 0.055)));
        painter->setFont(lf);
        painter->setPen(QColor(100, 70, 40, 200));
        painter->fillRect(QRectF(rect.left(), rect.bottom() + 2,
                                  rect.width(), rect.height() * 0.09),
                          QColor(255, 245, 220, 180));
        painter->drawText(
            QRectF(rect.left(), rect.bottom() + 2, rect.width(), rect.height() * 0.09),
            Qt::AlignCenter, label);
    }

    painter->restore();
}

// ============================================================
// 黑色背景 + 白色网格
// ============================================================
void WhiteboardView::drawBlackWhiteGridBackground(QPainter* painter, const QRectF& rect)
{
    // 填满黑色背景
    painter->fillRect(rect, QColor(15, 15, 15));

    if (!m_showGrid) return;

    painter->save();
    int gridSize = m_gridSize > 0 ? m_gridSize : 30;
    int majorGridSize = gridSize * 5;

    // 根据缩放比例调整线宽
    qreal smallWidth = 0.5 / m_scale;
    qreal majorWidth = 1.0 / m_scale;

    // 绘制小格（暗灰线）
    QPen smallPen(QColor(50, 50, 50), smallWidth);
    painter->setPen(smallPen);
    qreal left = qFloor(rect.left() / gridSize) * gridSize;
    qreal top = qFloor(rect.top() / gridSize) * gridSize;

    QVector<QLineF> lines;
    for (qreal x = left; x < rect.right(); x += gridSize)
        lines.append(QLineF(x, rect.top(), x, rect.bottom()));
    for (qreal y = top; y < rect.bottom(); y += gridSize)
        lines.append(QLineF(rect.left(), y, rect.right(), y));
    painter->drawLines(lines);

    // 绘制大格（亮白线）
    QPen majorPen(QColor(100, 100, 100), majorWidth);
    painter->setPen(majorPen);
    left = qFloor(rect.left() / majorGridSize) * majorGridSize;
    top = qFloor(rect.top() / majorGridSize) * majorGridSize;
    for (qreal x = left; x < rect.right(); x += majorGridSize)
        painter->drawLine(QPointF(x, rect.top()), QPointF(x, rect.bottom()));
    for (qreal y = top; y < rect.bottom(); y += majorGridSize)
        painter->drawLine(QPointF(rect.left(), y), QPointF(rect.right(), y));

    painter->restore();
}

// ============================================================
// 黑色背景 + 白色横线（ruled）
// ============================================================
void WhiteboardView::drawBlackWhiteRuledBackground(QPainter* painter, const QRectF& rect)
{
    // 填满黑色背景
    painter->fillRect(rect, QColor(15, 15, 15));

    if (!m_showGrid) return;

    painter->save();
    int lineSpacing = m_gridSize > 0 ? m_gridSize : 30;

    // 根据缩放比例调整线宽
    qreal ruledWidth = 0.8 / m_scale;
    qreal redWidth = 2.0 / m_scale;

    // 白色横线
    QPen ruledPen(QColor(220, 220, 220), ruledWidth);
    painter->setPen(ruledPen);

    qreal top = qFloor(rect.top() / lineSpacing) * lineSpacing;
    for (qreal y = top; y < rect.bottom(); y += lineSpacing) {
        painter->drawLine(QPointF(rect.left(), y), QPointF(rect.right(), y));
    }

    // 左侧红色边线（笔记本风格）
    QPen redLinePen(QColor(200, 60, 60), redWidth);
    painter->setPen(redLinePen);
    qreal marginX = rect.left() + 60;  // 留出装订区域
    painter->drawLine(QPointF(marginX, rect.top()), QPointF(marginX, rect.bottom()));

    painter->restore();
}
