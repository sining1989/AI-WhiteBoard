#pragma once
#include <QWidget>
#include "modules/calligraphy/CalligraphyTemplate.h"
#include "modules/calligraphy/StrokeScorer.h"

class QLabel;
class QComboBox;
class QPushButton;
class QProgressBar;
class QCheckBox;
class QSlider;
class WhiteboardScene;
class CalligraphyMode;

// ============================================================
// CalligraphyPanel - 书法字帖面板
// 选字、选风格、显示笔画提示、评分结果
// 通过 setScene() 与白板场景连接，实现真实评分
// ============================================================
class CalligraphyPanel : public QWidget
{
    Q_OBJECT
public:
    explicit CalligraphyPanel(QWidget* parent = nullptr);

    // 注入白板场景（由 MainWindow 调用）
    void setScene(WhiteboardScene* scene);

signals:
    void templateActivated(const CharTemplate& templ);
    void evaluationRequested();
    // 书法模式开关变化
    void calligraphyModeToggled(bool enabled);

public slots:
    void onScoreReceived(const ScoreResult& result);
    // 由 WhiteboardScene::calligraphyStrokeFinished 触发，更新进度
    void onStrokeFinished(const QList<QPointF>& stroke);
    // 书法模式全部笔画完成
    void onAllStrokesCompleted(const ScoreResult& result);

private slots:
    void onStyleChanged(int idx);
    void onCharSelected(const QString& ch);
    void onLoadTemplate();
    void onNextStroke();
    void onResetStroke();
    void onEvaluate();
    void onCalligraphyModeToggled(bool checked);

private:
    void setupUI();
    void updateStrokeHint();
    void buildCharButtons(CalligraphyStyle style);
    CalligraphyStyle currentStyle() const;

    // 数据层
    CalligraphyTemplate* m_template;
    StrokeScorer*        m_scorer;
    CalligraphyMode*     m_calligraphyMode;  // 书法控制器（注入或内建）
    WhiteboardScene*     m_scene;            // 白板场景引用

    // UI
    QComboBox*    m_styleCombo;
    QCheckBox*    m_matchCheck;     // 实时匹配开关
    QCheckBox*    m_hintCheck;      // 笔画提示开关
    QPushButton*  m_modeToggleBtn;  // 开启/关闭书法模式
    QLabel*       m_charPreview;
    QLabel*       m_strokeHint;
    QLabel*       m_scoreLabel;
    QLabel*       m_speedLabel;     // 书写速度指示
    QProgressBar* m_scoreBar;
    QProgressBar* m_strokeProgressBar; // 单笔画匹配进度
    QPushButton*  m_loadBtn;
    QPushButton*  m_nextStrokeBtn;
    QPushButton*  m_resetBtn;
    QPushButton*  m_evaluateBtn;
    QWidget*      m_charButtonArea;
    QSlider*      m_writingRectSizeSlider; // 书写区域大小

    QString       m_selectedChar;
    bool          m_calligraphyActive;
};
