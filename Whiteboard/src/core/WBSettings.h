#pragma once
#include <QObject>
#include <QSettings>
#include <QHash>
#include <QString>
#include <QVariant>
#include <QRect>
#include <QByteArray>

class WBSetting;

// ============================================================
// WBSettings - 白板程序的配置/设置/路径统一管理（单例）
// 负责：
//   1) 程序关键目录（用户数据、日志、缓存、课件、临时、Dump 等）
//   2) 用户偏好（语言、主题、笔颜色、上次打开路径、窗口几何…）
//   3) 类型安全的 WBSetting 注册项 + 持久化（QSettings，INI 格式）
// ============================================================
class WBSettings : public QObject
{
    Q_OBJECT
public:
    static WBSettings& instance();
    static void destroy();

    // 初始化（main.cpp 中调用）
    void init();
    // 创建关键目录（首次启动时调用一次）
    void ensureDirectories() const;
    // 立即刷盘
    void sync();

    // ──── 路径接口（静态，便捷调用）────────────────────────
    static QString applicationDirectory();        // exe 所在目录
    static QString userDataDirectory();          // 用户数据目录
    static QString logsDirectory();              // 日志目录
    static QString dumpsDirectory();        // 崩溃 dump 目录
    static QString cacheDirectory();             // 缓存目录
    static QString tempDirectory();              // 临时目录
    static QString coursewareDirectory();        // 课件目录
    static QString resourcesDirectory();         // 资源目录
    static QString settingsFilePath();           // 配置文件路径

    // ──── 通用 KV 接口（WBSetting 与裸 KV 共存）──────────────
    QVariant get(const QString& key, const QVariant& defaultValue = QVariant()) const;
    void     set(const QString& key, const QVariant& value);

    // 内部：WBSetting 调用的低阶 API
    QVariant rawValue(const QString& key, const QVariant& defaultValue) const;
    void     writeRawValue(const QString& key, const QVariant& value);

    // ──── 常用偏好快捷接口 ─────────────────────────────────
    QString  language() const;
    void     setLanguage(const QString& lang);

    QString  theme() const;          // light / dark
    void     setTheme(const QString& theme);

    QString  lastOpenPath() const;
    void     setLastOpenPath(const QString& path);

    QRect    windowGeometry() const;
    void     setWindowGeometry(const QRect& rect);

    QByteArray windowState() const;
    void     setWindowState(const QByteArray& state);

    // AI / 演示模式相关
    QString  aiApiKey() const;
    void     setAiApiKey(const QString& key);

    QString  aiModelEndpoint() const;   // 豆包 API endpoint（完整，含 /chat/completions）
    void     setAiModelEndpoint(const QString& url);

    QString  aiModelName() const;
    void     setAiModelName(const QString& name);

    // ──── 任务18：豆包多配置（对齐外部 JSON 配置项）────────────
    //   DoubaoApiKey      → AI/apiKey          （已有）
    //   DoubaoBaseUrl     → AI/baseUrl         （新增，形如 https://ark.cn-beijing.volces.com/api/v3）
    //   DoubaoVisionModel → AI/visionModel     （圈选图像 → 公式识别）
    //   DoubaoChatModel   → AI/chatModel       （纯文本问答）
    //   DoubaoSystemPrompt→ AI/systemPrompt    （system 角色提示词）
    //   EnableThinking    → AI/enableThinking  （是否开启深度思考）
    QString  aiBaseUrl() const;                 // 只填到 /api/v3 即可
    void     setAiBaseUrl(const QString& url);

    QString  aiChatEndpoint() const;            // 由 baseUrl/endpoint 规范化出的完整端点（永不为空）

    QString  aiVisionModel() const;
    void     setAiVisionModel(const QString& name);

    QString  aiChatModel() const;
    void     setAiChatModel(const QString& name);

    QString  aiSystemPrompt() const;
    void     setAiSystemPrompt(const QString& prompt);

    bool     aiEnableThinking() const;
    void     setAiEnableThinking(bool on);

    // 把「base url」或「完整 endpoint」统一规范成 .../chat/completions
    static QString normalizeChatEndpoint(const QString& urlOrBase);

    // ──── 注册自定义 WBSetting 项 ──────────────────────────
    // 注意：必须在 WBSettings::init() 之后调用；返回的指针由 WBSettings 拥有
    WBSetting* registerSetting(const QString& key, const QVariant& defaultValue);

private:
    explicit WBSettings(QObject* parent = nullptr);
    ~WBSettings() override;

    WBSettings(const WBSettings&) = delete;
    WBSettings& operator=(const WBSettings&) = delete;

    QSettings* m_qsettings = nullptr;     // QSettings 主配置
    QHash<QString, WBSetting*> m_items;   // 已注册的配置项
};