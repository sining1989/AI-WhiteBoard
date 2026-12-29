#include "Translator.h"
#include <QApplication>
#include <QLocale>

TranslatorManager& TranslatorManager::instance()
{
    static TranslatorManager inst;
    return inst;
}

TranslatorManager::TranslatorManager() = default;
TranslatorManager::~TranslatorManager() = default;

bool TranslatorManager::load(const QString& qmFile)
{
    if (m_translator.load(qmFile)) {
        qApp->installTranslator(&m_translator);
        return true;
    }
    return false;
}

void TranslatorManager::switchLanguage(const QString& lang)
{
    QString qmFile;
    // 任务18：放宽语言标签匹配 —— 兼容 ini 里写 "zh" / "zh_CN" / "zh-CN" / "zh-Hans" 等
    const QString l = lang.trimmed().toLower().replace('_', '-');
    if (l.startsWith("zh")) {
        qmFile = ":/i18n/whiteboard_zh.qm";
    } else if (l.startsWith("en")) {
        qmFile = ":/i18n/whiteboard_en.qm";
    }

    if (!qmFile.isEmpty()) {
        qApp->removeTranslator(&m_translator);
        load(qmFile);
        emit languageChanged();
    }
}

QString TranslatorManager::currentLanguage() const
{
    QLocale locale;
    return locale.name();
}
