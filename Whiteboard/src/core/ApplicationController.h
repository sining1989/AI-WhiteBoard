#pragma once
#include <QObject>
#include <QStackedWidget>

// ============================================================
// ApplicationController - 统一管理多视图切换
// 协调白板、网页、文档、桌面视图的展示
// ============================================================
class ApplicationController : public QObject
{
    Q_OBJECT
public:
    // 视图类型枚举
    enum ViewType {
        View_Whiteboard = 0,
        View_WebPage,
        View_Document,
        View_Desktop
    };
    Q_ENUM(ViewType)

    explicit ApplicationController(QStackedWidget* viewStack, QObject* parent = nullptr);
    
    // 获取单例实例
    static ApplicationController* instance() { return s_instance; }
    
    // 获取当前视图类型
    ViewType currentView() const { return m_currentView; }
    
    // 切换到指定视图（自动隐藏其他视图）
    Q_INVOKABLE void switchTo(ViewType view);
    
    // 快捷切换方法
    Q_INVOKABLE void showWhiteboard() { switchTo(View_Whiteboard); }
    Q_INVOKABLE void showWebPage()    { switchTo(View_WebPage); }
    Q_INVOKABLE void showDocument()   { switchTo(View_Document); }
    Q_INVOKABLE void showDesktop()    { switchTo(View_Desktop); }
    
    // 视图索引设置（供 MainWindow 调用）
    void setViewIndex(ViewType type, int index);
    
signals:
    void viewChanged(ViewType newView, ViewType oldView);
    
private:
    static ApplicationController* s_instance;
    
    QStackedWidget* m_viewStack;
    ViewType m_currentView;
    
    // 各视图在 viewStack 中的索引
    int m_whiteboardIndex;
    int m_webpageIndex;
    int m_documentIndex;
    int m_desktopIndex;
};
