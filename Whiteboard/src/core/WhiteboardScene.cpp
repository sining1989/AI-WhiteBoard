#include "WhiteboardScene.h"
#include "modules/layers/LayerManager.h"
#include "modules/layers/LayerItem.h"
#include "modules/undo/UndoCommands.h"
#include "modules/undo/EraserTool.h"
#include "modules/shapes/ShapeLibrary.h"
#include "tools/DrawingTool.h"
#include "tools/PenStyleTool.h"
#include "tools/CalligraphyMode.h"
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsPathItem>
#include <QGraphicsRectItem>
#include <QGraphicsView>
#include <QPainter>
#include <QPainterPath>
#include <QKeyEvent>
#include <QDebug>
#include <QtMath>

WhiteboardScene::WhiteboardScene(QObject* parent)
    : QGraphicsScene(parent)
    , m_currentTool(Tool_Drawing)
    , m_activeTool(nullptr)
    , m_penStyleTool(nullptr)
    , m_eraserTool(nullptr)
    , m_calligraphyMode(nullptr)
    , m_shapeLibrary(nullptr)
    , m_penColor(Qt::black)
    , m_penWidth(4.0)
    , m_brushOpacity(1.0)
    , m_calligraphyEnabled(false)
    , m_currentSpeed(0.0)
    , m_currentShapeType(0)   // Shape_Line = 0
    , m_shapeDragging(false)
    , m_shapePreview(nullptr)
{
    setSceneRect(0, 0, 3000, 2000);
    m_undoStack = new QUndoStack(this);
    m_undoStack->setUndoLimit(100);

    setupLayers();
}

WhiteboardScene::~WhiteboardScene()
{
}

void WhiteboardScene::setupLayers()
{
    m_layerManager = new LayerManager(this);
    m_layerManager->initialize(this);
}

void WhiteboardScene::setCurrentTool(ToolType tool)
{
    // 切换工具时，通知当前画笔工具取消绘制
    if (m_penStyleTool && isDrawingToolActive()) {
        m_penStyleTool->deactivate();
    }

    // 取消形状预览
    if (m_shapePreview) {
        removeItem(m_shapePreview);
        delete m_shapePreview;
        m_shapePreview = nullptr;
    }
    m_shapeDragging = false;

    m_currentTool = tool;

    // 根据工具模式控制所有 item 的可选/可移动性
    // 只有 Tool_Select 模式下允许选择和移动
    bool selectable = (tool == Tool_Select);
    for (QGraphicsItem* item : items()) {
        item->setFlag(QGraphicsItem::ItemIsSelectable, selectable);
        item->setFlag(QGraphicsItem::ItemIsMovable,    selectable);
        // 开启几何变化通知，防止移动时残影（需要 itemChange 回调触发 update）
        item->setFlag(QGraphicsItem::ItemSendsGeometryChanges, selectable);
    }
    // 非选择模式时清除选中状态
    if (!selectable) {
        clearSelection();
    }

    // 选择模式：通知所有 View 切换到 FullViewportUpdate 防止拖影
    // 其他模式：使用 BoundingRectViewportUpdate 兼顾性能与清洁
    for (QGraphicsView* v : views()) {
        v->setViewportUpdateMode(
            selectable ? QGraphicsView::FullViewportUpdate
                       : QGraphicsView::BoundingRectViewportUpdate);
    }

    emit toolChanged(tool);
}

void WhiteboardScene::setCurrentShapeType(int shapeType)
{
    m_currentShapeType = shapeType;
}

void WhiteboardScene::setActiveTool(DrawingTool* tool)
{
    m_activeTool = tool;
    // 如果是 overlay 工具，自动加入 overlay 列表（不重复添加）
    if (tool && tool->isOverlayTool()) {
        if (!m_overlayTools.contains(tool)) {
            m_overlayTools.append(tool);
        }
    }
}

void WhiteboardScene::registerOverlayTool(DrawingTool* tool)
{
    if (tool && !m_overlayTools.contains(tool)) {
        m_overlayTools.append(tool);
    }
}

void WhiteboardScene::setPenStyleTool(PenStyleTool* penTool)
{
    m_penStyleTool = penTool;
    // 同步当前颜色/笔宽
    if (m_penStyleTool) {
        m_penStyleTool->setColor(m_penColor);
        m_penStyleTool->setBaseWidth(m_penWidth);
        m_penStyleTool->setOpacity(m_brushOpacity);
    }
}

void WhiteboardScene::setEraserTool(EraserTool* eraser)
{
    m_eraserTool = eraser;
}

void WhiteboardScene::setPenColor(const QColor& color)
{
    m_penColor = color;
    if (m_penStyleTool) m_penStyleTool->setColor(color);
}

void WhiteboardScene::setPenWidth(qreal width)
{
    m_penWidth = width;
    if (m_penStyleTool) m_penStyleTool->setBaseWidth(width);
}

void WhiteboardScene::clearAll()
{
    m_undoStack->clear();
    m_layerManager->clearAllLayers();
    m_userStrokes.clear();
    m_currentStrokePoints.clear();
}

void WhiteboardScene::commitCurrentPath()
{
    // PenStyleTool 自己管理提交，此处保留空实现以兼容旧调用
}

bool WhiteboardScene::isDrawingToolActive() const
{
    return (m_currentTool == Tool_Drawing ||
            m_currentTool == Tool_Pen     ||
            m_currentTool == Tool_Brush);
}

// ============================================================
// 鼠标事件处理
// ============================================================
void WhiteboardScene::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        QGraphicsScene::mousePressEvent(event);
        return;
    }

    QPointF pos = event->scenePos();

    // ---- 分发给外部工具（直尺/量角器/圆规/三角尺/放大镜/遮罩/文字/选择）----
    if (m_activeTool && (m_currentTool == Tool_Ruler         ||
                         m_currentTool == Tool_Protractor     ||
                         m_currentTool == Tool_Compass        ||
                         m_currentTool == Tool_TriangleRuler  ||
                         m_currentTool == Tool_Magnifier      ||
                         m_currentTool == Tool_Mask           ||
                         m_currentTool == Tool_Text           ||
                         m_currentTool == Tool_Select)) {
        m_activeTool->onMousePress(pos, event->button());
        event->accept();
        return;
    }

    // ---- 橡皮擦 ----
    if (m_currentTool == Tool_Eraser && m_eraserTool) {
        m_eraserTool->onMousePress(pos);
        event->accept();
        return;
    }

    // ---- 形状工具 ----
    if (m_currentTool == Tool_Shape) {
        m_shapeStartPos = pos;
        m_shapeDragging = true;
        // 创建预览矩形框（透明背景，无背景色）
        if (!m_shapePreview) {
            m_shapePreview = new QGraphicsRectItem();
            QPen previewPen(QColor(66, 133, 244), 1.5, Qt::DashLine);
            previewPen.setDashPattern({5, 3});
            previewPen.setCapStyle(Qt::RoundCap);
            m_shapePreview->setPen(previewPen);
            m_shapePreview->setBrush(Qt::NoBrush);  // 无背景色
            m_shapePreview->setZValue(9999);
            addItem(m_shapePreview);
        }
        m_shapePreview->setRect(QRectF(pos, QSizeF(0, 0)));
        m_shapePreview->setVisible(true);
        event->accept();
        return;
    }

    // ---- 统一画笔（Drawing / Pen / Brush）----
    if (isDrawingToolActive() && m_penStyleTool) {
        // === 书法模式：开始收集笔画点 + 启动速度计时器 ===
        if (m_calligraphyEnabled) {
            m_currentStrokePoints.clear();
            m_currentStrokePoints.append(pos);
            m_lastPos = pos;
            m_strokeTimer.start();
            m_currentSpeed = 0.0;
        }
        m_penStyleTool->onMousePress(pos, event->button());
        event->accept();
        return;
    }

    QGraphicsScene::mousePressEvent(event);
}

void WhiteboardScene::mouseMoveEvent(QGraphicsSceneMouseEvent* event)
{
    QPointF pos = event->scenePos();

    // ---- 外部工具 ----
    if (m_activeTool && (m_currentTool == Tool_Ruler         ||
                         m_currentTool == Tool_Protractor     ||
                         m_currentTool == Tool_Compass        ||
                         m_currentTool == Tool_TriangleRuler  ||
                         m_currentTool == Tool_Magnifier      ||
                         m_currentTool == Tool_Mask           ||
                         m_currentTool == Tool_Text           ||
                         m_currentTool == Tool_Select)) {
        m_activeTool->onMouseMove(pos);
        event->accept();
        return;
    }

    // ---- 橡皮擦 ----
    if (m_currentTool == Tool_Eraser && m_eraserTool) {
        qreal es = m_eraserTool->eraserSize();
        // 旧光标区域
        QRectF oldRect = QRectF(m_eraserCursorPos.x() - es,
                                m_eraserCursorPos.y() - es,
                                es * 2, es * 2);
        m_eraserCursorPos = pos;
        QRectF newRect = QRectF(pos.x() - es,
                                pos.y() - es,
                                es * 2, es * 2);
        m_eraserTool->onMouseMove(pos);
        // 合并刷新旧+新区域（含4px边距消除光标残影）
        update(oldRect.united(newRect).adjusted(-4, -4, 4, 4));
        event->accept();
        return;
    }

    // ---- 形状工具：更新预览 ----
    if (m_currentTool == Tool_Shape && m_shapeDragging && m_shapePreview) {
        QRectF rect = QRectF(m_shapeStartPos, pos).normalized();
        m_shapePreview->setRect(rect);
        event->accept();
        return;
    }

    // ---- 统一画笔 ----
    if (isDrawingToolActive() && m_penStyleTool) {
        // === 书法模式：收集点 + 计算速度 + 动态调节笔宽 ===
        if (m_calligraphyEnabled && !m_currentStrokePoints.isEmpty()) {
            m_currentStrokePoints.append(pos);

            // 计算瞬时速度（像素/毫秒）
            qint64 elapsed = m_strokeTimer.elapsed();
            if (elapsed > 0) {
                qreal dist = QLineF(m_lastPos, pos).length();
                // 平滑速度：EMA（指数移动平均），系数0.3
                qreal instantSpeed = dist / static_cast<qreal>(elapsed);
                m_currentSpeed = m_currentSpeed * 0.7 + instantSpeed * 0.3;

                // 速度感应笔宽：慢（<0.1px/ms）→ 笔最粗，快（>1px/ms）→ 笔最细
                // 映射到 [baseWidth * 0.5, baseWidth * 2.5]
                qreal minWidth = m_penWidth * 0.5;
                qreal maxWidth = m_penWidth * 2.5;
                qreal t = qBound(0.0, m_currentSpeed / 1.0, 1.0); // 归一化速度到[0,1]
                qreal speedWidth = maxWidth - t * (maxWidth - minWidth); // 速度越快笔越细
                m_penStyleTool->setBaseWidth(speedWidth);

                emit calligraphySpeedChanged(m_currentSpeed);
            }

            m_strokeTimer.restart();
            m_lastPos = pos;
        }
        m_penStyleTool->onMouseMove(pos);
        event->accept();
        return;
    }

    QGraphicsScene::mouseMoveEvent(event);
}

void WhiteboardScene::mouseReleaseEvent(QGraphicsSceneMouseEvent* event)
{
    QPointF pos = event->scenePos();

    // ---- 外部工具 ----
    if (m_activeTool && (m_currentTool == Tool_Ruler         ||
                         m_currentTool == Tool_Protractor     ||
                         m_currentTool == Tool_Compass        ||
                         m_currentTool == Tool_TriangleRuler  ||
                         m_currentTool == Tool_Magnifier      ||
                         m_currentTool == Tool_Mask           ||
                         m_currentTool == Tool_Text           ||
                         m_currentTool == Tool_Select)) {
        m_activeTool->onMouseRelease(pos, event->button());
        event->accept();
        return;
    }

    // ---- 橡皮擦 ----
    if (m_currentTool == Tool_Eraser && m_eraserTool) {
        m_eraserTool->onMouseRelease(pos);
        event->accept();
        return;
    }

    // ---- 形状工具：确认绘制 ----
    if (m_currentTool == Tool_Shape && m_shapeDragging) {
        m_shapeDragging = false;

        // 隐藏预览框
        if (m_shapePreview) {
            m_shapePreview->setVisible(false);
        }

        QRectF rect = QRectF(m_shapeStartPos, pos).normalized();
        // 最小尺寸保护（避免误点）
        if (rect.width() > 5 && rect.height() > 5 && m_shapeLibrary) {
            ShapeType stype = static_cast<ShapeType>(m_currentShapeType);
            m_shapeLibrary->createShape(stype, rect, m_penColor, Qt::transparent, m_penWidth);
            emit strokeFinished();
        }
        // 强制刷新，消除预览框残影
        update();
        event->accept();
        return;
    }

    // ---- 统一画笔 ----
    if (isDrawingToolActive() && m_penStyleTool) {
        m_penStyleTool->onMouseRelease(pos, event->button());

        // === 书法模式：笔画完成，传给 CalligraphyMode 评判 ===
        if (m_calligraphyEnabled && !m_currentStrokePoints.isEmpty()) {
            m_currentStrokePoints.append(pos);
            m_userStrokes.append(m_currentStrokePoints);

            // 恢复基础笔宽
            m_penStyleTool->setBaseWidth(m_penWidth);

            // 通知 CalligraphyMode
            if (m_calligraphyMode) {
                m_calligraphyMode->setWritingRect(m_calligraphyRect);
                m_calligraphyMode->onStrokeCompleted(m_currentStrokePoints);
            }

            emit calligraphyStrokeFinished(m_currentStrokePoints);
            m_currentStrokePoints.clear();
        }

        emit strokeFinished();
        event->accept();
        return;
    }

    QGraphicsScene::mouseReleaseEvent(event);
}

void WhiteboardScene::keyPressEvent(QKeyEvent* event)
{
    if (event->matches(QKeySequence::Undo)) {
        m_undoStack->undo();
    } else if (event->matches(QKeySequence::Redo)) {
        m_undoStack->redo();
    } else {
        QGraphicsScene::keyPressEvent(event);
    }
}

// ============================================================
// 书法字帖模式实现
// ============================================================
void WhiteboardScene::setCalligraphyMode(CalligraphyMode* mode)
{
    m_calligraphyMode = mode;
}

void WhiteboardScene::setCalligraphyEnabled(bool enabled)
{
    m_calligraphyEnabled = enabled;
    if (enabled && m_calligraphyRect.isNull()) {
        // 默认设置书写区域为场景中心 400x400
        m_calligraphyRect = QRectF(width()/2 - 200, height()/2 - 200, 400, 400);
    }
    if (!enabled) {
        // 关闭书法模式时恢复正常笔宽
        if (m_penStyleTool) m_penStyleTool->setBaseWidth(m_penWidth);
        m_currentStrokePoints.clear();
    }
    update();
    emit calligraphyEnabledChanged(enabled);
}

void WhiteboardScene::setCalligraphyRect(const QRectF& rect)
{
    m_calligraphyRect = rect;
    if (m_calligraphyMode && !rect.isNull()) {
        m_calligraphyMode->setWritingRect(rect);
        m_calligraphyMode->setEnabled(true);
    }
    update();
}
