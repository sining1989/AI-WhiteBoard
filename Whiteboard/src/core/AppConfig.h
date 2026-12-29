#pragma once
#include <QSettings>
#include <QColor>
#include <QString>
#include <QRect>
#include <QByteArray>

// ============================================================
// AppConfig - 程序配置管理（QSettings）
// 保存/加载用户设置
// ============================================================
class AppConfig
{
public:
    static AppConfig& instance();
    
    // 加载/保存设置
    void loadSettings();
    void saveSettings();
    
    // 常规设置
    void setLastOpenPath(const QString& path);
    QString lastOpenPath() const;
    
    void setPenColor(const QColor& color);
    QColor penColor() const;
    
    void setPenWidth(int width);
    int penWidth() const;
    
    void setEraserSize(int size);
    int eraserSize() const;
    
    // 窗口设置
    void setWindowGeometry(const QRect& geo);
    QRect windowGeometry() const;
    
    void setWindowState(const QByteArray& state);
    QByteArray windowState() const;
    
    void setLanguage(const QString& lang);
    QString language() const;
    
    // 通用设置存取
    void setSetting(const QString& key, const QVariant& value);
    QVariant getSetting(const QString& key, const QVariant& defaultValue = QVariant()) const;
    
    void sync();  // 立即同步到磁盘
    
private:
    AppConfig();
    QSettings* m_settings;
};
