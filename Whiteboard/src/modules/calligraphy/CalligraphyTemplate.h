#pragma once
#include <QObject>
#include <QWidget>
#include <QString>
#include <QList>
#include <QFont>
#include <QImage>
#include <QPainterPath>
#include <QPointF>

// ============================================================
// 模块6：书法字帖模板
// 支持楷书/行书/隶书，手写轨迹与字帖实时匹配
// 书写评分 + 笔画提示，提升教育属性
// ============================================================

// 字体风格
enum CalligraphyStyle {
    Style_Kai,      // 楷书
    Style_Xing,     // 行书
    Style_Li        // 隶书
};

// 单个汉字的笔画信息
struct StrokeInfo {
    QString     name;           // 笔画名称（横、竖、撇、捺、折等）
    QPainterPath path;          // 笔画标准路径
    QColor      color;          // 提示颜色
    int         order;          // 笔画顺序
};

// 单个汉字练习单元
struct CharTemplate {
    QString             character;          // 汉字
    CalligraphyStyle    style;              // 字体风格
    QList<StrokeInfo>   strokes;           // 笔画列表
    QFont               font;              // 渲染字体
    QString             pinyin;            // 拼音
    QString             meaning;           // 简单释义
};

// 书写评分结果
struct ScoreResult {
    int     totalScore;         // 总分（0-100）
    int     strokeScore;        // 笔画分（形态）
    int     positionScore;      // 位置分（笔画位置）
    int     orderScore;         // 笔顺分
    int     proportionScore;    // 比例分（结构）
    QString feedback;           // 文字反馈
    QList<int> strokeScores;    // 各笔画得分
};

class CalligraphyTemplate : public QObject
{
    Q_OBJECT
public:
    explicit CalligraphyTemplate(QObject* parent = nullptr);

    // 加载字帖
    void loadTemplate(const QString& charStr, CalligraphyStyle style);
    CharTemplate currentTemplate() const { return m_template; }

    // 获取字帖渲染图（用于显示底图）
    QImage renderTemplate(const QSize& size, qreal opacity = 0.3) const;

    // 获取米字格/九宫格辅助线路径
    QPainterPath getGuideLines(const QRectF& rect,
                                bool miGrid = true) const;

    // 获取当前应该书写的笔画提示（高亮显示）
    StrokeInfo currentStrokeHint() const;
    void advanceStroke();
    void resetStroke();

    // 获取所有内置字符
    static QList<QString> builtinChars(CalligraphyStyle style);

    // 风格名称
    static QString styleName(CalligraphyStyle style);
    static QFont   styleFont(CalligraphyStyle style);

signals:
    void templateLoaded(const CharTemplate& templ);
    void strokeChanged(int strokeIndex);

private:
    void buildStrokeInfo(const QString& ch, CalligraphyStyle style);
    CharTemplate    m_template;
    int             m_currentStrokeIndex;
};
