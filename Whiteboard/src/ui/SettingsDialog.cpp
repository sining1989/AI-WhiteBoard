#include "SettingsDialog.h"
#include "core/AppConfig.h"
#include <QVBoxLayout>
#include <QFormLayout>
#include <QDebug>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QApplication>
#include <QComboBox>
#include <QSpinBox>

// ── 公共 ComboBox 样式（更大、有清晰下拉箭头）──────────────────────
static const char* COMBO_QSS = R"(
    QComboBox {
        border: 1px solid #c8cdd2;
        border-radius: 5px;
        padding: 4px 10px 4px 10px;
        font-size: 13px;
        background: white;
        color: #333;
        min-height: 30px;
    }
    QComboBox:hover  { border-color: #4285f4; background: #f8fbff; }
    QComboBox:focus  { border-color: #4285f4; }
    QComboBox::drop-down {
        subcontrol-origin: padding;
        subcontrol-position: top right;
        width: 28px;
        border-left: 1px solid #e2e6ea;
        border-radius: 0 5px 5px 0;
        background: #f5f7fa;
    }
    QComboBox::down-arrow {
        image: none;
        border-left:  5px solid transparent;
        border-right: 5px solid transparent;
        border-top:   6px solid #666;
        width: 0; height: 0;
    }
    QComboBox QAbstractItemView {
        border: 1px solid #c8cdd2;
        border-radius: 4px;
        background: white;
        selection-background-color: #e8f0fe;
        selection-color: #1a73e8;
        font-size: 13px;
        padding: 2px;
    }
)";

// ── 公共 SpinBox 样式 ────────────────────────────────────────────────
static const char* SPIN_QSS = R"(
    QSpinBox {
        border: 1px solid #c8cdd2;
        border-radius: 5px;
        padding: 4px 10px;
        font-size: 13px;
        background: white;
        color: #333;
        min-height: 30px;
    }
    QSpinBox:hover { border-color: #4285f4; background: #f8fbff; }
    QSpinBox:focus { border-color: #4285f4; }
    QSpinBox::up-button, QSpinBox::down-button {
        width: 20px; border: none; background: #f5f7fa;
    }
    QSpinBox::up-button   { border-radius: 0 5px 0 0; border-left: 1px solid #e2e6ea; border-bottom: 1px solid #e2e6ea; }
    QSpinBox::down-button { border-radius: 0 0 5px 0; border-left: 1px solid #e2e6ea; }
    QSpinBox::up-arrow    { image: none; border-left:4px solid transparent; border-right:4px solid transparent; border-bottom:5px solid #666; }
    QSpinBox::down-arrow  { image: none; border-left:4px solid transparent; border-right:4px solid transparent; border-top:5px solid #666; }
)";

// ── GroupBox 公共样式 ─────────────────────────────────────────────────
static const char* GROUP_QSS = R"(
    QGroupBox {
        font-size: 12px; font-weight: bold; color: #555;
        border: 1px solid #e0e0e0; border-radius: 6px;
        margin-top: 10px; padding-top: 8px;
        background: rgba(248,250,255,50);
    }
    QGroupBox::title {
        subcontrol-origin: margin; subcontrol-position: top left;
        padding: 0 6px; color: #555;
    }
)";

SettingsDialog::SettingsDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle("⚙ 设置");
    setFixedSize(400, 460);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 20, 20, 12);
    mainLayout->setSpacing(12);

    // ── 标题 ──────────────────────────────────────────────────────
    QLabel* titleLabel = new QLabel("⚙  设置", this);
    titleLabel->setStyleSheet("font-size: 16px; font-weight: bold; color: #333; padding-bottom: 4px;");
    mainLayout->addWidget(titleLabel);

    // ── 语言设置 ──────────────────────────────────────────────────
    QGroupBox* langGroup = new QGroupBox("语言 / Language", this);
    langGroup->setStyleSheet(GROUP_QSS);
    QFormLayout* langLayout = new QFormLayout(langGroup);
    langLayout->setLabelAlignment(Qt::AlignLeft);
    langLayout->setSpacing(10);
    langLayout->setContentsMargins(12, 8, 12, 12);

    m_langCombo = new QComboBox(this);
    m_langCombo->addItems({"中文", "English"});
    m_langCombo->setStyleSheet(COMBO_QSS);
    m_langCombo->setMinimumWidth(160);
    langLayout->addRow("界面语言：", m_langCombo);
    mainLayout->addWidget(langGroup);

    // ── 风格设置 ──────────────────────────────────────────────────
    QGroupBox* styleGroup = new QGroupBox("界面风格 / Style", this);
    styleGroup->setStyleSheet(GROUP_QSS);
    QFormLayout* styleLayout = new QFormLayout(styleGroup);
    styleLayout->setLabelAlignment(Qt::AlignLeft);
    styleLayout->setSpacing(10);
    styleLayout->setContentsMargins(12, 8, 12, 12);

    m_styleCombo = new QComboBox(this);
    m_styleCombo->addItems({"默认蓝色", "简约白色", "深色专业"});
    m_styleCombo->setStyleSheet(COMBO_QSS);
    m_styleCombo->setMinimumWidth(160);
    styleLayout->addRow("主题风格：", m_styleCombo);
    mainLayout->addWidget(styleGroup);

    // ── 画笔设置 ──────────────────────────────────────────────────
    QGroupBox* penGroup = new QGroupBox("画笔 / Pen", this);
    penGroup->setStyleSheet(GROUP_QSS);
    QFormLayout* penLayout = new QFormLayout(penGroup);
    penLayout->setLabelAlignment(Qt::AlignLeft);
    penLayout->setSpacing(10);
    penLayout->setContentsMargins(12, 8, 12, 12);

    m_penWidthSpin = new QSpinBox(this);
    m_penWidthSpin->setRange(1, 20);
    m_penWidthSpin->setValue(3);
    m_penWidthSpin->setSuffix("  px");
    m_penWidthSpin->setStyleSheet(SPIN_QSS);
    m_penWidthSpin->setMinimumWidth(120);
    penLayout->addRow("默认笔宽：", m_penWidthSpin);
    mainLayout->addWidget(penGroup);

    // ── 橡皮擦设置 ────────────────────────────────────────────────
    QGroupBox* eraserGroup = new QGroupBox("橡皮擦 / Eraser", this);
    eraserGroup->setStyleSheet(GROUP_QSS);
    QFormLayout* eraserLayout = new QFormLayout(eraserGroup);
    eraserLayout->setLabelAlignment(Qt::AlignLeft);
    eraserLayout->setSpacing(10);
    eraserLayout->setContentsMargins(12, 8, 12, 12);

    m_eraserSizeSpin = new QSpinBox(this);
    m_eraserSizeSpin->setRange(5, 200);
    m_eraserSizeSpin->setValue(30);
    m_eraserSizeSpin->setSuffix("  px");
    m_eraserSizeSpin->setStyleSheet(SPIN_QSS);
    m_eraserSizeSpin->setMinimumWidth(120);
    eraserLayout->addRow("默认大小：", m_eraserSizeSpin);
    mainLayout->addWidget(eraserGroup);

    // ── 按钮行 ────────────────────────────────────────────────────
    QHBoxLayout* btnLayout = new QHBoxLayout();
    btnLayout->addStretch();

    QPushButton* cancelBtn = new QPushButton("取消", this);
    cancelBtn->setFixedSize(80, 34);
    cancelBtn->setStyleSheet(R"(
        QPushButton {
            border: 1px solid #ccc; border-radius: 6px;
            padding: 4px 16px; font-size: 12px; background: #f5f5f5; color: #333;
        }
        QPushButton:hover { background: #e8e8e8; }
    )");
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);

    QPushButton* okBtn = new QPushButton("确定", this);
    okBtn->setFixedSize(80, 34);
    okBtn->setStyleSheet(R"(
        QPushButton {
            border: none; border-radius: 6px;
            padding: 4px 16px; font-size: 12px;
            background: #4285f4; color: white; font-weight: bold;
        }
        QPushButton:hover { background: #3367d6; }
    )");
    connect(okBtn, &QPushButton::clicked, this, &SettingsDialog::onOK);

    btnLayout->addWidget(cancelBtn);
    btnLayout->addSpacing(8);
    btnLayout->addWidget(okBtn);
    mainLayout->addLayout(btnLayout);

    // 整体背景
    setStyleSheet("SettingsDialog { background: rgba(250, 252, 255, 252); }");

    // ── 从 AppConfig 读取已保存值，初始化控件 ─────────────────────
    QString savedLang = AppConfig::instance().language();
    m_langCombo->setCurrentIndex(savedLang == "en" ? 1 : 0);

    QString savedStyle = AppConfig::instance().getSetting("Style/theme", "默认蓝色").toString();
    int styleIdx = m_styleCombo->findText(savedStyle);
    if (styleIdx >= 0) m_styleCombo->setCurrentIndex(styleIdx);

    int savedPenWidth = AppConfig::instance().penWidth();
    if (savedPenWidth > 0) m_penWidthSpin->setValue(savedPenWidth);

    int savedEraserSize = AppConfig::instance().eraserSize();
    if (savedEraserSize > 0) m_eraserSizeSpin->setValue(savedEraserSize);
}

SettingsDialog::~SettingsDialog()
{
}

// 由 MainWindow 在创建后调用，传入当前工具栏使用的笔宽和橡皮擦大小
void SettingsDialog::setCurrentValues(int penWidth, int eraserSize)
{
    if (m_penWidthSpin  && penWidth   > 0) m_penWidthSpin->setValue(penWidth);
    if (m_eraserSizeSpin && eraserSize > 0) m_eraserSizeSpin->setValue(eraserSize);
}

void SettingsDialog::onApply()
{
    // ── 保存所有参数到 AppConfig ──────────────────────────────────
    int penWidth   = m_penWidthSpin->value();
    int eraserSize = m_eraserSizeSpin->value();
    AppConfig::instance().setPenWidth(penWidth);
    AppConfig::instance().setEraserSize(eraserSize);

    // 语言
    QString lang     = m_langCombo->currentText();
    QString langCode = (lang == "English") ? "en" : "zh";
    AppConfig::instance().setLanguage(langCode);

    // 风格
    QString styleName = m_styleCombo->currentText();
    AppConfig::instance().setSetting("Style/theme", styleName);

    // 持久化到磁盘（退出时记住）
    AppConfig::instance().sync();

    // ── 发出信号，由 MainWindow 在对话框关闭后处理 ─────────────────
    // 风格信号：MainWindow 延迟应用 QSS（避免在对话框调用栈内 setStyleSheet 崩溃）
    emit styleChanged(styleName);

    // 语言信号：MainWindow 延迟切换翻译器并刷新 UI
    emit languageChanged(langCode);
}

void SettingsDialog::onOK()
{
    onApply();
    accept();
}
