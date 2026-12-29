#pragma once
#include <QWidget>
#include <QColor>

class QLabel;
class QSlider;
class QSpinBox;
class QPushButton;

// ============================================================
// ColorPicker - 颜色选择器 + 笔宽控制
// ============================================================
class ColorPicker : public QWidget
{
    Q_OBJECT
public:
    explicit ColorPicker(QWidget* parent = nullptr);

    QColor currentColor() const { return m_color; }
    int    penWidth() const;

signals:
    void colorChanged(const QColor& color);
    void penWidthChanged(int width);

private slots:
    void onPickColor();
    void onPresetColor(const QColor& c);

private:
    void setupUI();
    void setColor(const QColor& c);

    QColor      m_color;
    QLabel*     m_colorPreview;
    QSlider*    m_widthSlider;
    QSpinBox*   m_widthSpin;
};
