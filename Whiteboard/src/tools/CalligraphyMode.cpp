#include "CalligraphyMode.h"
#include "core/WhiteboardScene.h"
#include <QPainter>
#include <QtMath>
#include <QDebug>

CalligraphyMode::CalligraphyMode(WhiteboardScene* scene, QObject* parent)
    : QObject(parent)
    , m_scene(scene)
    , m_enabled(false)
    , m_realTimeMatch(true)
    , m_showHint(true)
    , m_currentStroke(0)
    , m_template()
{
}

void CalligraphyMode::loadTemplate(const QString& ch, CalligraphyStyle style)
{
    m_templateData.loadTemplate(ch, style);
    m_template = m_templateData.currentTemplate();
    m_currentStroke = 0;
    m_userStrokes.clear();
    
    emit templateChanged(m_template);
    qDebug() << "CalligraphyMode: Loaded template" << ch << "style:" << style;
}

void CalligraphyMode::unloadTemplate()
{
    m_template = CharTemplate();
    m_currentStroke = 0;
    m_userStrokes.clear();
    emit templateChanged(m_template);
}

QPainterPath CalligraphyMode::currentStrokeHintPath() const
{
    if (!m_showHint || m_currentStroke >= m_template.strokes.size())
        return QPainterPath();

    const StrokeInfo& stroke = m_template.strokes[m_currentStroke];
    
    // 将归一化的模板路径转换到实际书写区域
    QPainterPath path = stroke.path;
    if (!m_writingRect.isNull()) {
        QTransform t;
        t.scale(m_writingRect.width() / 100.0, m_writingRect.height() / 100.0);
        t.translate(m_writingRect.left(), m_writingRect.top());
        path = t.map(path);
    }
    
    return path;
}

QPainterPath CalligraphyMode::guideLinesPath(const QRectF& rect) const
{
    return m_templateData.getGuideLines(rect, true); // 米字格
}

bool CalligraphyMode::onStrokeCompleted(const QList<QPointF>& userStroke)
{
    if (!m_enabled || m_currentStroke >= m_template.strokes.size())
        return false;

    // 保存用户笔画
    m_userStrokes.append(userStroke);

    if (!m_realTimeMatch) {
        // 非实时模式：用户手动点击"下一笔"
        return false;
    }

    // 计算匹配度
    qreal score = calculateMatchScore(userStroke);
    emit strokeProgress(score);

    // 阈值判断：匹配度超过 0.5 视为通过
    if (score > 0.5) {
        // 匹配成功，进入下一笔
        m_currentStroke++;
        emit strokeMatched(m_currentStroke - 1);

        // 检查是否全部完成
        if (m_currentStroke >= m_template.strokes.size()) {
            ScoreResult result = evaluateAll();
            emit allStrokesCompleted(result);
        }
        return true;
    }

    return false;
}

ScoreResult CalligraphyMode::evaluateAll()
{
    return m_scorer.scoreHandwriting(m_userStrokes, m_template, m_writingRect);
}

void CalligraphyMode::advanceToNextStroke()
{
    if (m_currentStroke < m_template.strokes.size()) {
        m_currentStroke++;
        emit strokeMatched(m_currentStroke - 1);
        
        if (m_currentStroke >= m_template.strokes.size()) {
            ScoreResult result = evaluateAll();
            emit allStrokesCompleted(result);
        }
    }
}

void CalligraphyMode::resetCurrentStroke()
{
    // 重置当前笔画（不清除已完成的）
    // 在实际实现中可能需要提供"撤销上一笔"功能
    if (m_currentStroke > 0) {
        m_currentStroke--;
        if (!m_userStrokes.isEmpty()) {
            m_userStrokes.removeLast();
        }
    }
}

QImage CalligraphyMode::renderTemplateImage(const QSize& size, qreal opacity) const
{
    return m_templateData.renderTemplate(size, opacity);
}

qreal CalligraphyMode::calculateMatchScore(const QList<QPointF>& userStroke)
{
    if (userStroke.size() < 2 || m_currentStroke >= m_template.strokes.size())
        return 0.0;

    const StrokeInfo& stdStroke = m_template.strokes[m_currentStroke];
    
    // 归一化用户笔画到 [0,1] 空间
    QList<QPointF> normUser = normalizePoints(userStroke, m_writingRect);
    
    // 提取标准路径点
    QList<QPointF> stdPoints;
    for (qreal t = 0; t <= 1.0; t += 0.05) {
        stdPoints.append(stdStroke.path.pointAtPercent(t));
    }
    QList<QPointF> normStd;
    for (const auto& p : stdPoints) {
        normStd.append(QPointF(p.x() / 100.0, p.y() / 100.0));
    }

    if (normStd.isEmpty()) return 0.5; // 无标准路径，给中等分

    // 计算方向相似度
    qreal dirSim = directionSim(normUser, normStd);
    
    // 计算位置相似度
    qreal posSim = positionSim(normUser, normStd);
    
    // 综合得分
    return (dirSim * 0.6 + posSim * 0.4);
}

QList<QPointF> CalligraphyMode::normalizePoints(const QList<QPointF>& points, 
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

// 简化版方向相似度计算
qreal CalligraphyMode::directionSim(const QList<QPointF>& a, const QList<QPointF>& b)
{
    if (a.size() < 2 || b.size() < 2) return 0.5;
    
    // 简化：计算首末方向夹角余弦相似度
    QPointF dirA = a.last() - a.first();
    QPointF dirB = b.last() - b.first();
    
    qreal lenA = qSqrt(dirA.x()*dirA.x() + dirA.y()*dirA.y());
    qreal lenB = qSqrt(dirB.x()*dirB.x() + dirB.y()*dirB.y());
    
    if (lenA < 1e-6 || lenB < 1e-6) return 0.5;
    
    dirA /= lenA;
    dirB /= lenB;
    
    qreal dot = dirA.x() * dirB.x() + dirA.y() * dirB.y();
    return qMax(0.0, qMin(1.0, dot)); // 余弦值映射到 [0,1]
}

// 简化版位置相似度计算
qreal CalligraphyMode::positionSim(const QList<QPointF>& a, const QList<QPointF>& b)
{
    if (a.isEmpty() || b.isEmpty()) return 0.5;
    
    // 比较起点和终点位置
    QPointF startA = a.first(), endA = a.last();
    QPointF startB = b.first(), endB = b.last();
    
    qreal startDist = qSqrt((startA.x()-startB.x())*(startA.x()-startB.x()) + 
                            (startA.y()-startB.y())*(startA.y()-startB.y()));
    qreal endDist = qSqrt((endA.x()-endB.x())*(endA.x()-endB.x()) + 
                          (endA.y()-endB.y())*(endA.y()-endB.y()));
    
    qreal startScore = qMax(0.0, 1.0 - startDist);
    qreal endScore = qMax(0.0, 1.0 - endDist);
    
    return (startScore + endScore) / 2.0;
}
