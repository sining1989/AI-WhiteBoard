#include "WBSettings.h"
#include "WBSetting.h"
#include <QCoreApplication>
#include <QDir>
#include <QStandardPaths>
#include <QFileInfo>
#include <QDebug>

// ============================================================
// WBSettings 单例实现
// ============================================================
WBSettings& WBSettings::instance()
{
    static WBSettings inst;
    return inst;
}

void WBSettings::destroy()
{
    // 仅供测试/单元测试使用，正常流程无需调用
    static_cast<void>(instance());
}

WBSettings::WBSettings(QObject* parent)
    : QObject(parent)
{
}

WBSettings::~WBSettings()
{
    sync();
    qDeleteAll(m_items);
    m_items.clear();
    delete m_qsettings;
    m_qsettings = nullptr;
}

void WBSettings::init()
{
    if (m_qsettings) return;  // 幂等

    // QSettings 使用 INI 格式，写入到程序目录下的 config/whiteboard.ini
    QString iniPath = settingsFilePath();
    QDir().mkpath(QFileInfo(iniPath).absolutePath());

    m_qsettings = new QSettings(iniPath, QSettings::IniFormat);
    m_qsettings->setIniCodec("UTF-8");

    // ── 写一组默认值 + sync，保证运行目录下立刻有 config/whiteboard.ini 文件 ──
    // 否则 QSettings 会等到第一次 setValue+sync 才会落盘，
    // 第一次启动的用户永远看不到 ini 文件在哪。
    if (!m_qsettings->contains("General/language")) {
        m_qsettings->setValue("General/language", "zh");
    }
    if (!m_qsettings->contains("General/theme")) {
        m_qsettings->setValue("General/theme", "light");
    }
    if (!m_qsettings->contains("Window/width")) {
        m_qsettings->setValue("Window/width",  1280);
        m_qsettings->setValue("Window/height", 800);
    }
    if (!m_qsettings->contains("Paths/lastOpenPath")) {
        m_qsettings->setValue("Paths/lastOpenPath",
            QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    }
    // AI 段（即使 apiKey 为空也要写出来，方便用户知道在哪里填）
    if (!m_qsettings->contains("AI/endpoint")) {
        m_qsettings->setValue("AI/endpoint",
            "https://ark.cn-beijing.volces.com/api/v3/chat/completions");
    }
    // 任务18：新增 baseUrl —— 只写到 /api/v3 即可，程序会自动补 /chat/completions
    if (!m_qsettings->contains("AI/baseUrl")) {
        m_qsettings->setValue("AI/baseUrl",
            "https://ark.cn-beijing.volces.com/api/v3");
    }
    if (!m_qsettings->contains("AI/modelName")) {
        // 任务16 Round2：留空，让用户必须主动填写。
        //   - 若想用真实模型：填方舟控制台"在线推理 → 模型列表"里复制的 ID（-YYMMDD 格式）
        //   - 若想用自定义接入点：填 ep-xxxxxxxx-xxxxx 形式（最稳）
        //   - 直接填 doubao-1-5-vision-pro（无版本号）等通用字符串 100% 404
        //   填完保存 ini 后重启程序即生效。
        m_qsettings->setValue("AI/modelName", "");
    }
    if (!m_qsettings->contains("AI/apiKey")) {
        // 留空字符串作为占位；用户在 config/whiteboard.ini 修改即可生效
        m_qsettings->setValue("AI/apiKey", "");
    }
    // 任务18：多模型 / 系统提示词 / 思考开关
    if (!m_qsettings->contains("AI/visionModel")) {
        // 圈选图像 → 识别公式用的多模态模型（实测可用：doubao-seed-evolving-latest-version）
        m_qsettings->setValue("AI/visionModel", "");
    }
    if (!m_qsettings->contains("AI/chatModel")) {
        // 纯文本问答用的模型（实测可用：doubao-seed-2-1-turbo-260628）
        m_qsettings->setValue("AI/chatModel", "");
    }
    if (!m_qsettings->contains("AI/systemPrompt")) {
        m_qsettings->setValue("AI/systemPrompt",
            "你是AI助手，集成在白板软件中。请简洁友好地回答用户的问题，"
            "必要时可以使用Markdown格式。");
    }
    if (!m_qsettings->contains("AI/enableThinking")) {
        m_qsettings->setValue("AI/enableThinking", true);
    }

    // 立刻落盘 → 启动后 config/whiteboard.ini 一定存在
    m_qsettings->sync();
}

void WBSettings::ensureDirectories() const
{
    const QStringList dirs = {
        userDataDirectory(),
        logsDirectory(),
        dumpsDirectory(),
        cacheDirectory(),
        tempDirectory(),
        coursewareDirectory(),
        resourcesDirectory(),
    };
    for (const QString& d : dirs) {
        QDir().mkpath(d);
    }
}

void WBSettings::sync()
{
    if (m_qsettings) m_qsettings->sync();
}

// ──── 路径接口（静态，便捷调用）────────────────────────
QString WBSettings::applicationDirectory()
{
    return QCoreApplication::applicationDirPath();
}

QString WBSettings::userDataDirectory()
{
    // 优先使用程序目录下的 data/（便携式部署），fallback 到 AppDataLocation
    QString appDir = applicationDirectory();
    QString portable = appDir + "/data";
    QDir portableDir(portable);
    if (portableDir.exists() || QFileInfo(appDir).isWritable()) {
        return portable;
    }
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

QString WBSettings::logsDirectory()
{
    return applicationDirectory() + "/logs";
}

QString WBSettings::dumpsDirectory()
{
    return logsDirectory() + "/dumps";
}

QString WBSettings::cacheDirectory()
{
    return applicationDirectory() + "/cache";
}

QString WBSettings::tempDirectory()
{
    return applicationDirectory() + "/temp";
}

QString WBSettings::coursewareDirectory()
{
    return applicationDirectory() + "/courseware";
}

QString WBSettings::resourcesDirectory()
{
    return applicationDirectory() + "/resources";
}

QString WBSettings::settingsFilePath()
{
    return applicationDirectory() + "/config/whiteboard.ini";
}

// ──── KV 接口 ─────────────────────────────────────────
QVariant WBSettings::get(const QString& key, const QVariant& defaultValue) const
{
    if (!m_qsettings) return defaultValue;
    return m_qsettings->value(key, defaultValue);
}

void WBSettings::set(const QString& key, const QVariant& value)
{
    if (!m_qsettings) return;
    m_qsettings->setValue(key, value);
}

QVariant WBSettings::rawValue(const QString& key, const QVariant& defaultValue) const
{
    return get(key, defaultValue);
}

void WBSettings::writeRawValue(const QString& key, const QVariant& value)
{
    set(key, value);
}

// ──── 快捷偏好接口 ───────────────────────────────────
QString WBSettings::language() const
{
    return get("General/language", "zh").toString();
}

void WBSettings::setLanguage(const QString& lang)
{
    set("General/language", lang);
}

QString WBSettings::theme() const
{
    return get("General/theme", "light").toString();
}

void WBSettings::setTheme(const QString& theme)
{
    set("General/theme", theme);
}

QString WBSettings::lastOpenPath() const
{
    return get("Paths/lastOpenPath", QStandardPaths::writableLocation(
                  QStandardPaths::DocumentsLocation)).toString();
}

void WBSettings::setLastOpenPath(const QString& path)
{
    set("Paths/lastOpenPath", path);
}

QRect WBSettings::windowGeometry() const
{
    int x = get("Window/x", -1).toInt();
    int y = get("Window/y", -1).toInt();
    int w = get("Window/width", 1280).toInt();
    int h = get("Window/height", 800).toInt();
    if (x < 0 || y < 0) return QRect(100, 100, w, h);
    return QRect(x, y, w, h);
}

void WBSettings::setWindowGeometry(const QRect& rect)
{
    set("Window/x", rect.x());
    set("Window/y", rect.y());
    set("Window/width", rect.width());
    set("Window/height", rect.height());
}

QByteArray WBSettings::windowState() const
{
    return get("Window/state").toByteArray();
}

void WBSettings::setWindowState(const QByteArray& state)
{
    set("Window/state", state);
}

QString WBSettings::aiApiKey() const
{
    return get("AI/apiKey", "").toString();
}

void WBSettings::setAiApiKey(const QString& key)
{
    set("AI/apiKey", key);
}

QString WBSettings::aiModelEndpoint() const
{
    // 任务18：统一走规范化逻辑，兼容三种写法：
    //   ① AI/baseUrl = https://ark.cn-beijing.volces.com/api/v3
    //   ② AI/endpoint = .../api/v3            （缺 /chat/completions 也能自动补）
    //   ③ AI/endpoint = .../api/v3/chat/completions（完整，原样使用）
    return aiChatEndpoint();
}

void WBSettings::setAiModelEndpoint(const QString& url)
{
    set("AI/endpoint", url);
}

QString WBSettings::normalizeChatEndpoint(const QString& urlOrBase)
{
    QString u = urlOrBase.trimmed();
    if (u.isEmpty()) {
        u = QStringLiteral("https://ark.cn-beijing.volces.com/api/v3");
    }
    while (u.endsWith('/')) u.chop(1);          // 去掉末尾斜杠

    if (u.endsWith("/chat/completions", Qt::CaseInsensitive)) {
        return u;                                // 已经是完整端点
    }
    if (u.contains("/api/v", Qt::CaseInsensitive)) {
        return u + "/chat/completions";           // 只写到 /api/v3
    }
    return u + "/api/v3/chat/completions";        // 只写到域名
}

QString WBSettings::aiBaseUrl() const
{
    return get("AI/baseUrl", "https://ark.cn-beijing.volces.com/api/v3")
           .toString().trimmed();
}

void WBSettings::setAiBaseUrl(const QString& url)
{
    set("AI/baseUrl", url);
}

QString WBSettings::aiChatEndpoint() const
{
    // baseUrl 优先；baseUrl 为空时回落到旧的 endpoint 键
    const QString base = get("AI/baseUrl", "").toString().trimmed();
    if (!base.isEmpty()) {
        return normalizeChatEndpoint(base);
    }
    return normalizeChatEndpoint(get("AI/endpoint", "").toString());
}

QString WBSettings::aiVisionModel() const
{
    return get("AI/visionModel", "").toString().trimmed();
}

void WBSettings::setAiVisionModel(const QString& name)
{
    set("AI/visionModel", name);
}

QString WBSettings::aiChatModel() const
{
    return get("AI/chatModel", "").toString().trimmed();
}

void WBSettings::setAiChatModel(const QString& name)
{
    set("AI/chatModel", name);
}

QString WBSettings::aiSystemPrompt() const
{
    return get("AI/systemPrompt",
               "你是AI助手，集成在白板软件中。请简洁友好地回答用户的问题，"
               "必要时可以使用Markdown格式。").toString();
}

void WBSettings::setAiSystemPrompt(const QString& prompt)
{
    set("AI/systemPrompt", prompt);
}

bool WBSettings::aiEnableThinking() const
{
    return get("AI/enableThinking", true).toBool();
}

void WBSettings::setAiEnableThinking(bool on)
{
    set("AI/enableThinking", on);
}

QString WBSettings::aiModelName() const
{
    // 任务18：三级回落，保证老代码（只认 modelName）依然能拿到模型
    //   ① AI/modelName（老键，显式配置优先）
    //   ② AI/visionModel（新键，圈选解析主力）
    //   ③ AI/chatModel
    // 全空 → 返回空串，调用方走"未配置"路径
    const QString legacy = get("AI/modelName", "").toString().trimmed();
    if (!legacy.isEmpty()) return legacy;

    const QString vm = aiVisionModel();
    if (!vm.isEmpty()) return vm;

    return aiChatModel();
}

void WBSettings::setAiModelName(const QString& name)
{
    set("AI/modelName", name);
}

// ──── 注册 WBSetting ─────────────────────────────────
WBSetting* WBSettings::registerSetting(const QString& key, const QVariant& defaultValue)
{
    if (m_items.contains(key)) {
        return m_items.value(key);
    }
    auto* item = new WBSetting(this, key, defaultValue, this);
    m_items.insert(key, item);
    return item;
}