#include "CalligraphyPanel.h"
#include "core/WhiteboardScene.h"
#include "tools/CalligraphyMode.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QLabel>
#include <QComboBox>
#include <QPushButton>
#include <QProgressBar>
#include <QCheckBox>
#include <QGridLayout>
#include <QScrollArea>
#include <QToolButton>
#include <QSlider>
#include <QFont>

CalligraphyPanel::CalligraphyPanel(QWidget* parent)
    : QWidget(parent)
    , m_scene(nullptr)
    , m_calligraphyMode(nullptr)
    , m_selectedChar("永")
    , m_calligraphyActive(false)
{
    m_template = new CalligraphyTemplate(this);
    m_scorer   = new StrokeScorer(this);

    connect(m_template, &CalligraphyTemplate::strokeChanged,
            this, &CalligraphyPanel::updateStrokeHint);
    connect(m_scorer, &StrokeScorer::scoreCalculated,
            this, &CalligraphyPanel::onScoreReceived);

    setupUI();
    buildCharButtons(Style_Kai);
}

void CalligraphyPanel::setScene(WhiteboardScene* scene)
{
    m_scene = scene;
    if (!m_scene) return;

    // 创建书法模式控制器并注入场景
    m_calligraphyMode = new CalligraphyMode(m_scene, this);
    m_scene->setCalligraphyMode(m_calligraphyMode);

    // 连接场景信号：笔画完成 → 更新进度
    connect(m_scene, &WhiteboardScene::calligraphyStrokeFinished,
            this, &CalligraphyPanel::onStrokeFinished);

    // 连接书法控制器信号
    connect(m_calligraphyMode, &CalligraphyMode::strokeMatched,
            [this](int idx) {
                int total = m_template->currentTemplate().strokes.size();
                m_strokeHint->setText(
                    QString("<span style='color:#4ec'>✓ 第%1笔匹配！</span>  进度: %2/%3")
                    .arg(idx+1).arg(idx+1).arg(total));
                m_strokeHint->setTextFormat(Qt::RichText);
                m_strokeProgressBar->setValue(0); // 重置单笔进度
                updateStrokeHint();
            });

    connect(m_calligraphyMode, &CalligraphyMode::strokeProgress,
            [this](qreal score) {
                int pct = static_cast<int>(score * 100);
                m_strokeProgressBar->setValue(pct);
                // 颜色：绿=匹配，红=不匹配
                QString color = (score > 0.5) ? "#27ae60" : "#e74c3c";
                m_strokeProgressBar->setStyleSheet(
                    QString("QProgressBar { background:#333; border:1px solid #666; border-radius:3px; }"
                            "QProgressBar::chunk { background:%1; border-radius:2px; }").arg(color));
            });

    connect(m_calligraphyMode, &CalligraphyMode::allStrokesCompleted,
            this, &CalligraphyPanel::onAllStrokesCompleted);

    // 速度指示
    connect(m_scene, &WhiteboardScene::calligraphySpeedChanged,
            [this](qreal speed) {
                // speed: px/ms，0.1以下为慢，0.5以上为快
                int level = qBound(1, static_cast<int>(speed / 0.1) + 1, 5);
                QString bars;
                for (int i = 1; i <= 5; ++i)
                    bars += (i <= level) ? "▮" : "▯";
                m_speedLabel->setText(QString("速度 %1 %2 px/ms")
                    .arg(bars)
                    .arg(speed, 0, 'f', 2));
            });
}

// ============================================================
// UI 搭建
// ============================================================
void CalligraphyPanel::setupUI()
{
    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(6);
    setMinimumWidth(240);

    // ---- 书法模式开关 ----
    m_modeToggleBtn = new QPushButton("⚡ 开启书法练习模式", this);
    m_modeToggleBtn->setCheckable(true);
    m_modeToggleBtn->setStyleSheet(
        "QPushButton { background:#444; color:#ccc; border-radius:5px; "
        "padding:8px; font-weight:bold; border:2px solid #666; }"
        "QPushButton:checked { background:#1a5580; color:#4ec; border-color:#4ec; }"
        "QPushButton:hover { background:#555; }");
    connect(m_modeToggleBtn, &QPushButton::toggled,
            this, &CalligraphyPanel::onCalligraphyModeToggled);
    layout->addWidget(m_modeToggleBtn);

    // ---- 字体风格选择 ----
    auto* styleGroup = new QGroupBox("书法风格", this);
    auto* sgl = new QHBoxLayout(styleGroup);
    m_styleCombo = new QComboBox(this);
    m_styleCombo->addItems({"楷书", "行书", "隶书"});
    m_styleCombo->setStyleSheet("QComboBox { background:#444; color:#ccc; border:1px solid #666; "
                                "border-radius:3px; padding:2px; }");
    connect(m_styleCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &CalligraphyPanel::onStyleChanged);
    sgl->addWidget(m_styleCombo);
    layout->addWidget(styleGroup);

    // ---- 汉字选择区域 ----
    auto* charGroup = new QGroupBox("选择汉字", this);
    auto* cgl = new QVBoxLayout(charGroup);
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFixedHeight(120);
    scroll->setStyleSheet("QScrollArea { border: none; }");
    m_charButtonArea = new QWidget();
    scroll->setWidget(m_charButtonArea);
    cgl->addWidget(scroll);
    layout->addWidget(charGroup);

    // ---- 字帖预览 ----
    auto* previewGroup = new QGroupBox("字帖范字", this);
    auto* pgl = new QVBoxLayout(previewGroup);
    m_charPreview = new QLabel(this);
    m_charPreview->setFixedSize(110, 110);
    m_charPreview->setAlignment(Qt::AlignCenter);
    m_charPreview->setStyleSheet(
        "background: white; border: 2px solid #888; border-radius: 4px; "
        "font-size: 68px; font-family: '楷体', 'KaiTi', serif;");
    m_charPreview->setText("永");
    pgl->addWidget(m_charPreview, 0, Qt::AlignCenter);

    m_loadBtn = new QPushButton("加载字帖 → 开始练习", this);
    m_loadBtn->setStyleSheet("QPushButton { background:#2979a5; color:white; "
                             "border-radius:4px; padding:6px; font-weight:bold; }"
                             "QPushButton:hover { background:#3a90c0; }");
    connect(m_loadBtn, &QPushButton::clicked, this, &CalligraphyPanel::onLoadTemplate);
    pgl->addWidget(m_loadBtn);
    layout->addWidget(previewGroup);

    // ---- 笔画练习区 ----
    auto* strokeGroup = new QGroupBox("笔画练习", this);
    auto* stgl = new QVBoxLayout(strokeGroup);

    // 开关行
    auto* optLayout = new QHBoxLayout();
    m_matchCheck = new QCheckBox("实时匹配", this);
    m_matchCheck->setChecked(true);
    m_matchCheck->setStyleSheet("color: #ddd;");
    optLayout->addWidget(m_matchCheck);

    m_hintCheck = new QCheckBox("笔画提示", this);
    m_hintCheck->setChecked(true);
    m_hintCheck->setStyleSheet("color: #ddd;");
    optLayout->addWidget(m_hintCheck);
    stgl->addLayout(optLayout);

    // 当前笔画提示
    m_strokeHint = new QLabel("点击「加载字帖」开始练习", this);
    m_strokeHint->setStyleSheet("color: #aaa; font-size: 11px;");
    m_strokeHint->setWordWrap(true);
    stgl->addWidget(m_strokeHint);

    // 单笔画匹配进度条
    m_strokeProgressBar = new QProgressBar(this);
    m_strokeProgressBar->setRange(0, 100);
    m_strokeProgressBar->setValue(0);
    m_strokeProgressBar->setFixedHeight(8);
    m_strokeProgressBar->setTextVisible(false);
    m_strokeProgressBar->setStyleSheet(
        "QProgressBar { background:#333; border:1px solid #666; border-radius:3px; }"
        "QProgressBar::chunk { background:#4ec; border-radius:2px; }");
    stgl->addWidget(m_strokeProgressBar);

    auto* strokeBtns = new QHBoxLayout();
    m_nextStrokeBtn = new QPushButton("下一笔 →", this);
    m_resetBtn      = new QPushButton("重置", this);
    QString btnStyle = "QPushButton { background:#444; color:#ccc; border-radius:3px; "
                       "padding:4px 8px; } QPushButton:hover { background:#4c7c9f; color:white; }";
    m_nextStrokeBtn->setStyleSheet(btnStyle);
    m_resetBtn->setStyleSheet(btnStyle);
    connect(m_nextStrokeBtn, &QPushButton::clicked, this, &CalligraphyPanel::onNextStroke);
    connect(m_resetBtn,      &QPushButton::clicked, this, &CalligraphyPanel::onResetStroke);
    strokeBtns->addWidget(m_nextStrokeBtn);
    strokeBtns->addWidget(m_resetBtn);
    stgl->addLayout(strokeBtns);
    layout->addWidget(strokeGroup);

    // ---- 速度指示 ----
    m_speedLabel = new QLabel("速度 ▯▯▯▯▯  --", this);
    m_speedLabel->setStyleSheet("color:#888; font-size:10px; font-family: monospace;");
    layout->addWidget(m_speedLabel);

    // ---- 书写区域大小控制 ----
    auto* rectGroup = new QGroupBox("书写区域大小", this);
    auto* rgl = new QHBoxLayout(rectGroup);
    QLabel* rectLabel = new QLabel("大小:", this);
    rectLabel->setStyleSheet("color:#aaa; font-size:10px;");
    m_writingRectSizeSlider = new QSlider(Qt::Horizontal, this);
    m_writingRectSizeSlider->setRange(200, 600);
    m_writingRectSizeSlider->setValue(400);
    m_writingRectSizeSlider->setStyleSheet(
        "QSlider::groove:horizontal { background:#444; height:4px; border-radius:2px; }"
        "QSlider::handle:horizontal { background:#4c7c9f; width:12px; height:12px; "
        "margin:-4px 0; border-radius:6px; }");
    connect(m_writingRectSizeSlider, &QSlider::valueChanged, [this](int val) {
        if (m_scene) {
            qreal cx = m_scene->width()  / 2.0;
            qreal cy = m_scene->height() / 2.0;
            m_scene->setCalligraphyRect(QRectF(cx - val/2.0, cy - val/2.0, val, val));
        }
    });
    rgl->addWidget(rectLabel);
    rgl->addWidget(m_writingRectSizeSlider);
    layout->addWidget(rectGroup);

    // ---- 书写评分 ----
    auto* scoreGroup = new QGroupBox("书写评分", this);
    auto* scgl = new QVBoxLayout(scoreGroup);

    m_evaluateBtn = new QPushButton("🏆 评分我的书写", this);
    m_evaluateBtn->setStyleSheet(
        "QPushButton { background:#2d862d; color:white; border-radius:4px; "
        "padding:6px; font-weight:bold; } "
        "QPushButton:hover { background:#3aa33a; }");
    connect(m_evaluateBtn, &QPushButton::clicked, this, &CalligraphyPanel::onEvaluate);
    scgl->addWidget(m_evaluateBtn);

    m_scoreBar = new QProgressBar(this);
    m_scoreBar->setRange(0, 100);
    m_scoreBar->setValue(0);
    m_scoreBar->setFormat("得分: %v / 100");
    m_scoreBar->setStyleSheet(
        "QProgressBar { background:#333; border:1px solid #666; border-radius:4px; "
        "color:white; text-align:center; }"
        "QProgressBar::chunk { background:#27ae60; border-radius:3px; }");
    scgl->addWidget(m_scoreBar);

    m_scoreLabel = new QLabel("", this);
    m_scoreLabel->setStyleSheet("color: #aaa; font-size: 10px;");
    m_scoreLabel->setWordWrap(true);
    scgl->addWidget(m_scoreLabel);
    layout->addWidget(scoreGroup);

    layout->addStretch();
}

void CalligraphyPanel::buildCharButtons(CalligraphyStyle style)
{
    // 清空现有按钮
    if (m_charButtonArea->layout())
        delete m_charButtonArea->layout();

    auto* grid = new QGridLayout(m_charButtonArea);
    grid->setSpacing(2);
    grid->setContentsMargins(2,2,2,2);

    QList<QString> chars = CalligraphyTemplate::builtinChars(style);
    int col = 0, row = 0;
    for (const QString& ch : chars) {
        auto* btn = new QToolButton(m_charButtonArea);
        btn->setText(ch);
        btn->setFixedSize(28, 28);
        btn->setStyleSheet(
            "QToolButton { background:#444; color:#eee; border:1px solid #666; "
            "border-radius:3px; font-size:14px; font-family:'楷体'; }"
            "QToolButton:hover { background:#2979a5; color:white; }"
            "QToolButton:checked { background:#1a5580; color:white; border-color:#4ec; }");
        btn->setCheckable(true);
        connect(btn, &QToolButton::clicked, [this, ch]() {
            onCharSelected(ch);
        });
        grid->addWidget(btn, row, col);
        if (++col >= 7) { col = 0; row++; }
    }
}

CalligraphyStyle CalligraphyPanel::currentStyle() const
{
    static const QList<CalligraphyStyle> styles = {Style_Kai, Style_Xing, Style_Li};
    int idx = m_styleCombo->currentIndex();
    return (idx >= 0 && idx < styles.size()) ? styles[idx] : Style_Kai;
}

// ============================================================
// 槽函数
// ============================================================
void CalligraphyPanel::onCalligraphyModeToggled(bool checked)
{
    m_calligraphyActive = checked;
    m_modeToggleBtn->setText(checked ? "⚡ 书法练习模式（已开启）" : "⚡ 开启书法练习模式");

    if (m_scene) {
        m_scene->setCalligraphyEnabled(checked);
        if (checked && m_calligraphyMode) {
            m_calligraphyMode->setEnabled(true);
            m_calligraphyMode->setRealTimeMatch(m_matchCheck->isChecked());
            m_calligraphyMode->setStrokeHintEnabled(m_hintCheck->isChecked());
            // 同步书写区域
            int sz = m_writingRectSizeSlider->value();
            qreal cx = m_scene->width()  / 2.0;
            qreal cy = m_scene->height() / 2.0;
            m_scene->setCalligraphyRect(QRectF(cx - sz/2.0, cy - sz/2.0, sz, sz));
        } else if (m_calligraphyMode) {
            m_calligraphyMode->setEnabled(false);
        }
    }

    emit calligraphyModeToggled(checked);
}

void CalligraphyPanel::onStyleChanged(int idx)
{
    static const QList<CalligraphyStyle> styles = {Style_Kai, Style_Xing, Style_Li};
    if (idx < styles.size())
        buildCharButtons(styles[idx]);
}

void CalligraphyPanel::onCharSelected(const QString& ch)
{
    m_selectedChar = ch;
    m_charPreview->setText(ch);

    // 更新字体
    QFont f = CalligraphyTemplate::styleFont(currentStyle());
    f.setPixelSize(72);
    m_charPreview->setFont(f);
}

void CalligraphyPanel::onLoadTemplate()
{
    if (m_selectedChar.isEmpty()) {
        m_strokeHint->setText("请先选择一个汉字");
        return;
    }

    CalligraphyStyle style = currentStyle();
    m_template->loadTemplate(m_selectedChar, style);

    // 同步给书法控制器
    if (m_calligraphyMode) {
        m_calligraphyMode->loadTemplate(m_selectedChar, style);
    }

    // 清除上次书写记录
    if (m_scene) {
        m_scene->clearUserStrokes();
    }

    updateStrokeHint();
    m_strokeHint->setText(
        QString("已加载「%1」(%2)，共 <b>%3</b> 笔，请在白板书写区书写第1笔")
        .arg(m_selectedChar)
        .arg(CalligraphyTemplate::styleName(style))
        .arg(m_template->currentTemplate().strokes.size()));
    m_strokeHint->setTextFormat(Qt::RichText);

    m_scoreBar->setValue(0);
    m_scoreLabel->setText("");
    m_strokeProgressBar->setValue(0);

    // 开启书法模式
    if (!m_calligraphyActive) {
        m_modeToggleBtn->setChecked(true); // 自动开启
    }

    emit templateActivated(m_template->currentTemplate());
}

void CalligraphyPanel::onNextStroke()
{
    m_template->advanceStroke();
    if (m_calligraphyMode) m_calligraphyMode->advanceToNextStroke();
}

void CalligraphyPanel::onResetStroke()
{
    m_template->resetStroke();
    if (m_calligraphyMode) m_calligraphyMode->resetCurrentStroke();
    if (m_scene) m_scene->clearUserStrokes();
    m_scoreBar->setValue(0);
    m_scoreLabel->setText("");
    m_strokeProgressBar->setValue(0);
    updateStrokeHint();
}

void CalligraphyPanel::onEvaluate()
{
    const CharTemplate& tmpl = m_template->currentTemplate();
    if (tmpl.character.isEmpty()) {
        m_scoreLabel->setText("请先加载字帖模板！");
        return;
    }

    // ======== 真实评分：从场景获取用户笔画 ========
    if (m_scene && !m_scene->getUserStrokes().isEmpty()) {
        ScoreResult result = m_scorer->scoreHandwriting(
            m_scene->getUserStrokes(),
            tmpl,
            m_scene->calligraphyRect());
        onScoreReceived(result);
        return;
    }

    // 无书写记录时给出提示
    m_scoreLabel->setText("尚未在书写区书写，请先用毛笔/楷书工具书写后再评分。");
}

void CalligraphyPanel::onStrokeFinished(const QList<QPointF>& stroke)
{
    Q_UNUSED(stroke)
    // 更新当前笔画进度提示
    if (!m_calligraphyMode || !m_calligraphyMode->isEnabled()) return;

    int current = m_calligraphyMode->currentStrokeIndex();
    // currentTemplate() 返回值拷贝，必须先存入局部变量再访问成员，避免悬空引用
    CharTemplate tmpl = m_template->currentTemplate();
    int total = tmpl.strokes.size();
    if (current < total) {
        // 从局部变量取引用，生命周期在 if 块内安全
        const StrokeInfo& hint = tmpl.strokes[current];
        m_strokeHint->setText(
            QString("第<b>%1</b>/%2笔：<span style='color:%3'>%4</span>")
            .arg(current + 1).arg(total)
            .arg(hint.color.name()).arg(hint.name));
        m_strokeHint->setTextFormat(Qt::RichText);
    }
}

void CalligraphyPanel::onAllStrokesCompleted(const ScoreResult& result)
{
    onScoreReceived(result);
    m_strokeHint->setText(
        QString("<span style='color:#4ec'>🎉 全部 %1 笔完成！</span>")
        .arg(m_template->currentTemplate().strokes.size()));
    m_strokeHint->setTextFormat(Qt::RichText);
}

void CalligraphyPanel::onScoreReceived(const ScoreResult& result)
{
    m_scoreBar->setValue(result.totalScore);

    // 颜色随分数变化
    QString barColor;
    if (result.totalScore >= 85) barColor = "#27ae60";
    else if (result.totalScore >= 70) barColor = "#f39c12";
    else barColor = "#e74c3c";

    m_scoreBar->setStyleSheet(
        QString("QProgressBar { background:#333; border:1px solid #666; border-radius:4px; "
                "color:white; text-align:center; }"
                "QProgressBar::chunk { background:%1; border-radius:3px; }").arg(barColor));

    QString detail = QString("笔形: %1 | 位置: %2 | 笔顺: %3 | 结构: %4\n%5")
        .arg(result.strokeScore)
        .arg(result.positionScore)
        .arg(result.orderScore)
        .arg(result.proportionScore)
        .arg(result.feedback);
    m_scoreLabel->setText(detail);
}

void CalligraphyPanel::updateStrokeHint()
{
    StrokeInfo hint = m_template->currentStrokeHint();
    if (hint.name.isEmpty()) {
        m_strokeHint->setText("所有笔画已完成，点击「评分」查看结果");
        m_strokeHint->setTextFormat(Qt::PlainText);
        return;
    }
    int total = m_template->currentTemplate().strokes.size();
    m_strokeHint->setText(
        QString("第<b>%1</b>/%2笔：<span style='color:%3'>%4</span>")
        .arg(hint.order).arg(total)
        .arg(hint.color.name()).arg(hint.name));
    m_strokeHint->setTextFormat(Qt::RichText);
}
