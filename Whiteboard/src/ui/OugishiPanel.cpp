#include "OugishiPanel.h"

#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QSlider>
#include <QPushButton>
#include <QtMath>
#include <QElapsedTimer>

// ─────────────────────────────────────────────────────────────────────────────
// OugishiCanvas  实现
// ─────────────────────────────────────────────────────────────────────────────

OugishiCanvas::OugishiCanvas(QWidget* parent)
    : QWidget(parent)
{
    setMinimumSize(300, 400);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMouseTracking(true);
    setCursor(Qt::CrossCursor);
    m_offscreen = QPixmap(size());
    m_offscreen.fill(Qt::white);
}

void OugishiCanvas::setInkDensity(int v)  { m_inkDensity = v; rebuildOffscreen(); }
void OugishiCanvas::setInkConcentration(int v) { m_inkConc = v; rebuildOffscreen(); }
void OugishiCanvas::setLightBrush(int v)  { m_lightBrush = v; rebuildOffscreen(); }
void OugishiCanvas::setContinuity(int v)  { m_continuity = v; rebuildOffscreen(); }
void OugishiCanvas::setBrushWidth(int v)  { m_brushWidth = v;
    for (auto& s : m_strokes) buildSpline(s);
    rebuildOffscreen(); }
void OugishiCanvas::setRhythm(int v)      { m_rhythm = v;
    for (auto& s : m_strokes) buildSpline(s);
    rebuildOffscreen(); }
void OugishiCanvas::setFeiBai(int v)      { m_feiBai = v; rebuildOffscreen(); }

void OugishiCanvas::clearCanvas()
{
    m_strokes.clear();
    m_currentStroke.samples.clear();
    m_currentStroke.splinePoints.clear();
    m_drawing = false;
    m_offscreen = QPixmap(size().isEmpty() ? QSize(400, 600) : size());
    m_offscreen.fill(Qt::white);
    update();
}

QPixmap OugishiCanvas::toPixmap() const { return m_offscreen; }

// ── Catmull-Rom 插值（单段 0..1） ────────────────────────────────────────────
QPointF OugishiCanvas::catmullRom(const QPointF& p0, const QPointF& p1,
                                   const QPointF& p2, const QPointF& p3,
                                   qreal t) const
{
    qreal t2 = t * t, t3 = t2 * t;
    return 0.5 * (
        (2.0 * p1)
        + (-p0 + p2) * t
        + (2.0*p0 - 5.0*p1 + 4.0*p2 - p3) * t2
        + (-p0 + 3.0*p1 - 3.0*p2 + p3) * t3
    );
}

// ── 从采样点构建样条 ─────────────────────────────────────────────────────────
void OugishiCanvas::buildSpline(Stroke& s)
{
    s.splinePoints.clear();
    s.splineWidths.clear();
    s.splineAlphas.clear();

    int n = s.samples.size();
    if (n < 1) return;
    if (n == 1) {
        s.splinePoints  << s.samples[0].pos;
        s.splineWidths  << s.samples[0].width;
        s.splineAlphas  << s.samples[0].alpha;
        return;
    }
    if (n == 2) {
        // 两点：直线中插3个点
        for (int k = 0; k <= 4; ++k) {
            qreal t = k / 4.0;
            s.splinePoints  << (s.samples[0].pos * (1-t) + s.samples[1].pos * t);
            s.splineWidths  << (s.samples[0].width * (1-t) + s.samples[1].width * t);
            s.splineAlphas  << (s.samples[0].alpha * (1-t) + s.samples[1].alpha * t);
        }
        return;
    }

    // 连绵参数决定每段插值细分数（越高越流畅，但点越多）
    int steps = qMax(3, m_continuity / 2);

    for (int i = 0; i < n - 1; ++i) {
        int i0 = qMax(0, i - 1);
        int i1 = i;
        int i2 = i + 1;
        int i3 = qMin(n - 1, i + 2);

        for (int k = 0; k < steps; ++k) {
            qreal t  = qreal(k) / steps;
            QPointF pt = catmullRom(s.samples[i0].pos, s.samples[i1].pos,
                                    s.samples[i2].pos, s.samples[i3].pos, t);
            qreal w = s.samples[i1].width * (1 - t) + s.samples[i2].width * t;
            qreal a = s.samples[i1].alpha * (1 - t) + s.samples[i2].alpha * t;
            s.splinePoints << pt;
            s.splineWidths << w;
            s.splineAlphas << a;
        }
    }
    // 最后一个点
    s.splinePoints << s.samples.last().pos;
    s.splineWidths << s.samples.last().width;
    s.splineAlphas << s.samples.last().alpha;
}

// ── 草书/签名变换：法线偏移 + 韵扬随机扰动 ────────────────────────────────
void OugishiCanvas::applySignatureTransform(Stroke& s)
{
    int n = s.splinePoints.size();
    if (n < 2) return;

    // 各点沿法线方向做正弦波 + 随机偏移，模拟签名飞扬感
    qreal amp = m_rhythm * 0.12 + 3.0;   // 抑扬参数控制振幅
    for (int i = 1; i < n - 1; ++i) {
        QPointF dir = s.splinePoints[i+1] - s.splinePoints[i-1];
        qreal len = qSqrt(dir.x()*dir.x() + dir.y()*dir.y());
        if (len < 0.5) continue;
        QPointF normal(-dir.y()/len, dir.x()/len);

        // 正弦漂移（连续性好）
        qreal wave = qSin(i * 0.18) * amp * 0.6;
        // 随机抖动
        qreal jitter = randSF() * amp * 0.4;
        s.splinePoints[i] += normal * (wave + jitter);

        // 宽度也随韵扬拉伸（签名笔划更有力）
        qreal wFactor = 1.0 + qAbs(qSin(i * 0.25)) * m_rhythm / 180.0;
        s.splineWidths[i] = qBound(0.5, s.splineWidths[i] * wFactor, qreal(m_brushWidth * 2.2));
    }
}

// ── 宽度/透明度计算 ──────────────────────────────────────────────────────────
qreal OugishiCanvas::calcWidth(qreal speed, int idx, int total) const
{
    // 基础宽度
    qreal base = m_brushWidth * 0.75;
    // 速度越快越细（模拟用力快速书写变细）
    qreal speedF = qBound(0.18, 1.0 - speed / 130.0, 1.0);
    // 轻笔：整体细化
    qreal lightF = 1.0 - m_lightBrush * 0.065;
    // 笔脉：沿笔划长度做正弦宽度节奏（起笔重→中间细→收笔重）
    qreal phaseF = 1.0;
    if (total > 2) {
        qreal ratio = qreal(idx) / (total - 1);
        // 笔脉参数控制节奏振幅
        qreal veinsAmp = m_inkDensity * 0.04;
        // 起笔/收笔重，中间可细
        phaseF = 1.0 - veinsAmp * qSin(ratio * M_PI) * 0.5
                     + veinsAmp * qSin(ratio * M_PI * (1 + m_inkDensity / 5.0)) * 0.3;
    }
    // 抑扬：随机抖动
    qreal jitter = 1.0 + randSF() * m_rhythm / 400.0;
    return qMax(0.8, base * speedF * lightF * phaseF * jitter);
}

qreal OugishiCanvas::calcAlpha(qreal speed) const
{
    // 浓墨参数
    qreal base = 0.50 + m_inkConc * 0.045;
    // 飞白：随机断墨
    if (m_feiBai > 0 && randF() < m_feiBai / 22.0) {
        base *= 0.15 + randF() * 0.35;
    }
    // 速度快时墨淡
    base *= qBound(0.45, 1.0 - speed / 220.0, 1.0);
    return qBound(0.12, base, 1.0);
}

// ── 渲染单个笔划 ─────────────────────────────────────────────────────────────
void OugishiCanvas::renderStroke(QPainter& painter, const Stroke& s)
{
    const QList<QPointF>& pts   = s.splinePoints;
    const QList<qreal>&   widths = s.splineWidths;
    const QList<qreal>&   alphas = s.splineAlphas;

    int n = pts.size();
    if (n < 1) return;

    // 墨色（浓墨参数 → 颜色深浅）
    int inkDark = qMax(0, 18 - m_inkConc * 2);

    if (n == 1) {
        qreal w = widths.isEmpty() ? m_brushWidth * 0.4 : widths[0] * 0.5;
        qreal a = alphas.isEmpty() ? 0.7 : alphas[0];
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(inkDark, inkDark, inkDark,
                                static_cast<int>(qBound(0.0, a, 1.0) * 255)));
        painter.drawEllipse(pts[0], w, w);
        return;
    }

    // Ribbon 渲染：每段两侧法线构造四边形 + 起/收笔圆头
    for (int i = 1; i < n; ++i) {
        QPointF a = pts[i-1];
        QPointF b = pts[i];
        qreal w0 = (i-1 < widths.size()) ? widths[i-1] : m_brushWidth * 0.4;
        qreal w1 = (i   < widths.size()) ? widths[i]   : w0;
        qreal al = (i   < alphas.size()) ? alphas[i]   : 0.7;

        // 飞白：随机跳过
        if (m_feiBai > 0 && randF() < m_feiBai / 35.0) continue;

        QPointF dir = b - a;
        qreal len = qSqrt(dir.x()*dir.x() + dir.y()*dir.y());
        if (len < 0.3) continue;

        QPointF normal(-dir.y() / len, dir.x() / len);

        QPointF p0 = a + normal * (w0 * 0.5);
        QPointF p1 = a - normal * (w0 * 0.5);
        QPointF p2 = b - normal * (w1 * 0.5);
        QPointF p3 = b + normal * (w1 * 0.5);

        int alpha255 = static_cast<int>(qBound(0.0, al, 1.0) * 255);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(inkDark, inkDark, inkDark, alpha255));

        QPolygonF poly;
        poly << p0 << p3 << p2 << p1;
        painter.drawPolygon(poly);

        // 起笔圆头
        if (i == 1) {
            painter.drawEllipse(a, w0 * 0.5, w0 * 0.5);
        }
        // 收笔圆头
        if (i == n - 1) {
            painter.drawEllipse(b, w1 * 0.5, w1 * 0.5);
        }
    }

    // 飞白纹理：在笔划上叠加细纵纹
    if (m_feiBai >= 4) {
        int feiLines = m_feiBai / 3;
        for (int f = 0; f < feiLines && n > 1; ++f) {
            int idx = int(randF() * (n - 2));
            QPointF mid = (pts[idx] + pts[idx+1]) * 0.5;
            QPointF dir = pts[idx+1] - pts[idx];
            qreal len = qSqrt(dir.x()*dir.x() + dir.y()*dir.y());
            if (len < 1.0) continue;
            QPointF norm(-dir.y()/len, dir.x()/len);
            qreal ow = (idx < widths.size()) ? widths[idx] * 0.35 : 2.0;
            QColor feiColor(255, 255, 255, 80 + int(randF()*60));
            painter.setPen(QPen(feiColor, qMax(0.4, ow)));
            qreal seg = qMin(12.0, len * 0.8);
            QPointF dUnit = dir / len;
            painter.drawLine(mid - dUnit*seg*0.5 + norm*ow*0.2,
                             mid + dUnit*seg*0.5 + norm*ow*0.2);
        }
    }
}

// ── 重建整个离屏缓冲 ─────────────────────────────────────────────────────────
void OugishiCanvas::rebuildOffscreen()
{
    m_offscreen.fill(Qt::white);
    QPainter p(&m_offscreen);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    for (const Stroke& s : m_strokes) {
        renderStroke(p, s);
    }
    update();
}

// ── paintEvent ───────────────────────────────────────────────────────────────
void OugishiCanvas::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.drawPixmap(0, 0, m_offscreen);

    // 实时预览当前笔划
    if (m_drawing && m_currentStroke.splinePoints.size() >= 2) {
        renderStroke(p, m_currentStroke);
    }
}

// ── resizeEvent ──────────────────────────────────────────────────────────────
void OugishiCanvas::resizeEvent(QResizeEvent* e)
{
    QPixmap newPixmap(e->size());
    newPixmap.fill(Qt::white);
    QPainter p(&newPixmap);
    p.drawPixmap(0, 0, m_offscreen);
    m_offscreen = newPixmap;
    QWidget::resizeEvent(e);
}

// ── 鼠标事件 ─────────────────────────────────────────────────────────────────
void OugishiCanvas::mousePressEvent(QMouseEvent* e)
{
    if (e->button() != Qt::LeftButton) return;
    m_drawing = true;
    m_lastPoint = e->pos();
    m_lastSpeed = 0.0;
    m_strokeTimer.start();

    m_currentStroke.samples.clear();
    m_currentStroke.splinePoints.clear();
    m_currentStroke.splineWidths.clear();
    m_currentStroke.splineAlphas.clear();
    m_currentStroke.style = m_style;
    m_currentStroke.transformed = false;

    SamplePoint sp;
    sp.pos   = e->pos();
    sp.speed = 0.0;
    sp.width = m_brushWidth * 0.55;  // 起笔偏细
    sp.alpha = 0.55 + m_inkConc * 0.04;
    m_currentStroke.samples.append(sp);

    buildSpline(m_currentStroke);
    update();
}

void OugishiCanvas::mouseMoveEvent(QMouseEvent* e)
{
    if (!m_drawing) return;
    QPointF cur  = e->pos();
    QPointF delta = cur - m_lastPoint;
    qreal speed = qSqrt(delta.x()*delta.x() + delta.y()*delta.y());

    // 最小采样间距（连绵参数）
    qreal minDist = qMax(1.5, m_continuity * 0.35);
    if (speed < minDist) return;

    m_lastSpeed = speed;

    int idx   = m_currentStroke.samples.size();
    int total = qMax(idx + 1, 10);
    qreal w = calcWidth(speed, idx, total);
    qreal a = calcAlpha(speed);

    SamplePoint sp;
    sp.pos   = cur;
    sp.speed = speed;
    sp.width = w;
    sp.alpha = a;
    m_currentStroke.samples.append(sp);
    m_lastPoint = cur;

    // 增量样条（只重建末尾几个点对应段）
    buildSpline(m_currentStroke);
    update();
}

void OugishiCanvas::mouseReleaseEvent(QMouseEvent* e)
{
    if (!m_drawing || e->button() != Qt::LeftButton) return;
    m_drawing = false;

    if (!m_currentStroke.samples.isEmpty()) {
        // 收笔：最后一点变细变淡
        SamplePoint last;
        last.pos   = e->pos();
        last.speed = m_lastSpeed;
        last.width = m_brushWidth * 0.12;
        last.alpha = 0.2;
        if (last.pos != m_currentStroke.samples.last().pos) {
            m_currentStroke.samples.append(last);
        }
        buildSpline(m_currentStroke);

        // 若是草书模式，对新笔划立即变换
        if (m_style == StyleCao) {
            applySignatureTransform(m_currentStroke);
        }

        m_strokes.append(m_currentStroke);

        // 增量渲染到离屏缓冲
        QPainter p(&m_offscreen);
        p.setRenderHint(QPainter::Antialiasing, true);
        renderStroke(p, m_strokes.last());
    }
    m_currentStroke.samples.clear();
    m_currentStroke.splinePoints.clear();
    update();
}

// ── 变换：楷书 ↔ 草书/签名体 ────────────────────────────────────────────────
void OugishiCanvas::transformStyle()
{
    m_style = (m_style == StyleKai) ? StyleCao : StyleKai;

    // 重新对所有笔划执行样条 + 变换
    for (Stroke& s : m_strokes) {
        buildSpline(s);
        if (m_style == StyleCao) {
            applySignatureTransform(s);
        }
    }
    rebuildOffscreen();
    emit styleChanged(m_style);
}

// ─────────────────────────────────────────────────────────────────────────────
// OugishiPanel  实现
// ─────────────────────────────────────────────────────────────────────────────

OugishiPanel::OugishiPanel(QWidget* parent)
    : QWidget(parent)
{
    setupUI();
}

QSlider* OugishiPanel::makeSlider(int min, int max, int val, const QString& tip)
{
    QSlider* sl = new QSlider(Qt::Horizontal, this);
    sl->setRange(min, max);
    sl->setValue(val);
    sl->setToolTip(tip);
    sl->setFixedHeight(18);
    sl->setStyleSheet(
        "QSlider::groove:horizontal {"
        "  height:4px; background:#ccc; border-radius:2px;"
        "}"
        "QSlider::handle:horizontal {"
        "  width:12px; height:12px; background:#444; border-radius:6px; margin:-4px 0;"
        "}"
        "QSlider::sub-page:horizontal {"
        "  background:#666; border-radius:2px;"
        "}");
    return sl;
}

void OugishiPanel::setupUI()
{
    QHBoxLayout* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ── 画布区（仿 Ougishi 绿色边框纸张）───────────────────────────────────
    QWidget* canvasFrame = new QWidget(this);
    canvasFrame->setStyleSheet("background:#5a7a4a;");
    QVBoxLayout* cfLay = new QVBoxLayout(canvasFrame);
    cfLay->setContentsMargins(14, 14, 14, 14);

    QWidget* paper = new QWidget(canvasFrame);
    paper->setStyleSheet("background:white; border:none;");
    QVBoxLayout* pfLay = new QVBoxLayout(paper);
    pfLay->setContentsMargins(0, 0, 0, 0);

    m_canvas = new OugishiCanvas(paper);
    pfLay->addWidget(m_canvas);
    cfLay->addWidget(paper);
    root->addWidget(canvasFrame, 1);

    // ── 参数面板（右侧）──────────────────────────────────────────────────────
    QWidget* param = new QWidget(this);
    param->setFixedWidth(128);
    param->setStyleSheet(
        "QWidget { background:#f4f4f4; }"
        "QLabel  { color:#333; font-size:11px; }"
        "QLabel#val { font-weight:bold; color:#111; }");

    QVBoxLayout* pLay = new QVBoxLayout(param);
    pLay->setContentsMargins(6, 8, 6, 8);
    pLay->setSpacing(3);

    // 标题
    QLabel* title = new QLabel("🖌 Ougishi", param);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size:13px; font-weight:bold; color:#333; padding:2px 0 6px 0;");
    pLay->addWidget(title);

    // ── 添加参数行 ────────────────────────────────────────────────────────
    auto addRow = [&](const QString& name, QSlider*& sl, QLabel*& lbl,
                      int mn, int mx, int def) {
        QWidget* row = new QWidget(param);
        QHBoxLayout* rl = new QHBoxLayout(row);
        rl->setContentsMargins(0, 0, 0, 0);
        rl->setSpacing(2);

        QLabel* nameLbl = new QLabel(name, row);
        nameLbl->setFixedWidth(34);

        lbl = new QLabel(QString::number(def), row);
        lbl->setObjectName("val");
        lbl->setFixedWidth(22);
        lbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

        rl->addWidget(nameLbl);
        rl->addWidget(lbl);
        pLay->addWidget(row);

        sl = makeSlider(mn, mx, def, name);
        pLay->addWidget(sl);

        connect(sl, &QSlider::valueChanged, this, [this, lbl](int v) {
            lbl->setText(QString::number(v));
            onSliderChanged();
        });
    };

    addRow("笔脉", m_slInkDensity,  m_lblInkDensity,  1, 10,  3);
    addRow("浓墨", m_slInkConc,     m_lblInkConc,     1, 10,  5);
    addRow("轻笔", m_slLightBrush,  m_lblLightBrush,  0, 10,  0);
    addRow("连绵", m_slContinuity,  m_lblContinuity,  0, 30, 14);
    addRow("宽度", m_slWidth,       m_lblWidth,       3, 50, 15);
    addRow("抑扬", m_slRhythm,      m_lblRhythm,      0,100, 70);
    addRow("飞白", m_slFeiBai,      m_lblFeiBai,      0, 20,  0);

    pLay->addStretch(1);

    // 分隔线
    QFrame* line = new QFrame(param);
    line->setFrameShape(QFrame::HLine);
    line->setStyleSheet("color:#ccc;");
    pLay->addWidget(line);

    const QString btnQss =
        "QPushButton {"
        "  background:#e0e0e0; border:1px solid #aaa; border-radius:4px;"
        "  font-size:12px; padding:5px 0; min-width:80px;"
        "}"
        "QPushButton:hover   { background:#d0d0d0; }"
        "QPushButton:pressed { background:#b8b8b8; }";

    const QString transformQss =
        "QPushButton {"
        "  background:#4a7a3a; color:white; border:none; border-radius:4px;"
        "  font-size:12px; font-weight:bold; padding:6px 0; min-width:80px;"
        "}"
        "QPushButton:hover   { background:#3d6830; }"
        "QPushButton:pressed { background:#2e5024; }";

    m_btnTransform = new QPushButton("变换→签名", param);
    m_btnFont      = new QPushButton("清除历史", param);   // 重用为"撤销"提示
    m_btnClear     = new QPushButton("清  除", param);
    m_btnTransform->setStyleSheet(transformQss);
    m_btnFont->setStyleSheet(btnQss);
    m_btnClear->setStyleSheet(btnQss);

    pLay->addWidget(m_btnTransform);
    pLay->addSpacing(4);
    pLay->addWidget(m_btnClear);

    root->addWidget(param);

    connect(m_btnTransform, &QPushButton::clicked, this, &OugishiPanel::onTransform);
    connect(m_btnClear,     &QPushButton::clicked, this, &OugishiPanel::onClear);
    // btnFont 重用为：恢复楷书
    connect(m_btnFont, &QPushButton::clicked, this, [this]() {
        if (m_canvas && m_canvas->currentStyle() != OugishiCanvas::StyleKai) {
            m_canvas->transformStyle();
            m_btnTransform->setText("变换→签名");
        }
    });
}

void OugishiPanel::onTransform()
{
    if (!m_canvas) return;
    m_canvas->transformStyle();
    if (m_canvas->currentStyle() == OugishiCanvas::StyleCao) {
        m_btnTransform->setText("恢复楷书");
    } else {
        m_btnTransform->setText("变换→签名");
    }
}

void OugishiPanel::onClear()
{
    if (m_canvas) {
        m_canvas->clearCanvas();
        m_btnTransform->setText("变换→签名");
    }
}

void OugishiPanel::onSliderChanged()
{
    if (!m_canvas) return;
    m_canvas->setInkDensity      (m_slInkDensity->value());
    m_canvas->setInkConcentration(m_slInkConc->value());
    m_canvas->setLightBrush      (m_slLightBrush->value());
    m_canvas->setContinuity      (m_slContinuity->value());
    m_canvas->setBrushWidth      (m_slWidth->value());
    m_canvas->setRhythm          (m_slRhythm->value());
    m_canvas->setFeiBai          (m_slFeiBai->value());
}
