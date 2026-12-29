#pragma once
#include <QDialog>
#include <QComboBox>
#include <QSpinBox>

// ============================================================
// SettingsDialog - 全局设置对话框
// 支持语言切换、UI风格、默认画笔宽度、橡皮擦大小
// ============================================================
class SettingsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SettingsDialog(QWidget* parent = nullptr);
    ~SettingsDialog();

    // 设置当前工具栏使用的笔宽和橡皮擦大小（联动显示）
    void setCurrentValues(int penWidth, int eraserSize);

signals:
    void styleChanged(const QString& styleName);
    void languageChanged(const QString& langCode);  // 语言切换信号（en/zh）

private:
    QComboBox* m_langCombo = nullptr;
    QComboBox* m_styleCombo = nullptr;
    QSpinBox*  m_penWidthSpin = nullptr;
    QSpinBox*  m_eraserSizeSpin = nullptr;

private slots:
    void onApply();
    void onOK();
};
