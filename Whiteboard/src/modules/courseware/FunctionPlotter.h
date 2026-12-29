#pragma once

#include <QString>
#include <QColor>
#include <QRectF>
#include <QList>

class WhiteboardScene;
class QGraphicsItem;

// ============================================================
// FunctionPlotter - 把数学公式字符串解析成函数图形
//   支持：+ - * / ^、sin/cos/tan、ln/log、exp、sqrt、abs、常数 pi/e、变量 x
//   输入示例："y = sin(x)" / "y = x^2" / "y = ln(x)" / "y = 2*x + 1"
//   调用 plot() 在 WhiteboardScene 上添加坐标系 + 网格 + 曲线
//   调用 clear() 清除之前绘制的所有图形项
// ============================================================
class FunctionPlotter
{
public:
    // 在 scene 上画坐标系 + 网格 + 曲线
    //   scene       - 目标场景
    //   expression  - 函数表达式（含 "y = ..." 或直接表达式均可）
    //   plotArea    - 绘图区（场景坐标系下的像素矩形）
    //   xRange      - 曲线 x 取值范围（默认 [-10, 10]）
    //   curveColor  - 曲线颜色
    //   label       - 曲线标签（右上角文字）
    // 返回 true 表示绘制成功；失败时（如表达式非法）返回 false
    static bool plot(WhiteboardScene* scene,
                     const QString& expression,
                     const QRectF& plotArea,
                     const QPair<qreal, qreal>& xRange = qMakePair(-10.0, 10.0),
                     const QColor& curveColor = QColor("#1a73e8"),
                     const QString& label = QString());

    // 清除 scene 上由本类绘制的所有图形项
    static void clear(WhiteboardScene* scene);

    // 取出"y = f(x)" 中的 f(x) 部分
    static QString extractRhs(const QString& expression);

    // 校验表达式是否合法（不画图）
    static bool isValid(const QString& expression);
};