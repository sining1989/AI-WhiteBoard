#include "PenStyleTool.h"
#include "core/WhiteboardScene.h"
#include "modules/undo/UndoCommands.h"
#include "modules/layers/LayerManager.h"
#include "modules/layers/LayerItem.h"
#include <QPainter>
#include <QPainterPath>
#include <QGraphicsPathItem>
#include <QtMath>

// ============================================================
// 辅助：荧光笔用宽扁矩形笔触（非轮廓填充，而是带透明度的宽笔画）
// ============================================================

// ============================================================
// 构造 / 生命周期
// ============================================================
PenStyleTool::PenStyleTool(WhiteboardScene* scene, QObject* parent)
    : DrawingTool(scene, parent)
    , m_style(Style_Normal)
    , m_color(Qt::black)
    , m_baseWidth(4.0)
    , m_opacity(1.0)
    , m_drawing(false)
    , m_lastVelocity(0)
    , m_totalLength(0)
    , m_previewItem(nullptr)
    , m_prevDirAngle(0)
    , m_accumAngle(0)
{}

void PenStyleTool::deactivate()
{
    if (m_previewItem) {
        m_scene->removeItem(m_previewItem);
        delete m_previewItem;
        m_previewItem = nullptr;
    }
    m_drawing = false;
    m_samples.clear();
}

// ============================================================
// 鼠标事件
// ============================================================
void PenStyleTool::onMousePress(const QPointF& pos, Qt::MouseButton btn)
{
    if (btn != Qt::LeftButton) return;

    m_drawing       = true;
    m_lastPos       = pos;
    m_lastVelocity  = 0;
    m_totalLength   = 0;
    m_accumAngle    = 0;
    m_prevDirAngle  = 0;
    m_samples.clear();

    // 落笔点
    SamplePoint sp;
    sp.pos       = pos;
    sp.halfWidth = m_baseWidth;
    sp.opacity   = m_opacity;
    m_samples.append(sp);

    // 荧光笔不画起点圆点（避免深色点）
    if (m_style != Style_Highlight) {
        renderStartDot();
    }

    if (m_previewItem) {
        m_scene->removeItem(m_previewItem);
        delete m_previewItem;
    }
    m_previewItem = new QGraphicsPathItem();
    // 荧光笔：使用 CompositionMode_Multiply 叠加效果
    if (m_style == Style_Highlight) {
        m_previewItem->setOpacity(m_opacity);
    } else {
        m_previewItem->setOpacity(m_opacity);
    }

    // 预览也添加到绘图图层
    LayerManager* lm = m_scene->layerManager();
    LayerItem* drawLayer = lm->getLayer(LayerManager::DrawingLayer);
    if (drawLayer) {
        m_previewItem->setParentItem(drawLayer);
    } else {
        m_scene->addItem(m_previewItem);
    }
}

void PenStyleTool::onMouseMove(const QPointF& pos)
{
    if (!m_drawing) return;

    QPointF delta = pos - m_lastPos;
    qreal dist = qSqrt(delta.x()*delta.x() + delta.y()*delta.y());
    if (dist < 0.5) return;   // 降低抖动过滤阈值，更顺滑（原1.0→0.5）

    // EMA 平滑速度
    m_lastVelocity = 0.6 * m_lastVelocity + 0.4 * dist;
    m_totalLength += dist;

    // 方向角（弧度）
    qreal dirAngle = qAtan2(delta.y(), delta.x());
    qreal vertRatio = qAbs(qSin(dirAngle));   // 0=水平, 1=垂直

    // 转折角（与前一方向的变化）
    qreal turnAngle = 0;
    if (!m_samples.isEmpty()) {
        turnAngle = qAbs(dirAngle - m_prevDirAngle);
        if (turnAngle > M_PI) turnAngle = 2*M_PI - turnAngle;
    }
    m_prevDirAngle = dirAngle;

    // 行程进度（0~1）
    qreal progress = qMin(m_totalLength / 200.0, 1.0);

    // 计算当前点宽度和透明度
    QPointF prevPos = m_lastPos;
    QPointF nextPos = pos;   // 暂用 pos 作为 nextPos 近似
    WidthOpacity wo = calcWidthOpacity(
        m_style, m_samples.size(), pos, prevPos, nextPos,
        m_lastVelocity, m_totalLength, progress,
        dirAngle, vertRatio, turnAngle);

    SamplePoint sp;
    sp.pos       = pos;
    sp.halfWidth = wo.width;
    sp.opacity   = wo.opacity;
    m_samples.append(sp);

    m_lastPos = pos;

    // 实时预览
    if (m_previewItem && m_samples.size() >= 2) {
        QList<QPointF> pts;
        QList<qreal>   wids;
        for (const auto& s : m_samples) {
            pts.append(s.pos);
            wids.append(s.halfWidth * 2);  // 全宽
        }
        QPainterPath pp = buildContour(pts, wids);
        m_previewItem->setPath(pp);
        m_previewItem->setPen(Qt::NoPen);

        if (m_style == Style_Highlight) {
            // 荧光笔：半透明高亮色
            QColor hc = m_color;
            hc.setAlpha(qBound(0, (int)(m_opacity * 120), 180));
            m_previewItem->setBrush(QBrush(hc));
        } else {
            m_previewItem->setBrush(QBrush(m_color));
        }
    }
}

void PenStyleTool::onMouseRelease(const QPointF& /*pos*/, Qt::MouseButton btn)
{
    if (btn != Qt::LeftButton || !m_drawing) return;
    m_drawing = false;

    if (m_previewItem) {
        m_scene->removeItem(m_previewItem);
        delete m_previewItem;
        m_previewItem = nullptr;
    }

    if (m_samples.size() >= 2) {
        commitStroke();
    }
    m_samples.clear();
}

void PenStyleTool::onPaintOverlay(QPainter* /*painter*/, const QRectF& /*rect*/)
{
    // 实时效果已通过 m_previewItem 实现
}

// ============================================================
// 核心：calcWidthOpacity — 各风格宽度/透明度计算引擎
// ============================================================
PenStyleTool::WidthOpacity
PenStyleTool::calcWidthOpacity(
    PenStyle style,
    int      pointIndex,
    const QPointF& /*pos*/,
    const QPointF& /*prevPos*/,
    const QPointF& /*nextPos*/,
    qreal    velocityEMA,
    qreal    totalLength,
    qreal    progress,
    qreal    dirAngle,
    qreal    vertRatio,
    qreal    turnAngle) const
{
    WidthOpacity wo;
    wo.width   = m_baseWidth;
    wo.opacity = m_opacity;

    switch (style) {

    // ---- 普通钢笔：轻微起收笔锥化 + 速度微感应 ----
    case Style_Normal: {
        // 轻微起笔锥化（前3点渐变到正常宽度）
        qreal taperStart = (pointIndex <= 3) ? (qreal)pointIndex / 3.0 : 1.0;
        // 轻微收笔锥化（进度 > 0.85 后渐细）
        qreal taperEnd = (progress > 0.85)
                         ? qMax(0.2, 1.0 - (progress - 0.85) / 0.15)
                         : 1.0;
        qreal taper = qMin(taperStart, taperEnd);
        // 速度微感应（速度快时笔宽略细，慢时略粗，范围±15%）
        qreal velFactor = qBound(0.85, 1.0 - velocityEMA / 200.0, 1.15);
        Q_UNUSED(vertRatio); Q_UNUSED(turnAngle); Q_UNUSED(dirAngle);
        wo.width   = m_baseWidth * taper * velFactor;
        wo.width   = qMax(0.5, wo.width);
        wo.opacity = m_opacity;
        break;
    }

    // ---- 毛笔：速度感应 + 墨迹晕染 + 起收笔锥化 ----
    case Style_Brush: {
        // 速度感应：慢→粗（按压），快→细（提）
        // 使用 S 曲线映射：v=0→最大粗，v 增大→急剧变细
        qreal v = velocityEMA / 15.0;
        qreal pressure = 1.0 / (1.0 + v * v * 0.8);
        pressure = qBound(0.12, pressure, 1.0);

        // 方向敏感：笔锋方向宽度修正（斜向笔触略窄）
        qreal dirFactor = 0.85 + 0.15 * qAbs(qCos(2.0 * dirAngle));
        Q_UNUSED(turnAngle);

        // 行程淡墨效果（墨水消耗：越写越淡）
        qreal inkFade = 1.0 - progress * 0.35;

        // 起收笔锥化（只在笔画首尾生效）
        qreal taperStart = (pointIndex <= 3) ? (qreal)pointIndex / 3.0 : 1.0;
        qreal taperEnd    = (progress > 0.75)
                            ? qMax(0.0, 1.0 - (progress - 0.75) / 0.25)
                            : 1.0;
        qreal taper = qMin(taperStart, taperEnd);

        wo.width   = m_baseWidth * pressure * dirFactor * taper;
        wo.opacity = m_opacity * inkFade * qBound(0.6, pressure * 0.7 + 0.3, 1.0);
        wo.width   = qMax(0.5, wo.width);
        break;
    }

    // ---- 楷书：横细竖粗 + 转折顿笔 + 起收笔锥化 ----
    case Style_Kai: {
        // 方向感知：竖(90°/270°)粗，横(0°/180°)细
        // vertRatio: 0=水平 → 最细, 1=垂直 → 最粗
        qreal baseW = m_baseWidth * (0.45 + vertRatio * 1.35);

        // 顿笔检测：方向急转时加粗（模拟停顿蓄力）
        qreal donBi = 0;
        if (pointIndex >= 2 && turnAngle > 0.3) {
            // 转折越大，顿笔越明显
            donBi = m_baseWidth * 0.7 * qMin(turnAngle / M_PI * 2.0, 1.0);
        }

        // 速度感应（轻微）
        qreal velFactor = qBound(0.75, 1.0 - velocityEMA / 80.0, 1.15);

        // 起收笔锥化（楷书起笔有藏锋，收笔渐细）
        qreal taperStart = (pointIndex <= 4) ? (qreal)pointIndex / 4.0 : 1.0;
        qreal taperEnd    = (progress > 0.72)
                            ? qMax(0.0, 1.0 - (progress - 0.72) / 0.28)
                            : 1.0;
        qreal taper = qMin(taperStart, taperEnd);

        // 笔画压扁系数：楷书笔画偏扁平（竖画尤甚）
        qreal flatFactor = 1.0 + vertRatio * 0.15;

        wo.width   = (baseW + donBi) * velFactor * taper * flatFactor;
        wo.width   = qBound(m_baseWidth * 0.25, wo.width, m_baseWidth * 3.5);
        wo.opacity = m_opacity;
        break;
    }

    // ---- 隶书：横画波磔（蚕头雁尾）+ 竖画均匀细 ----
    case Style_Li: {
        // 水平度：越接近水平（|cos|→1），波磔越强
        qreal horizRatio = qAbs(qCos(dirAngle));  // 0=垂直, 1=水平

        // 隶书横画三段：蚕头(粗) → 中细 → 雁尾(粗挑)
        // progress: 0→1 表示从起笔到收笔
        qreal bodong = 0;
        if (horizRatio > 0.5) {
            if (progress < 0.18) {
                // 蚕头：起笔粗壮（上尖下圆）
                bodong = m_baseWidth * 1.2 * (1.0 - progress / 0.18);
            } else if (progress > 0.72) {
                // 雁尾：收笔上挑加粗，波磔明显
                bodong = m_baseWidth * 1.6 * ((progress - 0.72) / 0.28);
            }
            // 中段细（自然过渡，无 bodong）
        }

        // 竖画均匀偏细（隶书竖画比楷书细）
        qreal vertW = m_baseWidth * 0.55;

        // 横画宽度 = 基础宽度 + 波磔增量
        qreal flatW = m_baseWidth * (0.45 + horizRatio * 1.2) + bodong;

        // 速度感应（隶书稳重，速度影响小）
        qreal velFactor = qBound(0.8, 1.0 - velocityEMA / 100.0, 1.1);

        // 起收笔锥化（隶书起笔圆润）
        qreal taperStart = (pointIndex <= 5) ? (qreal)pointIndex / 5.0 : 1.0;
        qreal taperEnd    = (progress > 0.78)
                            ? qMax(0.0, 1.0 - (progress - 0.78) / 0.22)
                            : 1.0;
        qreal taper = qMin(taperStart, taperEnd);

        wo.width   = qMax(vertW, flatW) * velFactor * taper;
        wo.width   = qBound(m_baseWidth * 0.18, wo.width, m_baseWidth * 3.8);
        wo.opacity = m_opacity;
        break;
    }

    // ---- 荧光笔：宽扁等宽、高透明度 ----
    case Style_Highlight: {
        Q_UNUSED(velocityEMA);
        Q_UNUSED(totalLength);
        Q_UNUSED(pointIndex);
        Q_UNUSED(turnAngle);
        Q_UNUSED(vertRatio);

        // 荧光笔笔触：水平方向更宽，垂直方向略窄（模拟马克笔效果）
        // dirAngle: 0=水平，PI/2=垂直
        qreal horizFactor = qAbs(qCos(dirAngle));  // 水平度 [0,1]
        qreal widthFactor = 0.6 + horizFactor * 0.8;  // 水平时更宽

        wo.width   = m_baseWidth * widthFactor;
        wo.opacity = m_opacity;  // opacity 在 item 层控制，这里传1便于统一
        break;
    }
    }

    return wo;
}

// ============================================================
// 路径构建：变宽轮廓（支持圆头圆尾的贝塞尔平滑）
// ============================================================
QPainterPath PenStyleTool::buildContour(
    const QList<QPointF>& pts,
    const QList<qreal>&   widths) const
{
    if (pts.size() < 2 || widths.size() < 2) return QPainterPath();

    int n = pts.size();

    // ---- 1. 计算左/右法向量序列 ----
    QList<QPointF> leftPts, rightPts;
    leftPts.reserve(n);
    rightPts.reserve(n);

    for (int i = 0; i < n; ++i) {
        // 确定法向量方向
        QPointF perp;
        if (i == 0) {
            // 起点：使用第一个线段的法向量
            QPointF dir = pts[1] - pts[0];
            qreal len = qSqrt(dir.x()*dir.x() + dir.y()*dir.y());
            if (len < 0.001) { perp = QPointF(0, -1); }
            else              { perp = QPointF(-dir.y()/len, dir.x()/len); }
        } else if (i == n - 1) {
            // 终点：使用最后一个线段的法向量
            QPointF dir = pts[n-1] - pts[n-2];
            qreal len = qSqrt(dir.x()*dir.x() + dir.y()*dir.y());
            if (len < 0.001) { perp = QPointF(0, -1); }
            else              { perp = QPointF(-dir.y()/len, dir.x()/len); }
        } else {
            // 中间点：使用相邻两线段的平均法向量
            QPointF dir1 = pts[i] - pts[i-1];
            QPointF dir2 = pts[i+1] - pts[i];
            qreal len1 = qSqrt(dir1.x()*dir1.x() + dir1.y()*dir1.y());
            qreal len2 = qSqrt(dir2.x()*dir2.x() + dir2.y()*dir2.y());
            QPointF perp1, perp2;
            if (len1 < 0.001) { perp1 = QPointF(0, -1); }
            else               { perp1 = QPointF(-dir1.y()/len1, dir1.x()/len1); }
            if (len2 < 0.001) { perp2 = QPointF(0, -1); }
            else               { perp2 = QPointF(-dir2.y()/len2, dir2.x()/len2); }
            // 加权平均
            perp = (perp1 + perp2) / 2.0;
            qreal plen = qSqrt(perp.x()*perp.x() + perp.y()*perp.y());
            if (plen > 0.001) {
                perp /= plen;
                // miter-limit：防止锐角处法向量放大（限制最大2倍半宽）
                qreal miter = 1.0 / qMax(plen, 0.5);
                miter = qMin(miter, 2.0);
                perp *= miter;
                // 重新归一化
                plen = qSqrt(perp.x()*perp.x() + perp.y()*perp.y());
                if (plen > 0.001) perp /= plen;
            }
        }

        qreal hw = widths[i] / 2.0;
        leftPts.append(pts[i] + perp * hw);
        rightPts.append(pts[i] - perp * hw);
    }

    // ---- 2. 构建贝塞尔平滑路径 ----
    QPainterPath path;

    // 起点：添加圆头（以起点为中心、半宽为半径的半圆弧）
    QPointF sp = leftPts.first();
    QPointF sq = rightPts.first();
    // 圆头：从 right[0] 到 left[0] 的半圆弧
    QPointF capCenter = pts.first();
    QPointF capDir = (leftPts.first() - rightPts.first());
    qreal capAngle = qAtan2(capDir.y(), capDir.x());  // 方向角
    path.moveTo(sp);
    // 绘制起点圆头（半圆弧）
    QPointF arcEnd = sq;
    // 用二次贝塞尔近似半圆：M sp Q center (sp+sq)/2 arcEnd
    QPointF arcMid = capCenter + QPointF(-capDir.y(), capDir.x()) * 0.5; // 垂直偏移
    path.quadTo(arcMid, arcEnd);

    // 左轮廓：逐段二次贝塞尔平滑（端点-控制点-中点-控制点-端点）
    for (int i = 1; i < leftPts.size() - 1; ++i) {
        QPointF prev = leftPts[i-1];
        QPointF curr = leftPts[i];
        QPointF next = leftPts[i+1];
        // 控制点取相邻两点的中点
        QPointF ctrl = (prev + curr * 2.0 + next) / 4.0;
        QPointF mid  = (prev + next) / 2.0;
        path.quadTo(ctrl, mid);
    }
    if (leftPts.size() >= 2)
        path.lineTo(leftPts.last());

    // 收尾圆头（半圆弧，从 left.last 到 right.last）
    {
        QPointF lp = leftPts.last();
        QPointF rp = rightPts.last();
        QPointF capCenter2 = pts.last();
        QPointF capDir2 = (rp - lp);
        QPointF arcMid2 = capCenter2 + QPointF(-capDir2.y(), capDir2.x()) * 0.5;
        path.quadTo(arcMid2, rp);
    }

    // 右轮廓（反向）
    for (int i = rightPts.size() - 2; i >= 1; --i) {
        QPointF prev = rightPts[i+1];
        QPointF curr = rightPts[i];
        QPointF next = rightPts[i-1];
        QPointF ctrl = (prev + curr * 2.0 + next) / 4.0;
        QPointF mid  = (prev + next) / 2.0;
        path.quadTo(ctrl, mid);
    }
    if (rightPts.size() >= 2)
        path.lineTo(rightPts.first());

    path.closeSubpath();
    return path;
}

// ============================================================
// 起收笔锥化（用于毛笔/楷书/隶书）
// ============================================================
QList<qreal> PenStyleTool::applyTaper(QList<qreal> widths, qreal taperLen) const
{
    // taperLen: 锥化长度（点数）
    if (widths.size() < 3 || taperLen < 1) return widths;

    QList<qreal> out = widths;
    int n = widths.size();
    int taperCount = qMin((int)taperLen, n / 3);  // 最多取1/3长度

    // 起笔锥化（渐变粗→正常）
    for (int i = 0; i < taperCount; ++i) {
        qreal t = (qreal)i / taperCount;
        // t=0 → 细（0%），t=1 → 正常（100%）
        out[i] = widths[i] * (0.1 + 0.9 * t);
    }

    // 收笔锥化（渐变正常→细）
    for (int i = 0; i < taperCount; ++i) {
        int idx = n - 1 - i;
        qreal t = (qreal)i / taperCount;
        out[idx] = widths[idx] * (0.1 + 0.9 * (1.0 - t));
    }

    return out;
}

// ============================================================
// 提交最终笔画到图层/撤销栈
// ============================================================
void PenStyleTool::commitStroke()
{
    if (m_samples.size() < 2) return;

    // ── 毛笔模式：走 Ougishi 书法变换引擎 ────────────────────────────────────
    if (m_style == Style_Brush) {
        QList<QPointF> samplePts;
        QList<qreal>   sampleW, sampleA;
        for (const auto& s : m_samples) {
            samplePts << s.pos;
            sampleW   << s.halfWidth * 2.0;  // 全宽
            sampleA   << s.opacity;
        }

        // 1. Catmull-Rom 样条（细分步数根据笔划点数自适应）
        int steps = qBound(4, 12 - samplePts.size() / 20, 12);
        OugishiEngine::SplineResult sr =
            OugishiEngine::buildSpline(samplePts, sampleW, sampleA, steps);

        // 2. 签名体变换（草书化：法线波 + 随机抖动）
        if (m_ougishiTransform) {
            OugishiEngine::applySignatureTransform(sr, m_ougishiRhythm, m_ougishiRand);
        }

        // 3. 生成 ribbon 多边形列表，组合成 QPainterPath
        //    每段小四边形连接 → 一个 QPainterPath（填充黑色 + 墨色透明度）
        QPainterPath brushPath;
        int n = sr.pts.size();
        if (n < 2) return;

        // 飞白控制（随机）
        auto nextRand = [this]() -> uint {
            m_ougishiRand ^= m_ougishiRand << 13;
            m_ougishiRand ^= m_ougishiRand >> 17;
            m_ougishiRand ^= m_ougishiRand << 5;
            return m_ougishiRand;
        };
        auto randF = [&]() -> qreal { return (nextRand() % 10000) / 10000.0; };

        for (int i = 1; i < n; ++i) {
            // 飞白：随机跳过某些片段
            if (m_ougishiFeiBai > 0 && randF() < m_ougishiFeiBai / 35.0)
                continue;

            QPointF a = sr.pts[i-1];
            QPointF b = sr.pts[i];
            qreal w0 = (i-1 < sr.widths.size()) ? sr.widths[i-1] : m_baseWidth;
            qreal w1 = (i   < sr.widths.size()) ? sr.widths[i]   : w0;

            QPointF dir = b - a;
            qreal len = qSqrt(dir.x()*dir.x() + dir.y()*dir.y());
            if (len < 0.2) continue;
            QPointF norm(-dir.y()/len, dir.x()/len);

            QPainterPath seg;
            seg.moveTo(a + norm*(w0*0.5));
            seg.lineTo(b + norm*(w1*0.5));
            seg.lineTo(b - norm*(w1*0.5));
            seg.lineTo(a - norm*(w0*0.5));
            seg.closeSubpath();
            brushPath.addPath(seg);

            // 起笔圆头
            if (i == 1) {
                brushPath.addEllipse(a, w0*0.5, w0*0.5);
            }
            // 收笔圆头
            if (i == n-1) {
                brushPath.addEllipse(b, w1*0.5, w1*0.5);
            }
        }

        if (brushPath.isEmpty()) return;

        // 计算笔迹整体 alpha（取中间采样点均值）
        qreal avgAlpha = 0;
        for (const auto& a : sr.alphas) avgAlpha += a;
        avgAlpha = (sr.alphas.isEmpty()) ? m_opacity
                                         : qBound(0.3, avgAlpha/sr.alphas.size(), 1.0);

        // 墨色：轻微灰化（模拟真实墨水）
        QColor inkColor = m_color;
        // 如果是黑色，使用深墨色（非纯黑）
        if (m_color == Qt::black || (m_color.red() < 30 && m_color.green() < 30 && m_color.blue() < 30)) {
            inkColor = QColor(18, 18, 20);
        }

        auto* item = new QGraphicsPathItem(brushPath);
        item->setPen(Qt::NoPen);
        item->setBrush(QBrush(inkColor));
        item->setOpacity(avgAlpha);

        LayerManager* lm = m_scene->layerManager();
        LayerItem* drawLayer = lm->getLayer(LayerManager::DrawingLayer);
        if (drawLayer) {
            item->setParentItem(drawLayer);
        }
        m_scene->undoStack()->push(new AddStrokeCommand(m_scene, item));
        return;
    }

    // ── 其他风格：原轮廓路径渲染 ──────────────────────────────────────────────
    QList<QPointF> pts;
    QList<qreal>   wids;
    for (const auto& s : m_samples) {
        pts.append(s.pos);
        wids.append(s.halfWidth * 2.0);  // 全宽
    }

    QPainterPath path = buildContour(pts, wids);
    if (path.isEmpty()) return;

    auto* item = new QGraphicsPathItem(path);
    item->setPen(Qt::NoPen);

    if (m_style == Style_Highlight) {
        // 荧光笔：半透明高亮色，alpha 约 100-130（可见但透明）
        QColor hc = m_color;
        hc.setAlpha(qBound(80, (int)(m_opacity * 120), 180));
        item->setBrush(QBrush(hc));
        item->setOpacity(1.0);  // alpha 已在颜色中设置，item 透明度为 1
    } else {
        item->setBrush(QBrush(m_color));
        item->setOpacity(m_samples.last().opacity);
    }

    // 添加到绘图图层，而不是场景根节点
    LayerManager* lm = m_scene->layerManager();
    LayerItem* drawLayer = lm->getLayer(LayerManager::DrawingLayer);
    if (drawLayer) {
        item->setParentItem(drawLayer);
    }
    m_scene->undoStack()->push(new AddStrokeCommand(m_scene, item));
}

// ============================================================
// 落笔圆点（添加到绘图图层）
// ============================================================
void PenStyleTool::renderStartDot()
{
    qreal r = m_baseWidth / 2.0;
    QPainterPath dot;
    dot.addEllipse(m_lastPos, r, r);

    auto* dotItem = new QGraphicsPathItem(dot);
    dotItem->setPen(Qt::NoPen);
    dotItem->setBrush(QBrush(m_color));
    dotItem->setOpacity(m_opacity);

    // 添加到绘图图层
    LayerManager* lm = m_scene->layerManager();
    LayerItem* drawLayer = lm->getLayer(LayerManager::DrawingLayer);
    if (drawLayer) {
        dotItem->setParentItem(drawLayer);
    }
    m_scene->undoStack()->push(new AddStrokeCommand(m_scene, dotItem));
}

// ============================================================
// 预设风格参数（工具栏快速切换时调用）
// ============================================================
void PenStyleTool::applyPreset(PenStyleTool* tool, PenStyle style)
{
    if (!tool) return;
    tool->setPenStyle(style);
    switch (style) {
    case Style_Normal:
        tool->setBaseWidth(3.0);
        tool->setOpacity(1.0);
        break;
    case Style_Brush:
        tool->setBaseWidth(6.0);
        tool->setOpacity(0.92);
        break;
    case Style_Kai:
        tool->setBaseWidth(4.5);
        tool->setOpacity(1.0);
        break;
    case Style_Li:
        tool->setBaseWidth(5.5);
        tool->setOpacity(1.0);
        break;
    case Style_Highlight:
        tool->setBaseWidth(12.0);  // 荧光笔较宽
        tool->setOpacity(0.55);    // 半透明
        break;
    }
}
