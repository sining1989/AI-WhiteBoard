#pragma once
#include <QObject>
#include <QString>

// ============================================================
// 插件化设计基础接口
// 所有功能模块均实现此接口，保证插件化 + 工程化设计原则
// ============================================================

class IPlugin
{
public:
    virtual ~IPlugin() = default;
    virtual QString pluginName() const = 0;
    virtual QString pluginVersion() const = 0;
    virtual bool initialize() = 0;
    virtual void shutdown() = 0;
};

// 绘图工具接口
class IDrawingTool
{
public:
    virtual ~IDrawingTool() = default;
    virtual QString toolName() const = 0;
    virtual void onMousePress(const QPointF& pos, Qt::MouseButton btn) = 0;
    virtual void onMouseMove(const QPointF& pos) = 0;
    virtual void onMouseRelease(const QPointF& pos, Qt::MouseButton btn) = 0;
    virtual void onPaint(QPainter* painter) = 0;
    virtual QCursor cursor() const { return Qt::CrossCursor; }
};
