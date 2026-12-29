#include "FunctionPlotter.h"
#include "core/WhiteboardScene.h"

#include <QGraphicsScene>
#include <QGraphicsItem>
#include <QGraphicsLineItem>
#include <QGraphicsRectItem>
#include <QGraphicsSimpleTextItem>
#include <QPainterPath>
#include <QFont>
#include <QtMath>
#include <cmath>
#include <limits>
#include <functional>

// ============================================================
// FunctionPlotter 实现
//   简易递归下降解析器，支持：+ - * / ^ sin cos tan asin acos atan
//                              ln log exp sqrt abs cbrt，常数 pi/e，变量 x
// ============================================================

namespace {

// ── Token 类型 ─────────────────────────────────────────────
struct Tok {
    enum Type { Num, Ident, Op, End } type;
    double   num  = 0.0;     // 数字值
    QString  s;              // 标识符（函数名/变量 x / 常数 pi e）
    QChar    op;             // 运算符：+ - * / ^ ( ) , =
    int      pos = 0;        // 在源串中的位置（用于错误报告）
};

// 词法分析：把表达式切成 token
QList<Tok> tokenize(const QString& src, QString& err)
{
    QList<Tok> out;
    int n = src.length();
    int i = 0;
    while (i < n) {
        QChar c = src[i];
        if (c.isSpace()) { ++i; continue; }
        if (c.isDigit() || (c == '.' && i+1 < n && src[i+1].isDigit())) {
            int j = i;
            bool dot = false;
            while (j < n && (src[j].isDigit() || (src[j] == '.' && !dot))) {
                if (src[j] == '.') dot = true;
                ++j;
            }
            // 指数部分（可选，如 1e-3）
            if (j < n && (src[j] == 'e' || src[j] == 'E') && j+1 < n
                && (src[j+1].isDigit() || src[j+1] == '+' || src[j+1] == '-')) {
                ++j;
                if (src[j] == '+' || src[j] == '-') ++j;
                while (j < n && src[j].isDigit()) ++j;
            }
            bool ok = false;
            double v = src.mid(i, j-i).toDouble(&ok);
            if (!ok) { err = QString("无效数字在位置 %1: '%2'").arg(i).arg(src.mid(i, j-i)); return {}; }
            Tok t; t.type = Tok::Num; t.num = v; t.pos = i;
            out.append(t);
            i = j;
            continue;
        }
        if (c.isLetter() || c == '_') {
            int j = i;
            while (j < n && (src[j].isLetter() || src[j].isDigit() || src[j] == '_')) ++j;
            Tok t; t.type = Tok::Ident; t.s = src.mid(i, j-i).toLower(); t.pos = i;
            out.append(t);
            i = j;
            continue;
        }
        if (c == '+' || c == '-' || c == '*' || c == '/' || c == '^'
            || c == '(' || c == ')' || c == ',' || c == '=') {
            Tok t; t.type = Tok::Op; t.op = c; t.pos = i;
            out.append(t);
            ++i;
            continue;
        }
        err = QString("无法识别的字符 '%1' 在位置 %2").arg(c).arg(i);
        return {};
    }
    Tok t; t.type = Tok::End; t.pos = n;
    out.append(t);
    return out;
}

// 函数 / 常数查找
double callFunc(const QString& name, double v, QString& err)
{
    if (name == "sin") return std::sin(v);
    if (name == "cos") return std::cos(v);
    if (name == "tan") return std::tan(v);
    if (name == "asin") return std::asin(v);
    if (name == "acos") return std::acos(v);
    if (name == "atan") return std::atan(v);
    if (name == "sinh") return std::sinh(v);
    if (name == "cosh") return std::cosh(v);
    if (name == "tanh") return std::tanh(v);
    if (name == "ln")   return std::log(v);
    if (name == "log")  return std::log10(v);
    if (name == "log2") return std::log2(v);
    if (name == "exp")  return std::exp(v);
    if (name == "sqrt") return std::sqrt(v);
    if (name == "cbrt") return std::cbrt(v);
    if (name == "abs")  return std::fabs(v);
    if (name == "floor")return std::floor(v);
    if (name == "ceil") return std::ceil(v);
    if (name == "round")return std::round(v);
    err = QString("未知函数 '%1'").arg(name);
    return std::numeric_limits<double>::quiet_NaN();
}

// ── 递归下降求值 ──────────────────────────────────────
// 表达式 = 项 { ('+' | '-') 项 }
// 项     = 因子 { ('*' | '/') 因子 }
// 因子   = 一元 { '^' 一元 }            // 右结合
// 一元   = ('-' | '+') 一元 | 原子
// 原子   = 数字 | 'x' | 常数 | 函数调用 | '(' 表达式 ')'

const Tok& peek(const QList<Tok>& t, int i) {
    static Tok endTok; endTok.type = Tok::End;
    return i < t.size() ? t[i] : endTok;
}

bool consume(QList<Tok>& t, int& i, QChar op) {
    if (i < t.size() && t[i].type == Tok::Op && t[i].op == op) { ++i; return true; }
    return false;
}

double evalExpr(QList<Tok>& t, int& i, double x, QString& err);
double evalTerm(QList<Tok>& t, int& i, double x, QString& err);
double evalFactor(QList<Tok>& t, int& i, double x, QString& err);
double evalUnary(QList<Tok>& t, int& i, double x, QString& err);
double evalAtom(QList<Tok>& t, int& i, double x, QString& err);

double evalExpr(QList<Tok>& t, int& i, double x, QString& err) {
    double v = evalTerm(t, i, x, err);
    if (!err.isEmpty()) return 0;
    while (i < t.size() && t[i].type == Tok::Op && (t[i].op == '+' || t[i].op == '-')) {
        QChar op = t[i].op; ++i;
        double r = evalTerm(t, i, x, err);
        if (!err.isEmpty()) return 0;
        if (op == '+') v += r; else v -= r;
    }
    return v;
}

double evalTerm(QList<Tok>& t, int& i, double x, QString& err) {
    double v = evalFactor(t, i, x, err);
    if (!err.isEmpty()) return 0;
    while (i < t.size() && t[i].type == Tok::Op && (t[i].op == '*' || t[i].op == '/')) {
        QChar op = t[i].op; ++i;
        double r = evalFactor(t, i, x, err);
        if (!err.isEmpty()) return 0;
        if (op == '*') {
            v *= r;
        } else {
            if (std::fabs(r) < 1e-15) { err = "除以 0"; return 0; }
            v /= r;
        }
    }
    return v;
}

// ^ 右结合：a^b^c = a^(b^c)
double evalFactor(QList<Tok>& t, int& i, double x, QString& err) {
    double v = evalUnary(t, i, x, err);
    if (!err.isEmpty()) return 0;
    if (i < t.size() && t[i].type == Tok::Op && t[i].op == '^') {
        ++i;
        double r = evalFactor(t, i, x, err);  // 右结合
        if (!err.isEmpty()) return 0;
        v = std::pow(v, r);
    }
    return v;
}

double evalUnary(QList<Tok>& t, int& i, double x, QString& err) {
    if (i < t.size() && t[i].type == Tok::Op && t[i].op == '-') { ++i; return -evalUnary(t, i, x, err); }
    if (i < t.size() && t[i].type == Tok::Op && t[i].op == '+') { ++i; return  evalUnary(t, i, x, err); }
    return evalAtom(t, i, x, err);
}

double evalAtom(QList<Tok>& t, int& i, double x, QString& err) {
    if (i >= t.size()) { err = "意外的表达式结尾"; return 0; }
    const Tok& tk = t[i];
    if (tk.type == Tok::Num) { ++i; return tk.num; }
    if (tk.type == Tok::Ident) {
        QString name = tk.s; ++i;
        // 函数调用
        if (i < t.size() && t[i].type == Tok::Op && t[i].op == '(') {
            ++i;
            double arg = evalExpr(t, i, x, err);
            if (!err.isEmpty()) return 0;
            if (!consume(t, i, ')')) { err = "缺少 ')'"; return 0; }
            return callFunc(name, arg, err);
        }
        // 常数 / 变量
        if (name == "x") return x;
        if (name == "pi") return M_PI;
        if (name == "e")  return M_E;
        err = QString("未知标识符 '%1'").arg(name);
        return 0;
    }
    if (tk.type == Tok::Op && tk.op == '(') {
        ++i;
        double v = evalExpr(t, i, x, err);
        if (!err.isEmpty()) return 0;
        if (!consume(t, i, ')')) { err = "缺少 ')'"; return 0; }
        return v;
    }
    err = QString("意外的 token '%1' 在位置 %2").arg(tk.s.isEmpty() ? QString(tk.op) : tk.s).arg(tk.pos);
    return 0;
}

// 求值整段表达式，返回 std::function<double(double)>
std::function<double(double)> compile(const QString& expr, QString& err)
{
    QList<Tok> t = tokenize(expr, err);
    if (!err.isEmpty()) return nullptr;
    // 去掉结尾 'End' 之前的任何 '='（"y=..." 已剥掉 RHS，理论上不应有）
    return [t](double x) mutable -> double {
        int idx = 0;
        QString localErr;
        double v = evalExpr(t, idx, x, localErr);
        if (!localErr.isEmpty()) return std::numeric_limits<double>::quiet_NaN();
        return v;
    };
}

} // namespace

// ============================================================
// 公开 API
// ============================================================

QString FunctionPlotter::extractRhs(const QString& expression)
{
    QString s = expression.trimmed();
    // 去前缀 "y = " / "f(x) = " / "y(x) = "
    int eq = s.indexOf('=');
    if (eq >= 0) s = s.mid(eq + 1).trimmed();
    return s;
}

bool FunctionPlotter::isValid(const QString& expression)
{
    QString err;
    auto fn = compile(extractRhs(expression), err);
    return !err.isEmpty() ? false : (fn != nullptr);
}

bool FunctionPlotter::plot(WhiteboardScene* scene,
                           const QString& expression,
                           const QRectF& plotArea,
                           const QPair<qreal, qreal>& xRange,
                           const QColor& curveColor,
                           const QString& label)
{
    if (!scene) return false;
    QString err;
    QString rhs = extractRhs(expression);
    auto fn = compile(rhs, err);
    if (!fn) {
        qWarning("FunctionPlotter: parse failed: %s", qPrintable(err));
        return false;
    }

    // ── 计算坐标映射 ────────────────────────────────────────
    //   视图区域 [plotArea.left(), plotArea.right()] 映射到 xRange
    //   y 自动归一化（按 xRange 内 f 的最大最小值确定 yRange）
    //   为求简洁：先在 xRange 内采样算出 yMin/yMax（排除 inf/nan），再画曲线
    const qreal xMin = xRange.first;
    const qreal xMax = xRange.second;
    const int   samples = 401;  // 采样点数

    QVector<qreal> ys;
    ys.reserve(samples);
    qreal yMin =  std::numeric_limits<double>::infinity();
    qreal yMax = -std::numeric_limits<double>::infinity();
    for (int k = 0; k < samples; ++k) {
        qreal xv = xMin + (xMax - xMin) * qreal(k) / (samples - 1);
        qreal yv = fn(xv);
        if (!std::isfinite(yv)) continue;
        ys.append(yv);
        if (yv < yMin) yMin = yv;
        if (yv > yMax) yMax = yv;
    }
    // y 范围无效（曲线全空） → 给个默认 [-1, 1]
    if (yMin > yMax) { yMin = -1.0; yMax = 1.0; }
    // 留 8% padding 上下
    qreal yPad = (yMax - yMin) * 0.08;
    if (yPad < 0.5) yPad = 0.5;
    yMin -= yPad;
    yMax += yPad;

    auto toSceneX = [&](qreal xv) -> qreal {
        return plotArea.left() + (xv - xMin) / (xMax - xMin) * plotArea.width();
    };
    auto toSceneY = [&](qreal yv) -> qreal {
        return plotArea.bottom() - (yv - yMin) / (yMax - yMin) * plotArea.height();
    };

    // ── 1. 绘图区背景（极淡蓝填充，可选） ──────────────────
    QGraphicsRectItem* bg = scene->addRect(plotArea, QPen(Qt::NoPen),
                                            QBrush(QColor(245, 250, 255)));
    bg->setZValue(50);
    bg->setData(0, "FunctionPlotterItem");

    // ── 2. 网格线（每 1 单位画一条浅灰线） ────────────────
    qreal xStep = 1.0;
    while ((xMax - xMin) / xStep > 20) xStep *= 2;
    QPen gridPen(QColor(220, 230, 240), 0);
    gridPen.setCosmetic(true);
    for (qreal gx = std::ceil(xMin); gx <= xMax; gx += xStep) {
        QGraphicsLineItem* l = scene->addLine(
            toSceneX(gx), plotArea.top(),
            toSceneX(gx), plotArea.bottom(),
            gridPen);
        l->setZValue(60);
        l->setData(0, "FunctionPlotterItem");
    }
    qreal yStep = 1.0;
    while ((yMax - yMin) / yStep > 16) yStep *= 2;
    for (qreal gy = std::ceil(yMin); gy <= yMax; gy += yStep) {
        QGraphicsLineItem* l = scene->addLine(
            plotArea.left(),  toSceneY(gy),
            plotArea.right(), toSceneY(gy),
            gridPen);
        l->setZValue(60);
        l->setData(0, "FunctionPlotterItem");
    }

    // ── 3. 坐标轴（x 轴和 y 轴，黑色粗线） ────────────────
    QPen axisPen(QColor(60, 60, 60), 1.5);
    axisPen.setCosmetic(true);
    qreal xAxisY = toSceneY(0);
    qreal yAxisX = toSceneX(0);
    bool xAxisVisible = (xAxisY >= plotArea.top() && xAxisY <= plotArea.bottom());
    bool yAxisVisible = (yAxisX >= plotArea.left() && yAxisX <= plotArea.right());
    QGraphicsLineItem* xAxis = nullptr;
    QGraphicsLineItem* yAxis = nullptr;
    if (xAxisVisible) {
        xAxis = scene->addLine(plotArea.left(), xAxisY, plotArea.right(), xAxisY, axisPen);
        xAxis->setZValue(70);
        xAxis->setData(0, "FunctionPlotterItem");
    }
    if (yAxisVisible) {
        yAxis = scene->addLine(yAxisX, plotArea.top(), yAxisX, plotArea.bottom(), axisPen);
        yAxis->setZValue(70);
        yAxis->setData(0, "FunctionPlotterItem");
    }

    // ── 4. 曲线（断开 inf/nan） ────────────────────────────
    QPainterPath path;
    bool inPath = false;
    for (int k = 0; k < samples; ++k) {
        qreal xv = xMin + (xMax - xMin) * qreal(k) / (samples - 1);
        qreal yv = fn(xv);
        if (!std::isfinite(yv) || std::fabs(yv) > 1e8) {
            inPath = false;  // 断开
            continue;
        }
        qreal sx = toSceneX(xv);
        qreal sy = toSceneY(yv);
        if (!inPath) { path.moveTo(sx, sy); inPath = true; }
        else          { path.lineTo(sx, sy); }
    }
    QGraphicsPathItem* curve = scene->addPath(path);
    QPen curvePen(curveColor, 2.5);
    curvePen.setCosmetic(true);
    curve->setPen(curvePen);
    curve->setBrush(Qt::NoBrush);
    curve->setZValue(80);
    curve->setData(0, "FunctionPlotterItem");

    // ── 5. 标签 / 公式文字（右上角） ───────────────────────
    if (!label.isEmpty()) {
        QGraphicsSimpleTextItem* ti = scene->addSimpleText(label);
        QFont f = ti->font();
        f.setPointSizeF(qMax(8.0, plotArea.height() / 30.0));
        f.setBold(true);
        ti->setFont(f);
        ti->setBrush(QBrush(curveColor));
        ti->setZValue(90);
        ti->setData(0, "FunctionPlotterItem");
        // 调整位置：右上角内缩
        QRectF tb = ti->boundingRect();
        ti->setPos(plotArea.right() - tb.width() - 8,
                   plotArea.top() + 6);
    }

    // ── 6. 边界框 ──────────────────────────────────────────
    QGraphicsRectItem* border = scene->addRect(plotArea, QPen(QColor(180, 200, 220), 1), QBrush(Qt::NoBrush));
    border->setZValue(65);
    border->setData(0, "FunctionPlotterItem");

    return true;
}

void FunctionPlotter::clear(WhiteboardScene* scene)
{
    if (!scene) return;
    // 用 data(0) 标记识别本类添加的图元
    QList<QGraphicsItem*> all = scene->items();
    for (QGraphicsItem* it : all) {
        if (it && it->data(0).toString() == "FunctionPlotterItem") {
            scene->removeItem(it);
            delete it;
        }
    }
}