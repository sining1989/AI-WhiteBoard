#pragma once
#include <QObject>
#include <QTranslator>
#include <QString>

// ============================================================
// TranslatorManager - 多语言翻译管理器
// ============================================================
class TranslatorManager : public QObject
{
    Q_OBJECT
public:
    static TranslatorManager& instance();

    // 加载翻译文件
    bool load(const QString& qmFile);

    // 切换语言
    void switchLanguage(const QString& lang);

    // 获取当前语言
    QString currentLanguage() const;

signals:
    void languageChanged();

private:
    TranslatorManager();
    ~TranslatorManager();
    TranslatorManager(const TranslatorManager&) = delete;
    TranslatorManager& operator=(const TranslatorManager&) = delete;

    QTranslator m_translator;
};

// 便捷宏 - 翻译字符串
#define TR(ctx, msg) QCoreApplication::translate(ctx, msg)
