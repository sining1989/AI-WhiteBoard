#include "StrokeScorer.h"
#include <QtMath>
#include <QLineF>
#include <algorithm>

StrokeScorer::StrokeScorer(QObject* parent)
    : QObject(parent)
{
}

// ============================================================
// 主评分函数
// ============================================================
ScoreResult StrokeScorer::scoreHandwriting(
    const QList<QList<QPointF>>& userStrokes,
    const CharTemplate& templ,
    const QRectF& writingRect)
{
    ScoreResult result;
    result.strokeScore      = 0;
    result.positionScore    = 0;
    result.orderScore       = 100; // 默认满分，有笔顺错误时扣分
    result.proportionScore  = 80;

    int matchCount = qMin(userStrokes.size(), templ.strokes.size());
    int expected   = templ.strokes.size();

    if (matchCount == 0) {
        result.totalScore = 0;
        result.feedback = "未检测到书写笔迹，请在米字格内书写。";
        return result;
    }

    // 笔顺分：多一笔或少一笔扣10分
    int strokeDiff = qAbs(userStrokes.size() - expected);
    result.orderScore = qMax(0, 100 - strokeDiff * 15);

    // 逐笔画评分
    int totalStrokeScore = 0;
    int totalPosScore    = 0;

    for (int i = 0; i < matchCount; ++i) {
        const QList<QPointF>& userPts = userStrokes[i];
        const StrokeInfo& stdStroke   = templ.strokes[i];

        if (userPts.size() < 2) {
            result.strokeScores.append(0);
            continue;
        }

        int ss = scoreSingleStroke(userPts, stdStroke, writingRect);
        result.strokeScores.append(ss);
        totalStrokeScore += ss;
    }

    // 填充未匹配笔画
    for (int i = matchCount; i < expected; ++i)
        result.strokeScores.append(0);

    result.strokeScore   = matchCount > 0 ? totalStrokeScore / matchCount : 0;
    result.positionScore = result.strokeScore; // 简化：位置分与形态分关联

    // 结构比例分（简化：根据整体覆盖率评估）
    QRectF userBound;
    for (const auto& s : userStrokes)
        for (const auto& p : s)
            userBound = userBound.isNull() ?
                QRectF(p, QSizeF(0.01,0.01)) :
                userBound.united(QRectF(p, QSizeF(0.01,0.01)));

    if (!writingRect.isNull() && !userBound.isNull()) {
        qreal userArea  = userBound.width() * userBound.height();
        qreal writeArea = writingRect.width() * writingRect.height();
        if (writeArea > 0 && userArea > 0) {
            // 理想大小约为写字区域的70-90%
            qreal ratio = userArea / writeArea;
            if (ratio >= 0.5 && ratio <= 0.95) {
                result.proportionScore = 90 + static_cast<int>((ratio - 0.5) * 20);
            } else if (ratio < 0.3) {
                result.proportionScore = 50; // 字太小
            } else {
                result.proportionScore = 70;
            }
        }
    }

    // 综合得分
    result.totalScore = static_cast<int>(
        result.strokeScore    * 0.45 +
        result.positionScore  * 0.25 +
        result.orderScore     * 0.20 +
        result.proportionScore * 0.10
    );
    result.totalScore = qBound(0, result.totalScore, 100);
    result.feedback = generateFeedback(result.totalScore, templ.character);

    emit scoreCalculated(result);
    return result;
}

// ============================================================
// 单笔画评分
// ============================================================
int StrokeScorer::scoreSingleStroke(const QList<QPointF>& userStroke,
                                     const StrokeInfo& standard,
                                     const QRectF& writingRect)
{
    // 提取标准路径点
    QList<QPointF> stdPts;
    for (qreal t = 0; t <= 1.0; t += 1.0 / RESAMPLE_N) {
        stdPts.append(standard.path.pointAtPercent(t));
    }
    if (stdPts.isEmpty()) return 70; // 无标准路径，给基础分

    // 归一化
    QList<QPointF> normUser = normalizePath(userStroke, writingRect);
    QList<QPointF> normStd  = normalizePath(stdPts, QRectF(0,0,100,100));

    // 重采样到等长
    QList<QPointF> resUser = resamplePath(normUser, RESAMPLE_N);
    QList<QPointF> resStd  = resamplePath(normStd, RESAMPLE_N);

    // 方向相似度（50分权重）
    qreal dirSim = directionSimilarity(resUser, resStd);

    // 豪斯多夫距离（50分权重，距离越小越好）
    qreal hd = hausdorffDistance(resUser, resStd);
    qreal hdScore = qMax(0.0, 1.0 - hd / 0.5); // 0.5以内认为接近

    qreal rawScore = dirSim * 0.5 + hdScore * 0.5;
    return static_cast<int>(rawScore * 100);
}

// ============================================================
// 路径归一化
// ============================================================
QList<QPointF> StrokeScorer::normalizePath(const QList<QPointF>& points,
                                             const QRectF& rect) const
{
    if (points.isEmpty() || rect.isNull()) return points;
    QList<QPointF> result;
    for (const auto& p : points) {
        qreal nx = (p.x() - rect.left()) / rect.width();
        qreal ny = (p.y() - rect.top()) / rect.height();
        result.append(QPointF(nx, ny));
    }
    return result;
}

// ============================================================
// 路径重采样（等距采样N个点）
// ============================================================
QList<QPointF> StrokeScorer::resamplePath(const QList<QPointF>& points,
                                            int numPoints) const
{
    if (points.size() <= 1) {
        QList<QPointF> r;
        for (int i = 0; i < numPoints; ++i)
            r.append(points.isEmpty() ? QPointF() : points.first());
        return r;
    }

    // 计算总长度
    qreal totalLen = 0;
    for (int i = 1; i < points.size(); ++i)
        totalLen += QLineF(points[i-1], points[i]).length();

    qreal interval = totalLen / (numPoints - 1);
    QList<QPointF> result;
    result.append(points.first());

    qreal accumulated = 0;
    int pi = 0;

    for (int i = 1; i < numPoints - 1; ++i) {
        qreal target = i * interval;
        while (pi < points.size() - 1) {
            qreal segLen = QLineF(points[pi], points[pi+1]).length();
            if (accumulated + segLen >= target) {
                qreal t = (target - accumulated) / segLen;
                QPointF p = points[pi] + t * (points[pi+1] - points[pi]);
                result.append(p);
                break;
            }
            accumulated += segLen;
            pi++;
        }
    }
    result.append(points.last());
    return result;
}

// ============================================================
// 豪斯多夫距离
// ============================================================
qreal StrokeScorer::hausdorffDistance(const QList<QPointF>& a,
                                       const QList<QPointF>& b) const
{
    auto maxMinDist = [](const QList<QPointF>& src,
                         const QList<QPointF>& dst) -> qreal {
        qreal maxD = 0;
        for (const auto& p : src) {
            qreal minD = std::numeric_limits<qreal>::max();
            for (const auto& q : dst) {
                qreal d = QLineF(p, q).length();
                if (d < minD) minD = d;
            }
            if (minD > maxD) maxD = minD;
        }
        return maxD;
    };

    return qMax(maxMinDist(a, b), maxMinDist(b, a));
}

// ============================================================
// 方向直方图相似度（8方向）
// ============================================================
qreal StrokeScorer::directionSimilarity(const QList<QPointF>& a,
                                         const QList<QPointF>& b) const
{
    auto buildHist = [](const QList<QPointF>& pts, int bins) -> QVector<qreal> {
        QVector<qreal> hist(bins, 0.0);
        for (int i = 1; i < pts.size(); ++i) {
            QPointF d = pts[i] - pts[i-1];
            if (qAbs(d.x()) < 1e-6 && qAbs(d.y()) < 1e-6) continue;
            qreal angle = qAtan2(d.y(), d.x()); // [-pi, pi]
            int bin = static_cast<int>((angle + M_PI) / (2*M_PI) * bins) % bins;
            hist[bin] += 1.0;
        }
        // 归一化
        qreal sum = 0;
        for (qreal v : hist) sum += v;
        if (sum > 0) for (auto& v : hist) v /= sum;
        return hist;
    };

    const int BINS = 8;
    QVector<qreal> ha = buildHist(a, BINS);
    QVector<qreal> hb = buildHist(b, BINS);

    // 余弦相似度
    qreal dot = 0, na = 0, nb = 0;
    for (int i = 0; i < BINS; ++i) {
        dot += ha[i] * hb[i];
        na  += ha[i] * ha[i];
        nb  += hb[i] * hb[i];
    }
    if (na < 1e-8 || nb < 1e-8) return 0.5;
    return dot / (qSqrt(na) * qSqrt(nb));
}

qreal StrokeScorer::positionScore(const QList<QPointF>& user,
                                   const QList<QPointF>& standard) const
{
    if (user.isEmpty() || standard.isEmpty()) return 0.5;
    QPointF uc(0,0), sc(0,0);
    for (const auto& p : user) uc += p;
    for (const auto& p : standard) sc += p;
    uc /= user.size();
    sc /= standard.size();
    qreal d = QLineF(uc, sc).length();
    return qMax(0.0, 1.0 - d / 0.3);
}

// ============================================================
// 反馈文字生成
// ============================================================
QString StrokeScorer::generateFeedback(int score, const QString& charStr)
{
    if (score >= 95)
        return QString("太棒了！「%1」写得非常标准，笔画流畅，结构匀称！").arg(charStr);
    if (score >= 85)
        return QString("「%1」写得不错，整体结构良好，继续保持！").arg(charStr);
    if (score >= 70)
        return QString("「%1」已有一定基础，注意笔画起收笔的力度和位置。").arg(charStr);
    if (score >= 55)
        return QString("「%1」还需加强练习，建议参照笔画提示逐笔书写。").arg(charStr);
    return QString("「%1」需要重点练习，请认真观察米字格中的范字后再书写。").arg(charStr);
}
