#include "ColorPicker.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QSlider>
#include <QSpinBox>
#include <QPushButton>
#include <QColorDialog>
#include <QToolButton>
#include <QGroupBox>

ColorPicker::ColorPicker(QWidget* parent)
    : QWidget(parent)
    , m_color(Qt::black)
{
    setupUI();
}

void ColorPicker::setupUI()
{
    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(6);
    setMinimumWidth(160);

    // 当前颜色预览
    auto* colorGroup = new QGroupBox("当前颜色", this);
    auto* cgl = new QVBoxLayout(colorGroup);

    m_colorPreview = new QLabel(this);
    m_colorPreview->setFixedHeight(36);
    m_colorPreview->setStyleSheet("background-color: #000000; border: 2px solid #888; border-radius: 4px;");
    m_colorPreview->setCursor(Qt::PointingHandCursor);
    cgl->addWidget(m_colorPreview);

    QPushButton* pickBtn = new QPushButton("选择颜色...", this);
    pickBtn->setStyleSheet("QPushButton { background:#444; color:#ccc; border-radius:4px; padding:4px; }"
                           "QPushButton:hover { background:#4c7c9f; color:white; }");
    connect(pickBtn, &QPushButton::clicked, this, &ColorPicker::onPickColor);
    cgl->addWidget(pickBtn);
    layout->addWidget(colorGroup);

    // 预设颜色网格
    auto* presetGroup = new QGroupBox("常用颜色", this);
    auto* presetGrid = new QGridLayout(presetGroup);
    presetGrid->setSpacing(3);

    static const QList<QColor> presets = {
        Qt::black, Qt::white, Qt::red, Qt::green,
        Qt::blue, Qt::yellow, Qt::cyan, Qt::magenta,
        QColor("#FF6B6B"), QColor("#4ECDC4"),
        QColor("#45B7D1"), QColor("#96CEB4"),
        QColor("#FFEAA7"), QColor("#DDA0DD"),
        QColor("#98D8C8"), QColor("#F7DC6F"),
        QColor("#8B4513"), QColor("#808080"),
        QColor("#2C3E50"), QColor("#E74C3C"),
    };

    int row = 0, col = 0;
    for (const QColor& c : presets) {
        auto* btn = new QToolButton(this);
        btn->setFixedSize(26, 26);
        btn->setStyleSheet(QString(
            "QToolButton { background: %1; border: 1px solid #666; border-radius: 3px; }"
            "QToolButton:hover { border: 2px solid white; }").arg(c.name()));
        connect(btn, &QToolButton::clicked, [this, c]() { onPresetColor(c); });
        presetGrid->addWidget(btn, row, col);
        col++;
        if (col >= 4) { col = 0; row++; }
    }
    layout->addWidget(presetGroup);

    // 笔宽控制
    auto* widthGroup = new QGroupBox("笔迹宽度", this);
    auto* wl = new QVBoxLayout(widthGroup);

    auto* wRow = new QHBoxLayout();
    m_widthSlider = new QSlider(Qt::Horizontal, this);
    m_widthSlider->setRange(1, 30);
    m_widthSlider->setValue(3);
    m_widthSpin = new QSpinBox(this);
    m_widthSpin->setRange(1, 30);
    m_widthSpin->setValue(3);
    m_widthSpin->setFixedWidth(50);
    m_widthSpin->setStyleSheet("QSpinBox { background:#444; color:#ccc; border:1px solid #666; }");

    connect(m_widthSlider, &QSlider::valueChanged,
            m_widthSpin, &QSpinBox::setValue);
    connect(m_widthSpin, QOverload<int>::of(&QSpinBox::valueChanged),
            m_widthSlider, &QSlider::setValue);
    connect(m_widthSlider, &QSlider::valueChanged,
            this, &ColorPicker::penWidthChanged);

    wRow->addWidget(m_widthSlider);
    wRow->addWidget(m_widthSpin);
    wl->addLayout(wRow);
    layout->addWidget(widthGroup);

    layout->addStretch();
}

void ColorPicker::setColor(const QColor& c)
{
    m_color = c;
    m_colorPreview->setStyleSheet(
        QString("background-color: %1; border: 2px solid #888; border-radius: 4px;")
        .arg(c.name()));
    emit colorChanged(c);
}

void ColorPicker::onPickColor()
{
    QColor c = QColorDialog::getColor(m_color, this, "选择颜色",
                                       QColorDialog::ShowAlphaChannel);
    if (c.isValid()) setColor(c);
}

void ColorPicker::onPresetColor(const QColor& c)
{
    setColor(c);
}

int ColorPicker::penWidth() const
{
    return m_widthSlider ? m_widthSlider->value() : 3;
}
