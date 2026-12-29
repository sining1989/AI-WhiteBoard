#include "WBSetting.h"
#include "WBSettings.h"

WBSetting::WBSetting(QObject* parent)
    : QObject(parent)
    , m_owner(nullptr)
{
}

WBSetting::WBSetting(WBSettings* owner, const QString& key, const QVariant& defaultValue,
                     QObject* parent)
    : QObject(parent)
    , m_owner(owner)
    , m_key(key)
    , m_defaultValue(defaultValue)
{
    // 首次创建时从 WBSettings 缓存中读取（已有持久化值则优先）
    if (m_owner) {
        m_value = m_owner->rawValue(key, defaultValue);
    } else {
        m_value = defaultValue;
    }
}

WBSetting::~WBSetting() = default;

void WBSetting::set(const QVariant& value)
{
    if (value == m_value) return;
    m_value = value;
    if (m_owner) {
        m_owner->writeRawValue(m_key, value);
    }
    emit changed(value);
}

void WBSetting::reset()
{
    set(m_defaultValue);
}