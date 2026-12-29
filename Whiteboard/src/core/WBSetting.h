#pragma once
#include <QObject>
#include <QString>
#include <QVariant>

class WBSettings;

// ============================================================
// WBSetting - 单条白板配置项
// 持有 key、当前值、默认值；值变更后发出 changed 信号
// 通过 WBSettings::registerSetting() 注入，由 WBSettings 统一持久化
// ============================================================
class WBSetting : public QObject
{
    Q_OBJECT
public:
    explicit WBSetting(QObject* parent = nullptr);
    WBSetting(WBSettings* owner, const QString& key, const QVariant& defaultValue,
              QObject* parent = nullptr);
    ~WBSetting() override;

    // 值访问
    void set(const QVariant& value);
    QVariant value() const { return m_value; }
    QVariant defaultValue() const { return m_defaultValue; }

    // 元数据
    QString settingKey() const { return m_key; }
    WBSettings* owner() const { return m_owner; }

    // 重置为默认值
    void reset();

signals:
    void changed(const QVariant& newValue);

private:
    WBSettings* m_owner = nullptr;
    QString     m_key;
    QVariant    m_value;
    QVariant    m_defaultValue;
};