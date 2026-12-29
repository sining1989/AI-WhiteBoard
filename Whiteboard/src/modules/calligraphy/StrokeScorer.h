#pragma once
#include <QObject>
#include <QList>
#include <QPointF>
#include <QPainterPath>
#include "CalligraphyTemplate.h"

// ============================================================
// StrokeScorer - 书写评分引擎
// 对比用户书写路径与标准字帖路径，计算相似度评分
// ============================================================
class StrokeScorer : public QObject
{
    Q_OBJECT
public:
    explicit StrokeScorer(QObject* parent = nullptr);

    // 评分接口 - 传入用户书写的笔画路径和标准模板
    ScoreResult scoreHandwriting(
        const QList<QList<QPointF>>& userStrokes,
        const CharTemplate& templ,
        const QRectF& writingRect);

    // 单笔画评分
    int scoreSingleStroke(const QList<QPointF>& userStroke,
                          const StrokeInfo& standard,
                          const QRectF& writingRect);

    // 生成反馈语句
    static QString generateFeedback(int score, const QString& charStr);

signals:
    void scoreCalculated(const ScoreResult& result);

private:
    // 路径归一化：将用户路径归一化到[0,1]空间
    QList<QPointF> normalizePath(const QList<QPointF>& points,
                                  const QRectF& rect) const;

    // 重采样路径到固定点数
    QList<QPointF> resamplePath(const QList<QPointF>& points,
                                 int numPoints) const;

    // 豪斯多夫距离（路径相似度度量）
    qreal hausdorffDistance(const QList<QPointF>& a,
                            const QList<QPointF>& b) const;

    // 方向直方图相似度（笔画形状）
    qreal directionSimilarity(const QList<QPointF>& a,
                               const QList<QPointF>& b) const;

    // 位置匹配分数
    qreal positionScore(const QList<QPointF>& user,
                        const QList<QPointF>& standard) const;

    static const int RESAMPLE_N = 64; // 重采样点数
};
