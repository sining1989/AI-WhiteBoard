#pragma once

#include <QObject>
#include <QString>
#include <QByteArray>
#include <QHash>
#include <functional>
#include <memory>
#include <atomic>
#include <mutex>

namespace wb
{

// ============================================================
// HttpResponse —— 纯值类型，可跨线程传递
// ============================================================
struct HttpResponse
{
    int        statusCode = 0;    // HTTP 状态码；0 表示请求未送达（网络层失败）
    QByteArray body;              // 响应正文（UTF-8 编码的原始字节）
    QString    error;             // 非空 = 网络层失败原因（连接失败/超时/TLS 握手失败）

    bool ok() const
    {
        return error.isEmpty() && statusCode >= 200 && statusCode < 300;
    }

    QString bodyText() const { return QString::fromUtf8(body); }
};

// ============================================================
// HttpRequest —— 可取消的请求句柄（任务19）
//
//   由 HttpClient::postJson() 返回。用户在界面上点「停止」时调用
//   cancel()，会立刻：
//     1) 关闭底层 WinHTTP 句柄 → 正在阻塞的网络调用立即失败返回；
//     2) 抑制回调 → 已取消的请求不会再回调 onAiHttpFinished()，
//        界面状态不会被"迟到的响应"改回去。
//   cancel() 与工作线程收尾都能多次安全调用（句柄只关一次）。
// ============================================================
class HttpRequest
{
public:
    using Ptr = std::shared_ptr<HttpRequest>;

    // 立即取消本次请求（异步、线程安全）
    void cancel();

    bool isCancelled() const { return m_cancelled.load(); }

    // ── 以下为内部实现细节 ──────────────────────────────────
    //   由 HttpClient 的工作线程 + RAII 收尾守卫调用；
    //   业务代码只需要 cancel()。（句柄用 void* 承载 HINTERNET，
    //   避免头文件依赖 <windows.h>/<winhttp.h>）
    bool attachSession(void* hSession);
    bool attachConnect(void* hConnect);
    bool attachRequest(void* hRequest);
    void closeAll();                      // 幂等：保证句柄只关一次

private:
    friend class HttpClient;
    HttpRequest() = default;
    HttpRequest(const HttpRequest&)            = delete;
    HttpRequest& operator=(const HttpRequest&) = delete;

    std::atomic<bool> m_cancelled{false};
    std::mutex        m_mutex;            // 保护下面三个句柄 + m_closed
    void*             m_connect = nullptr;
    void*             m_request = nullptr;
    void*             m_session = nullptr;
    bool              m_closed  = false;
};

// ============================================================
// HttpClient —— 不依赖 OpenSSL 的 HTTPS POST 客户端
//
// 背景：
//   Qt5 的 QSslSocket / QNetworkAccessManager 在 Windows 上必须加载
//   OpenSSL DLL（Qt 5.12 只认 libcrypto-1_1-x64.dll / libssl-1_1-x64.dll，
//   Qt 5.15 同样只认 1.1.1 系列）。Qt 官方安装包并不附带这些 DLL，
//   一旦缺失，所有 https 请求都会直接报 "TLS initialization failed"。
//
// 方案：
//   Windows 下改用系统自带的 WinHTTP —— 它走 Windows Schannel，
//   直接复用操作系统的证书体系，不需要任何第三方 DLL，
//   也不存在 OpenSSL 版本不匹配的问题。
//
// 用法（异步，不阻塞 UI）：
//     wb::HttpClient::postJson(url, payload, headers, this,
//         [this](const wb::HttpResponse& r) { handle(r); });
//   回调在 context 对象所属线程（通常是 GUI 线程）执行；
//   若 context 在请求返回前被销毁，回调不会被触发。
// ============================================================
class HttpClient : public QObject
{
    Q_OBJECT

public:
    using Callback = std::function<void(const HttpResponse&)>;

    // 异步 POST，Content-Type 默认 application/json; charset=utf-8
    //   返回值可直接忽略；需要"用户中途停止"时保存它并调用 cancel()
    static HttpRequest::Ptr postJson(const QString& url,
                                     const QByteArray& payload,
                                     const QHash<QString, QString>& headers,
                                     QObject* context,
                                     Callback callback);

    // 当前环境 HTTPS 后端是否可用
    static bool isAvailable();

    // 后端名称（写日志 / 界面诊断用），例如 "WinHTTP (Windows Schannel)"
    static QString backendName();

private:
    explicit HttpClient(QObject* parent = nullptr);
};

} // namespace wb
