#pragma once
#include <QGraphicsScene>
#include <QUndoStack>
#include <QList>
#include <QColor>
#include <QPen>
#include <QBrush>
#include <QPointF>
#include <QElapsedTimer>
#include <algorithm>

class LayerItem;
class LayerManager;
class EraserTool;
class PenStyleTool;
class CalligraphyMode;
class ShapeLibrary;
#include "tools/DrawingTool.h"

// ============================================================
// WhiteboardScene - 白板核心场景
// 管理图层、绘图工具、撤销栈
// ============================================================
class WhiteboardScene : public QGraphicsScene
{
    Q_OBJECT
public:
    enum ToolType {
        Tool_Drawing,   // 统一画笔（含普通/毛笔/楷书/隶书，由 PenStyleTool 负责）
        Tool_Pen,       // 保留兼容：映射到 Tool_Drawing + Style_Normal
        Tool_Brush,     // 保留兼容：映射到 Tool_Drawing + Style_Brush
        Tool_Eraser,    // 橡皮擦
        Tool_Text,      // 文字输入
        Tool_Ruler,     // 直尺
        Tool_Protractor,// 量角器
        Tool_Compass,   // 圆规
        Tool_Shape,     // 形状
        Tool_Select,    // 选择
        Tool_TriangleRuler, // 三角尺
        Tool_Magnifier, // 放大镜
        Tool_Mask,      // 遮罩（聚焦）
        Tool_None
    };

    explicit WhiteboardScene(QObject* parent = nullptr);
    ~WhiteboardScene();

    // 工具管理
    void setCurrentTool(ToolType tool);
    ToolType currentTool() const { return m_currentTool; }

    // 注册外部工具（由MainWindow注入）
    void setActiveTool(DrawingTool* tool);
    DrawingTool* activeTool() const { return m_activeTool; }
    void setPenStyleTool(PenStyleTool* penTool);   // 注入统一画笔工具
    void setEraserTool(EraserTool* eraser);
    EraserTool* eraserTool() const { return m_eraserTool; }

    // Overlay 工具列表（直尺/三角尺/量角器/圆规同时可见）
    void registerOverlayTool(DrawingTool* tool);
    const QList<DrawingTool*>& overlayTools() const { return m_overlayTools; }
    void removeInvisibleOverlayTools()
    {
        m_overlayTools.erase(
            std::remove_if(m_overlayTools.begin(), m_overlayTools.end(),
                           [](DrawingTool* t){ return !t->isVisible(); }),
            m_overlayTools.end());
    }

    // 橡皮擦光标位置
    void setEraserCursorPos(const QPointF& pos) { m_eraserCursorPos = pos; }
    QPointF eraserCursorPos() const { return m_eraserCursorPos; }

    // 形状绘制：设置当前待绘制的形状类型
    void setCurrentShapeType(int shapeType);
    int  currentShapeType() const { return m_currentShapeType; }

    // 注入形状库
    void setShapeLibrary(ShapeLibrary* lib) { m_shapeLibrary = lib; }

    // 撤销/重做
    QUndoStack* undoStack() const { return m_undoStack; }

    // 图层管理
    LayerManager* layerManager() const { return m_layerManager; }

    // 绘图属性（同步给 PenStyleTool）
    void setPenColor(const QColor& color);
    void setPenWidth(qreal width);
    void setBrushOpacity(qreal opacity) { m_brushOpacity = opacity; }
    QColor penColor() const { return m_penColor; }
    qreal penWidth() const { return m_penWidth; }
    qreal brushOpacity() const { return m_brushOpacity; }

    // 清空白板
    void clearAll();

    // 获取当前绘制的path（用于提交到undo）
    void commitCurrentPath();

    // ======== 书法字帖模式 ========
    void setCalligraphyMode(CalligraphyMode* mode);
    CalligraphyMode* calligraphyMode() const { return m_calligraphyMode; }
    void setCalligraphyEnabled(bool enabled);
    bool isCalligraphyEnabled() const { return m_calligraphyEnabled; }

    // 获取书法书写区域（返回 QRectF，null 表示未设置）
    QRectF calligraphyRect() const { return m_calligraphyRect; }
    void setCalligraphyRect(const QRectF& rect);

    // 获取用户书写的所有笔画（供评分使用）
    QList<QList<QPointF>> getUserStrokes() const { return m_userStrokes; }
    // 清除用户笔画记录
    void clearUserStrokes() { m_userStrokes.clear(); }

signals:
    void toolChanged(ToolType tool);
    void strokeFinished();
    // 书法模式：一笔完成（笔画点列表 + 归一化到书写区域的均速）
    void calligraphyStrokeFinished(const QList<QPointF>& stroke);
    // 书法模式：实时速度变化（用于笔宽调节）
    void calligraphySpeedChanged(qreal pixelsPerMs);
    // 书法模式：开关状态变化
    void calligraphyEnabledChanged(bool enabled);

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void setupLayers();
    // 判断是否为画笔模式（交给 PenStyleTool 处理）
    bool isDrawingToolActive() const;

    ToolType            m_currentTool;
    QUndoStack*         m_undoStack;
    LayerManager*       m_layerManager;

    // 外部工具（由MainWindow注入）
    DrawingTool*        m_activeTool;    // Ruler/Protractor/Compass/Text
    QList<DrawingTool*> m_overlayTools;  // 已激活的 overlay 工具（同时可见）
    PenStyleTool*       m_penStyleTool;  // 统一画笔
    EraserTool*         m_eraserTool;
    QPointF             m_eraserCursorPos;  // 橡皮擦光标位置
    CalligraphyMode*    m_calligraphyMode;  // 书法模式
    ShapeLibrary*       m_shapeLibrary;    // 形状库

    // 形状绘制状态
    int     m_currentShapeType;  // 当前选中的形状类型（ShapeType枚举值）
    bool    m_shapeDragging;     // 正在拖拽绘制形状
    QPointF m_shapeStartPos;     // 形状绘制起点
    class QGraphicsRectItem* m_shapePreview; // 形状预览框

    // 绘图属性
    QColor  m_penColor;
    qreal   m_penWidth;
    qreal   m_brushOpacity;

    // 书法字帖模式
    bool    m_calligraphyEnabled;
    QRectF  m_calligraphyRect;  // 书写区域（米字格区域）

    // 书法模式：当前正在书写的笔画点列表（用于评分）
    QList<QPointF>          m_currentStrokePoints;
    // 书法模式：所有已完成的笔画
    QList<QList<QPointF>>   m_userStrokes;
    // 速度感应：计时器 + 上一个点
    QElapsedTimer           m_strokeTimer;
    QPointF                 m_lastPos;
    qreal                   m_currentSpeed;  // px/ms
};

