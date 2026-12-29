#pragma once

#include <QWidget>
#include <QString>

class QLabel;
class QScrollArea;
class QPushButton;
class QSizeGrip;

// ============================================================
// AnalysisResultWindow —— 解析结果浮窗（任务19）
//
// 需求：
//   "解析完后的结果在课件视图区右侧单独弹出一个可缩放、可关闭的窗口单独显示"
//
// 实现要点：
//   - 顶层 Qt::Tool 窗口（父对象为课件视图）：自带系统标题栏 → 原生
//     可拖动 / 可关闭 / 拖边框可缩放，且始终浮在课件视图之上；
//   - 额外提供右下角 QSizeGrip，缩放更直观；
//   - 正文放进 QScrollArea，长内容（服务端原文、多个链接）不再顶出屏幕；
//   - 链接可点（http/https 走系统浏览器，file:// 打开目录）；
//   - 关闭按钮只隐藏窗口，下次解析原样复用（不销毁、不重建）。
// ============================================================
class AnalysisResultWindow : public QWidget
{
    Q_OBJECT

public:
    explicit AnalysisResultWindow(QWidget* parent = nullptr);

    // 写入结果正文
    //   title    : 标题行文字（默认"🧮 解析结果"）
    //   text     : 正文；richText=true 时按富文本渲染（链接可点）
    void setResult(const QString& title,
                   const QString& text,
                   bool richText = false);

    // 状态行（标题下方的小字，例如"✅ 已完成 / ⏳ 进行中 / ⏹ 已停止"）
    void setStatusText(const QString& text, const QString& color = "#5f6368");

    // 在 anchor 的右侧弹出（anchor 一般是右侧内容栈 m_rightStack）
    void popupAtRightOf(QWidget* anchor);

private slots:
    void onCopyClicked();

private:
    QLabel*      m_titleLabel  = nullptr;
    QLabel*      m_statusLabel = nullptr;
    QLabel*      m_bodyLabel   = nullptr;
    QScrollArea* m_scroll      = nullptr;
    QPushButton* m_copyBtn     = nullptr;
    QPushButton* m_closeBtn    = nullptr;
    QSizeGrip*   m_grip        = nullptr;
};
