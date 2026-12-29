#pragma once
#include <QWidget>
#include <QPixmap>
#include <QPainterPath>
#include <QList>
#include <QPointF>
#include <QColor>
#include <QTimer>
#include <QElapsedTimer>

class QLabel;
class QSlider;
class QPushButton;
class QScrollArea;

// ============================================================
// OugishiCanvas - Ougishi 毛笔书法画布 v2
// 特性：
//   - Catmull-Rom 样条插值（更流畅的笔迹曲线）
//   - 压感模拟（速度+加速度 => 笔宽）
//   - 连绵参数（控制笔画间的过渡飘带）
//   - 飞白：随机纹理条纹
//   - 变换：楷书→签名体（路径变形+连笔飞扬）
//   - 参数修改后实时重绘
// ============================================================
class OugishiCanvas : public QWidget
{
    Q_OBJECT
public:
    enum CalliStyle { StyleKai = 0, StyleCao = 1 };  // 楷书/草书签名体

    explicit OugishiCanvas(QWidget* parent = nullptr);

    // 参数设置（由参数面板调用，立即重绘）
    void setInkDensity(int v);       // 笔脉 1-10：笔宽变化节奏
    void setInkConcentration(int v); // 浓墨 1-10
    void setLightBrush(int v);       // 轻笔 0-10
    void setContinuity(int v);       // 连绵 0-20
    void setBrushWidth(int v);       // 宽度 3-40
    void setRhythm(int v);           // 抑扬 0-100
    void setFeiBai(int v);           // 飞白 0-20

    void transformStyle();
    CalliStyle currentStyle() const { return m_style; }
    void clearCanvas();
    QPixmap toPixmap() const;

signals:
    void styleChanged(CalliStyle s);

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void resizeEvent(QResizeEvent*) override;

private:
    // 采样点（包含时间戳用于速度计算）
    struct SamplePoint {
        QPointF pos;
        qreal   width;
        qreal   alpha;
        qreal   speed;
    };

    struct Stroke {
        QList<SamplePoint> samples;
        CalliStyle  style;
        bool        transformed;
        // 插值后的曲线点序列（用于渲染）
        QList<QPointF> splinePoints;
        QList<qreal>   splineWidths;
        QList<qreal>   splineAlphas;
    };

    // Catmull-Rom 样条插值
    void buildSpline(Stroke& s);
    QPointF catmullRom(const QPointF& p0, const QPointF& p1,
                       const QPointF& p2, const QPointF& p3, qreal t) const;

    // 草书变换：对样条点进行法线偏移 + 控制点扰动
    void applySignatureTransform(Stroke& s);

    // 宽度/透明度计算
    qreal calcWidth(qreal speed, int idx, int total) const;
    qreal calcAlpha(qreal speed) const;

    // 渲染单个笔划
    void renderStroke(QPainter& painter, const Stroke& s);

    // 重建所有笔划并刷新离屏缓冲
    void rebuildOffscreen();

    // 参数
    int  m_inkDensity  = 3;
    int  m_inkConc     = 5;
    int  m_lightBrush  = 0;
    int  m_continuity  = 12;
    int  m_brushWidth  = 15;
    int  m_rhythm      = 70;
    int  m_feiBai      = 0;

    CalliStyle m_style = StyleKai;

    QList<Stroke>   m_strokes;
    Stroke          m_currentStroke;
    bool            m_drawing   = false;
    QPointF         m_lastPoint;
    qreal           m_lastSpeed = 0.0;
    QElapsedTimer   m_strokeTimer;

    QPixmap         m_offscreen;

    // XorShift 随机
    mutable uint    m_rand = 1234567;
    inline uint nextRand() const {
        m_rand ^= m_rand << 13;
        m_rand ^= m_rand >> 17;
        m_rand ^= m_rand << 5;
        return m_rand;
    }
    inline qreal randF() const { return (nextRand() % 10000) / 10000.0; }
    inline qreal randSF() const { return (int(nextRand() % 10000) - 5000) / 5000.0; }
};

// ============================================================
// OugishiPanel - 毛笔书法面板（画布 + 参数控制）
// ============================================================
class OugishiPanel : public QWidget
{
    Q_OBJECT
public:
    explicit OugishiPanel(QWidget* parent = nullptr);

private slots:
    void onTransform();
    void onClear();
    void onSliderChanged();

private:
    void setupUI();
    QSlider* makeSlider(int min, int max, int val, const QString& tip);

    OugishiCanvas* m_canvas = nullptr;

    QSlider* m_slInkDensity  = nullptr;
    QSlider* m_slInkConc     = nullptr;
    QSlider* m_slLightBrush  = nullptr;
    QSlider* m_slContinuity  = nullptr;
    QSlider* m_slWidth       = nullptr;
    QSlider* m_slRhythm      = nullptr;
    QSlider* m_slFeiBai      = nullptr;

    QLabel*  m_lblInkDensity  = nullptr;
    QLabel*  m_lblInkConc     = nullptr;
    QLabel*  m_lblLightBrush  = nullptr;
    QLabel*  m_lblContinuity  = nullptr;
    QLabel*  m_lblWidth       = nullptr;
    QLabel*  m_lblRhythm      = nullptr;
    QLabel*  m_lblFeiBai      = nullptr;

    QPushButton* m_btnTransform = nullptr;
    QPushButton* m_btnFont      = nullptr;
    QPushButton* m_btnClear     = nullptr;
};
