#include "AppConfig.h"
#include <QCoreApplication>
#include <QRect>

AppConfig& AppConfig::instance()
{
    static AppConfig inst;
    return inst;
}

AppConfig::AppConfig()
{
    QCoreApplication::setOrganizationName("WhiteboardApp");
    QCoreApplication::setApplicationName("Whiteboard");
    m_settings = new QSettings();
}

void AppConfig::loadSettings()
{
    // 预加载配置（如需要）
}

void AppConfig::saveSettings()
{
    m_settings->sync();
}

void AppConfig::setLastOpenPath(const QString& path)
{
    m_settings->setValue("Paths/lastOpenPath", path);
}

QString AppConfig::lastOpenPath() const
{
    return m_settings->value("Paths/lastOpenPath", "").toString();
}

void AppConfig::setPenColor(const QColor& color)
{
    m_settings->setValue("Pen/color", color.name());
}

QColor AppConfig::penColor() const
{
    return QColor(m_settings->value("Pen/color", "#000000").toString());
}

void AppConfig::setPenWidth(int width)
{
    m_settings->setValue("Pen/width", width);
}

int AppConfig::penWidth() const
{
    return m_settings->value("Pen/width", 3).toInt();
}

void AppConfig::setEraserSize(int size)
{
    m_settings->setValue("Eraser/size", size);
}

int AppConfig::eraserSize() const
{
    return m_settings->value("Eraser/size", 16).toInt();
}

void AppConfig::setWindowGeometry(const QRect& geo)
{
    m_settings->beginGroup("Window");
    m_settings->setValue("x", geo.x());
    m_settings->setValue("y", geo.y());
    m_settings->setValue("width", geo.width());
    m_settings->setValue("height", geo.height());
    m_settings->endGroup();
}

QRect AppConfig::windowGeometry() const
{
    m_settings->beginGroup("Window");
    int x = m_settings->value("x", -1).toInt();
    int y = m_settings->value("y", -1).toInt();
    int w = m_settings->value("width", 1280).toInt();
    int h = m_settings->value("height", 800).toInt();
    m_settings->endGroup();
    
    if (x < 0 || y < 0) {
        return QRect(100, 100, w, h);  // 默认位置
    }
    return QRect(x, y, w, h);
}

void AppConfig::setWindowState(const QByteArray& state)
{
    m_settings->setValue("Window/state", state);
}

QByteArray AppConfig::windowState() const
{
    return m_settings->value("Window/state", QByteArray()).toByteArray();
}

void AppConfig::setLanguage(const QString& lang)
{
    m_settings->setValue("General/language", lang);
}

QString AppConfig::language() const
{
    return m_settings->value("General/language", "zh").toString();
}

void AppConfig::setSetting(const QString& key, const QVariant& value)
{
    m_settings->setValue(key, value);
}

QVariant AppConfig::getSetting(const QString& key, const QVariant& defaultValue) const
{
    return m_settings->value(key, defaultValue);
}

void AppConfig::sync()
{
    m_settings->sync();
}
