#pragma once
#include <QObject>
#include <QList>
#include <QPointF>
#include <QPainterPath>
#include <QRectF>
#include "modules/calligraphy/CalligraphyTemplate.h"
#include "modules/calligraphy/StrokeScorer.h"

class WhiteboardScene;

// ============================================================
// CalligraphyMode - 书法模式控制器
// 
// 功能：
//   - 管理书法字帖模式下的实时笔画匹配
//   - 在白板上显示笔画提示路径
//   - 检测用户书写是否匹配当前笔画
//   - 实时评分与反馈
// ============================================================
class CalligraphyMode : public QObject
{
    Q_OBJECT
public:
    explicit CalligraphyMode(WhiteboardScene* scene, QObject* parent = nullptr);

    // 启用/禁用书法模式
    void setEnabled(bool enabled) { m_enabled = enabled; }
    bool isEnabled() const { return m_enabled; }

    // 加载字帖模板
    void loadTemplate(const QString& ch, CalligraphyStyle style);

    // 卸载模板
    void unloadTemplate();

    // 实时匹配开关
    void setRealTimeMatch(bool enabled) { m_realTimeMatch = enabled; }
    bool isRealTimeMatch() const { return m_realTimeMatch; }

    // 笔画提示开关
    void setStrokeHintEnabled(bool enabled) { m_showHint = enabled; }
    bool isStrokeHintEnabled() const { return m_showHint; }

    // 获取当前模板
    CharTemplate currentTemplate() const { return m_template; }

    // 获取当前应该书写的笔画索引
    int currentStrokeIndex() const { return m_currentStroke; }

    // 获取笔画提示路径（用于渲染）
    QPainterPath currentStrokeHintPath() const;

    // 获取米字格辅助线路径
    QPainterPath guideLinesPath(const QRectF& rect) const;

    // 设置书写区域（由 WhiteboardScene 调用）
    void setWritingRect(const QRectF& rect) { m_writingRect = rect; }
    QRectF writingRect() const { return m_writingRect; }

    // 笔画书写完成检测
    // 返回 true 表示检测到有效笔画，可能触发了下一笔
    bool onStrokeCompleted(const QList<QPointF>& userStroke);

    // 评估所有书写
    ScoreResult evaluateAll();

    // 手动进入下一笔
    void advanceToNextStroke();

    // 重置当前笔画
    void resetCurrentStroke();

    // 获取模板渲染图像
    QImage renderTemplateImage(const QSize& size, qreal opacity = 0.15) const;

signals:
    void strokeMatched(int strokeIndex);           // 笔画匹配成功
    void strokeProgress(qreal matchScore);        // 实时匹配进度 [0,1]
    void allStrokesCompleted(const ScoreResult& result);  // 全部完成
    void templateChanged(const CharTemplate& templ);       // 模板变化

private:
    // 计算当前用户书写与标准笔画的匹配度
    qreal calculateMatchScore(const QList<QPointF>& userStroke);

    // 标准化路径点
    QList<QPointF> normalizePoints(const QList<QPointF>& points, const QRectF& rect) const;

    // 方向相似度计算
    qreal directionSim(const QList<QPointF>& a, const QList<QPointF>& b);

    // 位置相似度计算
    qreal positionSim(const QList<QPointF>& a, const QList<QPointF>& b);

    WhiteboardScene*    m_scene;
    CalligraphyTemplate m_templateData;
    CharTemplate        m_template;  // 当前加载的模板副本
    StrokeScorer        m_scorer;

    bool                m_enabled;
    bool                m_realTimeMatch;
    bool                m_showHint;
    int                 m_currentStroke;

    // 用户已完成的笔画列表
    QList<QList<QPointF>> m_userStrokes;

    // 书写区域
    QRectF              m_writingRect;
};
