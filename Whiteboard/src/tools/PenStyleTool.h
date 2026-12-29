#pragma once
#include "DrawingTool.h"
#include <QList>
#include <QPointF>
#include <QColor>
#include <QPainterPath>
#include <QGraphicsPathItem>
#include <QPixmap>
#include <QPainter>
#include <QtMath>

// ============================================================
// PenStyleTool - 统一画笔工具
//
// 四种笔触风格，每种风格使用独立的笔触引擎实现：
//   Normal  - 普通钢笔：等宽平滑曲线，圆头圆尾
//   Brush   - 毛笔：速度感应 + 墨迹晕染 + 起收笔锥化
//             提交时自动应用 Ougishi 毛笔书法变换（Catmull-Rom + 签名体）
//   Kai     - 楷书：横细竖粗 + 转折顿笔 + 笔画压扁
//   Li      - 隶书：横画波磔（蚕头雁尾）+ 竖画均匀细
// ============================================================

// ============================================================
// OugishiEngine - Ougishi 毛笔书法核心算法（静态工具，无 UI 依赖）
// 供 PenStyleTool::Style_Brush 在提交笔画时调用
// ============================================================
struct OugishiEngine
{
    // Catmull-Rom 样条插值
    static QPointF catmullRom(const QPointF& p0, const QPointF& p1,
                               const QPointF& p2, const QPointF& p3, qreal t)
    {
        qreal t2 = t*t, t3 = t2*t;
        return 0.5 * (
            (2.0*p1)
            + (-p0 + p2) * t
            + (2.0*p0 - 5.0*p1 + 4.0*p2 - p3) * t2
            + (-p0 + 3.0*p1 - 3.0*p2 + p3)    * t3
        );
    }

    struct SplineResult {
        QList<QPointF> pts;
        QList<qreal>   widths;
        QList<qreal>   alphas;
    };

    // 从采样点构建 Catmull-Rom 样条（steps 控制细分数）
    static SplineResult buildSpline(const QList<QPointF>& samples,
                                    const QList<qreal>&   widths,
                                    const QList<qreal>&   alphas,
                                    int steps = 8)
    {
        SplineResult r;
        int n = samples.size();
        if (n < 1) return r;
        if (n == 1) {
            r.pts    << samples[0];
            r.widths << (widths.isEmpty()  ? 4.0 : widths[0]);
            r.alphas << (alphas.isEmpty()  ? 0.8 : alphas[0]);
            return r;
        }
        if (n == 2) {
            for (int k = 0; k <= steps; ++k) {
                qreal t = qreal(k)/steps;
                r.pts    << samples[0]*(1-t) + samples[1]*t;
                r.widths << (widths.size()>=2 ? widths[0]*(1-t)+widths[1]*t : 4.0);
                r.alphas << (alphas.size()>=2 ? alphas[0]*(1-t)+alphas[1]*t : 0.8);
            }
            return r;
        }
        for (int i = 0; i < n-1; ++i) {
            int i0 = qMax(0,   i-1);
            int i1 = i;
            int i2 = i+1;
            int i3 = qMin(n-1, i+2);
            for (int k = 0; k < steps; ++k) {
                qreal t = qreal(k)/steps;
                r.pts    << catmullRom(samples[i0], samples[i1], samples[i2], samples[i3], t);
                r.widths << (widths.size()>i1 && widths.size()>i2
                             ? widths[i1]*(1-t)+widths[i2]*t : 4.0);
                r.alphas << (alphas.size()>i1 && alphas.size()>i2
                             ? alphas[i1]*(1-t)+alphas[i2]*t : 0.8);
            }
        }
        r.pts    << samples.last();
        r.widths << (widths.isEmpty()  ? 4.0 : widths.last());
        r.alphas << (alphas.isEmpty()  ? 0.8 : alphas.last());
        return r;
    }

    // 草书签名体变换：法线正弦波 + 随机抖动 + 宽度拉伸
    // rhythmAmp: 0~100 → 振幅
    static void applySignatureTransform(SplineResult& sr, qreal rhythmAmp, uint& randState)
    {
        auto nextRand = [&]() -> uint {
            randState ^= randState << 13;
            randState ^= randState >> 17;
            randState ^= randState << 5;
            return randState;
        };
        auto randSF = [&]() -> qreal {
            return (int(nextRand() % 10000) - 5000) / 5000.0;
        };

        int n = sr.pts.size();
        if (n < 3) return;
        qreal amp = rhythmAmp * 0.10 + 2.0;
        for (int i = 1; i < n-1; ++i) {
            QPointF dir = sr.pts[i+1] - sr.pts[i-1];
            qreal len = qSqrt(dir.x()*dir.x() + dir.y()*dir.y());
            if (len < 0.5) continue;
            QPointF normal(-dir.y()/len, dir.x()/len);
            qreal wave   = qSin(i * 0.18) * amp * 0.6;
            qreal jitter = randSF() * amp * 0.4;
            sr.pts[i] += normal * (wave + jitter);

            qreal wFactor = 1.0 + qAbs(qSin(i * 0.25)) * rhythmAmp / 180.0;
            sr.widths[i] = qBound(0.5, sr.widths[i] * wFactor,
                                  sr.widths[i] * 2.2);
        }
    }

    // 将样条点渲染为毛笔笔触图像（输出到 QImage，可用 drawImage 叠加到场景）
    // 返回 QGraphicsItem 可直接加入 scene（使用 PathItem ribbon 方式）
    static QList<QPolygonF> buildRibbon(const SplineResult& sr)
    {
        QList<QPolygonF> ribbons;
        int n = sr.pts.size();
        if (n < 2) return ribbons;
        for (int i = 1; i < n; ++i) {
            QPointF a = sr.pts[i-1];
            QPointF b = sr.pts[i];
            qreal w0 = (i-1 < sr.widths.size()) ? sr.widths[i-1] : 2.0;
            qreal w1 = (i   < sr.widths.size()) ? sr.widths[i]   : w0;
            QPointF dir = b - a;
            qreal len = qSqrt(dir.x()*dir.x() + dir.y()*dir.y());
            if (len < 0.2) continue;
            QPointF norm(-dir.y()/len, dir.x()/len);
            QPolygonF poly;
            poly << a + norm*(w0*0.5)
                 << b + norm*(w1*0.5)
                 << b - norm*(w1*0.5)
                 << a - norm*(w0*0.5);
            ribbons.append(poly);
        }
        return ribbons;
    }
};
class PenStyleTool : public DrawingTool
{
    Q_OBJECT
public:
    enum PenStyle {
        Style_Normal = 0,
        Style_Brush,     // 毛笔
        Style_Kai,       // 楷书
        Style_Li,        // 隶书
        Style_Highlight, // 荧光笔：宽扁半透明笔触
    };
    Q_ENUM(PenStyle)

    explicit PenStyleTool(WhiteboardScene* scene, QObject* parent = nullptr);

    QString name() const override { return "画笔"; }
    void activate() override {}
    void deactivate() override;

    void onMousePress  (const QPointF& pos, Qt::MouseButton btn) override;
    void onMouseMove   (const QPointF& pos) override;
    void onMouseRelease(const QPointF& pos, Qt::MouseButton btn) override;
    void onPaintOverlay(QPainter* painter, const QRectF& rect) override;

    // 风格 & 参数设置
    void   setPenStyle (PenStyle s)          { m_style = s; }
    PenStyle penStyle  () const              { return m_style; }
    void   setColor    (const QColor& c)     { m_color = c; }
    QColor penColor    () const              { return m_color; }   // getter
    void   setBaseWidth(qreal w)             { m_baseWidth = qBound(1.0, w, 60.0); }
    qreal  penWidth    () const              { return m_baseWidth; }  // getter
    void   setOpacity  (qreal op)            { m_opacity = qBound(0.1, op, 1.0); }

    // Ougishi 毛笔参数（Style_Brush 生效）
    void   setOugishiRhythm (int v) { m_ougishiRhythm  = qBound(0,  v, 100); }
    void   setOugishiFeiBai (int v) { m_ougishiFeiBai   = qBound(0,  v, 20);  }
    void   setOugishiTransform(bool v) { m_ougishiTransform = v; }
    int    ougishiRhythm()  const { return m_ougishiRhythm; }
    int    ougishiFeiBai()  const { return m_ougishiFeiBai; }
    bool   ougishiTransform() const { return m_ougishiTransform; }

    // 预设风格参数（工具栏快速切换时调用）
    static void applyPreset(PenStyleTool* tool, PenStyle style);

private:
    // ---- 笔触引擎接口 ----
    // 计算某采样点的宽度（半宽）和透明度
    struct WidthOpacity {
        qreal width;    // 半宽
        qreal opacity;  // 透明度（0~1）
    };
    virtual WidthOpacity calcWidthOpacity(PenStyle style,
                                           int pointIndex,
                                           const QPointF& pos,
                                           const QPointF& prevPos,
                                           const QPointF& nextPos,
                                           qreal velocityEMA,
                                           qreal totalLength,
                                           qreal progress,
                                           qreal dirAngle,
                                           qreal vertRatio,
                                           qreal turnAngle) const;

    // ---- 路径构建 ----
    // 构建变宽封闭轮廓（支持贝塞尔平滑端点）
    QPainterPath buildContour(const QList<QPointF>& pts,
                               const QList<qreal>&   widths) const;

    // 起笔/收笔锥化（毛笔特征：起收笔渐细）
    QList<qreal> applyTaper(QList<qreal> widths, qreal taperLen) const;

    // ---- 笔画提交 ----
    void commitStroke();
    void renderStartDot();

    // ---- 状态 ----
    PenStyle    m_style;
    QColor      m_color;
    qreal       m_baseWidth;  // 基础半宽（视觉直径基准）
    qreal       m_opacity;

    bool        m_drawing;
    QPointF     m_lastPos;
    qreal       m_lastVelocity;   // EMA 平滑速度
    qreal       m_totalLength;    // 累计笔画长度

    // Ougishi 毛笔参数
    int   m_ougishiRhythm    = 70;    // 抑扬 0-100
    int   m_ougishiFeiBai    = 2;     // 飞白 0-20
    bool  m_ougishiTransform = true;  // 是否应用签名体变换
    mutable uint m_ougishiRand = 987654321u;

    struct SamplePoint {
        QPointF pos;
        qreal   halfWidth;   // 半宽
        qreal   opacity;
    };
    QList<SamplePoint>  m_samples;    // 当前笔画采样

    QGraphicsPathItem*  m_previewItem;   // 实时预览

    // 楷书/隶书方向计算缓存
    qreal m_prevDirAngle;
    qreal m_accumAngle;   // 累计转折角（用于顿笔检测）
};

