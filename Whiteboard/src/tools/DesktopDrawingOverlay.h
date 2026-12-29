#pragma once
#include <QWidget>
#include <QList>
#include <QPointF>
#include <QColor>
#include <QPainterPath>
#include <QPixmap>
#include <QRectF>
#include "modules/shapes/ShapeLibrary.h"

// ============================================================
// 绘制工具类型
// ============================================================
enum class DesktopToolType {
    Pen,        // 画笔
    Eraser,     // 橡皮擦
    Shape,      // 形状
    Text,       // 文字
    Select      // 选择
};

// ============================================================
// 桌面绘制覆盖层
// 支持画笔、橡皮擦、形状、文本等工具直接在桌面上绘制
// ============================================================
class DesktopDrawingOverlay : public QWidget
{
    Q_OBJECT
public:
    explicit DesktopDrawingOverlay(QWidget* parent = nullptr);
    ~DesktopDrawingOverlay();

    // 自定义全屏显示（不受窗口标志干扰）
    void showFullScreen();

    // 工具设置
    void setToolType(DesktopToolType type);
    DesktopToolType toolType() const { return m_toolType; }

    // 桌面持久模式：true 时 Enter 键只提交文字，不触发 drawingFinished/返回白板
    void setDesktopPersistMode(bool persist) { m_desktopPersistMode = persist; }
    bool desktopPersistMode() const { return m_desktopPersistMode; }
    
    void setPenColor(const QColor& color) { m_penColor = color; }
    QColor penColor() const { return m_penColor; }
    
    void setPenWidth(qreal width) { m_penWidth = width; }
    qreal penWidth() const { return m_penWidth; }
    
    void setShapeType(ShapeType type) { m_shapeType = type; }
    ShapeType shapeType() const { return m_shapeType; }
    
    void setTextContent(const QString& text) { m_textContent = text; }
    
    // 获取绘制的图片
    QPixmap getDrawingPixmap() const { return m_drawingPixmap; }

    // 设置需要"穿透"鼠标事件的区域（FloatingToolBar 所在位置）
    void setPassthroughWidgets(const QList<QWidget*>& widgets) { m_passthroughWidgets = widgets; }
    void addPassthroughWidget(QWidget* w) { if (w) m_passthroughWidgets.append(w); }

signals:
    void drawingFinished(const QPixmap& pixmap);
    void cancelled();

public slots:
    void clearDrawing();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    // 绘制橡皮擦预览
    void drawEraserPreview(QPainter& painter);

    // 穿透检测：全局坐标是否落在 passthroughWidgets 区域内
    bool isInPassthroughArea(const QPoint& globalPos) const;

    // 内嵌文字输入
    void commitTextInput();
    void showTextInputAt(const QPoint& globalPos);

private:
    QPixmap m_drawingPixmap;       // 绘制内容（保存用）
    
    DesktopToolType m_toolType = DesktopToolType::Pen;  // 当前工具类型
    ShapeType m_shapeType = Shape_Line;             // 形状类型
    QColor  m_penColor = Qt::red;       // 画笔颜色
    qreal   m_penWidth = 3.0;           // 笔宽
    QString m_textContent;              // 文本内容
    
    bool    m_isDrawing = false;        // 是否正在绘制
    QPointF m_startPoint;              // 起始点
    QPointF m_currentPoint;            // 当前点
    QPointF m_lastPoint;              // 上一个点
    
    // 画笔路径
    QPainterPath m_currentPath;
    QList<QPainterPath> m_paths;
    QList<QColor> m_pathColors;
    QList<qreal> m_pathWidths;
    QList<DesktopToolType> m_pathTypes;
    
    // 形状
    QList<QRectF> m_shapeRects;
    QList<ShapeType> m_shapeTypes;
    QList<QColor> m_shapeColors;
    QList<qreal> m_shapeWidths;
    
    // 文本
    QList<QPointF> m_textPoints;
    QList<QString> m_texts;
    QList<QColor> m_textColors;

    // 是否处于桌面持久模式（true=桌面模式下 Enter 不触发保存/返回白板）
    bool m_desktopPersistMode = false;

    // 内嵌文字输入
    class QLineEdit* m_textInput = nullptr;
    QPointF m_textInputPoint;

    // 需要穿透鼠标事件的 widget 列表（如 FloatingToolBar）
    QList<QWidget*> m_passthroughWidgets;

    // 任务11 任务1：桌面模式首次进入时的提示文字
    bool m_showDesktopHint = true;
};
