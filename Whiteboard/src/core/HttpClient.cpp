#include "core/HttpClient.h"
#include "core/Logger.h"

#include <QMetaObject>

#include <thread>

// ============================================================
// 平台相关：Windows 走 WinHTTP（系统 Schannel，无需 OpenSSL）
// ============================================================
#ifdef Q_OS_WIN

#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <winhttp.h>

#  ifdef _MSC_VER
#    pragma comment(lib, "winhttp.lib")   // 链接系统 WinHTTP 库
#  endif

// 老版本 SDK 头文件里可能缺这两个常量，补上
#  ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#    define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#  endif
#  ifndef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
#    define WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3 0x00002000
#  endif
#  ifndef WINHTTP_OPTION_REDIRECT_POLICY
#    define WINHTTP_OPTION_REDIRECT_POLICY 88
#  endif
#  ifndef WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS
#    define WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS 0
#  endif

#endif // Q_OS_WIN

namespace wb
{

#ifdef Q_OS_WIN

namespace
{

// ── Win32 错误码 → 可读文本 ─────────────────────────────────
QString win32ErrText(DWORD code)
{
    QString sys;
    LPWSTR buf = nullptr;
    const DWORD len = ::FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
            FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPWSTR>(&buf), 0, nullptr);
    if (len && buf) {
        sys = QString::fromWCharArray(buf, static_cast<int>(len)).trimmed();
        ::LocalFree(buf);
    }
    if (sys.isEmpty())
        sys = QStringLiteral("系统错误码 %1").arg(code);
    return sys;
}

QString win32Err(DWORD code, const QString& stage)
{
    return QStringLiteral("%1失败：%2 (Win32=%3)").arg(stage, win32ErrText(code)).arg(code);
}

// ── 任务19：请求收尾守卫 ─────────────────────────────────────
//   WinHTTP 句柄（session/connect/request）由 HttpRequest 独占持有，
//   无论函数从哪个分支 return，都通过 closeAll() 统一关闭且只关一次。
struct ReqCloser
{
    HttpRequest::Ptr req;

    explicit ReqCloser(const HttpRequest::Ptr& r) : req(r) {}
    ~ReqCloser() { if (req) req->closeAll(); }

    ReqCloser(const ReqCloser&)            = delete;
    ReqCloser& operator=(const ReqCloser&) = delete;
};

// ── 启用 TLS 1.2（新系统再叠加 1.3）────────────────────────
//   未打补丁的老系统默认只开 TLS 1.0，直接握手必失败；
//   而部分老系统不认识 TLS1.3 标志位会使整个调用失败，
//   所以这里做一次降级重试。
void enableModernTls(HINTERNET hRequest)
{
    DWORD protos = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 |
                   WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
    if (!::WinHttpSetOption(hRequest, WINHTTP_OPTION_SECURE_PROTOCOLS,
                            &protos, sizeof(protos))) {
        protos = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
        ::WinHttpSetOption(hRequest, WINHTTP_OPTION_SECURE_PROTOCOLS,
                           &protos, sizeof(protos));
    }
}

// ── 同步执行一次 HTTPS POST（在后台线程里跑）───────────────
//   任务19：req 非空时，句柄登记进去，用户点「停止」可在另一线程
//           直接关句柄中断阻塞中的网络调用。
HttpResponse performWinHttpPost(const QString& url,
                                const QByteArray& payload,
                                const QHash<QString, QString>& headers,
                                const HttpRequest::Ptr& req)
{
    HttpResponse resp;
    ReqCloser closer(req);

    // 1) 解析 URL
    const std::wstring wurl = url.toStdWString();

    URL_COMPONENTS uc;
    ZeroMemory(&uc, sizeof(uc));
    uc.dwStructSize      = sizeof(uc);
    uc.dwSchemeLength    = static_cast<DWORD>(-1);
    uc.dwHostNameLength  = static_cast<DWORD>(-1);
    uc.dwUrlPathLength   = static_cast<DWORD>(-1);
    uc.dwExtraInfoLength = static_cast<DWORD>(-1);

    if (!::WinHttpCrackUrl(wurl.c_str(), static_cast<DWORD>(wurl.length()), 0, &uc)) {
        resp.error = win32Err(::GetLastError(), QStringLiteral("解析 URL "));
        return resp;
    }

    const std::wstring host(uc.lpszHostName, uc.dwHostNameLength);
    std::wstring path(uc.lpszUrlPath, uc.dwUrlPathLength);
    if (uc.dwExtraInfoLength > 0)
        path.append(uc.lpszExtraInfo, uc.dwExtraInfoLength);
    if (path.empty())
        path = L"/";

    const bool https = (uc.nScheme == INTERNET_SCHEME_HTTPS);
    const QString hostStr = QString::fromStdWString(host);

    // 2) 打开会话（优先自动代理：跟随系统 / IE 代理设置）
    HINTERNET hRawSession =
        ::WinHttpOpen(L"Whiteboard/1.0 (WinHTTP)",
                      WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                      WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hRawSession) {
        hRawSession = ::WinHttpOpen(L"Whiteboard/1.0 (WinHTTP)",
                                    WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    }
    if (!hRawSession) {
        resp.error = win32Err(::GetLastError(), QStringLiteral("初始化 WinHTTP 会话"));
        return resp;
    }
    // 任务19：句柄交给 HttpRequest 独占持有（cancel() 可随时中断）
    if (req && !req->attachSession(hRawSession)) {
        ::WinHttpCloseHandle(hRawSession);          // 启动前就已被取消
        resp.error = QStringLiteral("请求已取消");
        return resp;
    }
    HINTERNET hSession = hRawSession;

    // 解析 15s / 连接 15s / 发送 30s / 接收 90s（视觉大模型响应偏慢）
    ::WinHttpSetTimeouts(hSession, 15000, 15000, 30000, 90000);

    // 3) 建立连接
    HINTERNET hConn = ::WinHttpConnect(hSession, host.c_str(),
                                       static_cast<INTERNET_PORT>(uc.nPort), 0);
    if (!hConn) {
        resp.error = win32Err(::GetLastError(),
                              QStringLiteral("连接 %1:%2 ").arg(hostStr).arg(uc.nPort));
        return resp;
    }
    if (req && !req->attachConnect(hConn)) {
        ::WinHttpCloseHandle(hConn);
        resp.error = QStringLiteral("请求已取消");
        return resp;
    }

    // 4) 创建 POST 请求
    const DWORD flags = https ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = ::WinHttpOpenRequest(hConn, L"POST", path.c_str(),
                                              nullptr, WINHTTP_NO_REFERER,
                                              WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hRequest) {
        resp.error = win32Err(::GetLastError(), QStringLiteral("创建 HTTP 请求"));
        return resp;
    }
    if (req && !req->attachRequest(hRequest)) {
        ::WinHttpCloseHandle(hRequest);
        resp.error = QStringLiteral("请求已取消");
        return resp;
    }

    // 5) HTTPS：启用 TLS 1.2/1.3 + 允许跟随重定向
    if (https) {
        enableModernTls(hRequest);
        enableModernTls(hSession);   // 部分系统需在会话层设置才生效

        DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
        ::WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY,
                           &redirect, sizeof(redirect));
    }

    // 6) 追加请求头
    bool hasContentType = false;
    for (auto it = headers.constBegin(); it != headers.constEnd(); ++it) {
        if (it.key().compare(QStringLiteral("Content-Type"), Qt::CaseInsensitive) == 0)
            hasContentType = true;

        const QString line = it.key() + QStringLiteral(": ") + it.value();
        ::WinHttpAddRequestHeaders(hRequest,
                                   reinterpret_cast<LPCWSTR>(line.utf16()),
                                   static_cast<ULONG>(-1),
                                   WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
    }
    if (!hasContentType) {
        ::WinHttpAddRequestHeaders(hRequest,
                                   L"Content-Type: application/json; charset=utf-8",
                                   static_cast<ULONG>(-1),
                                   WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
    }

    // 7) 发送（先声明总长度，再分块写入，避免大 base64 包出错）
    if (!::WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                              WINHTTP_NO_REQUEST_DATA, 0,
                              static_cast<DWORD>(payload.size()), 0)) {
        resp.error = win32Err(::GetLastError(), QStringLiteral("发送请求到 %1 ").arg(hostStr));
        return resp;
    }
    if (!payload.isEmpty()) {
        DWORD written = 0;
        if (!::WinHttpWriteData(hRequest, payload.constData(),
                                static_cast<DWORD>(payload.size()), &written)) {
            resp.error = win32Err(::GetLastError(), QStringLiteral("写入请求体"));
            return resp;
        }
    }

    // 8) 接收响应头
    if (!::WinHttpReceiveResponse(hRequest, nullptr)) {
        resp.error = win32Err(::GetLastError(), QStringLiteral("接收响应"));
        return resp;
    }

    // 9) HTTP 状态码
    DWORD status = 0, slen = sizeof(status);
    ::WinHttpQueryHeaders(hRequest,
                          WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                          WINHTTP_HEADER_NAME_BY_INDEX,
                          &status, &slen, WINHTTP_NO_HEADER_INDEX);
    resp.statusCode = static_cast<int>(status);

    // 10) 读正文
    for (;;) {
        DWORD avail = 0;
        if (!::WinHttpQueryDataAvailable(hRequest, &avail))
            break;
        if (avail == 0)
            break;

        QByteArray chunk;
        chunk.resize(static_cast<int>(avail));

        DWORD read = 0;
        if (!::WinHttpReadData(hRequest, chunk.data(), avail, &read))
            break;

        chunk.resize(static_cast<int>(read));
        resp.body.append(chunk);

        if (read == 0)
            break;
    }

    return resp;
}

} // anonymous namespace

// ============================================================
// 对外接口
// ============================================================
HttpRequest::Ptr HttpClient::postJson(const QString& url,
                                      const QByteArray& payload,
                                      const QHash<QString, QString>& headers,
                                      QObject* context,
                                      Callback callback)
{
    LOG_INFO(QString("HttpClient：POST %1（后端 %2，请求体 %3 字节）")
             .arg(url, backendName()).arg(payload.size()));

    // 任务19：请求句柄 —— 界面「停止」按钮拿它去中断底层请求
    HttpRequest::Ptr req(new HttpRequest());

    // 后台线程执行：大图 base64 + 网络等待不会卡住 UI
    std::thread worker([url, payload, headers, context, callback, req]() {
        const HttpResponse resp = performWinHttpPost(url, payload, headers, req);

        // 任务19：被用户取消 → 不再回调，避免"迟到的响应"把界面状态改回去
        if (req->isCancelled()) {
            LOG_INFO("HttpClient：请求已被取消，丢弃本次响应");
            return;
        }

        // 编组回 context 所属线程（GUI）；context 已销毁则回调不会触发
        if (context) {
            QMetaObject::invokeMethod(context,
                [callback, resp]() {
                    if (callback) callback(resp);
                },
                Qt::QueuedConnection);
        }
    });
    worker.detach();

    return req;
}

bool HttpClient::isAvailable()
{
    HINTERNET h = ::WinHttpOpen(L"Whiteboard/1.0 (probe)",
                                WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!h)
        return false;
    ::WinHttpCloseHandle(h);
    return true;
}

QString HttpClient::backendName()
{
    return QStringLiteral("WinHTTP (Windows Schannel)");
}

HttpClient::HttpClient(QObject* parent) : QObject(parent) {}

#else  // ── 非 Windows：当前项目仅面向 Windows，给出明确提示 ──

HttpRequest::Ptr HttpClient::postJson(const QString& url,
                                      const QByteArray& payload,
                                      const QHash<QString, QString>& headers,
                                      QObject* context,
                                      Callback callback)
{
    Q_UNUSED(url)
    Q_UNUSED(payload)
    Q_UNUSED(headers)
    Q_UNUSED(context)

    HttpRequest::Ptr req(new HttpRequest());

    HttpResponse resp;
    resp.error = QStringLiteral("当前平台未实现原生 HTTPS 后端（HttpClient 仅支持 Windows/WinHTTP）");
    if (callback)
        callback(resp);

    return req;
}

bool HttpClient::isAvailable() { return false; }

QString HttpClient::backendName() { return QStringLiteral("未实现"); }

HttpClient::HttpClient(QObject* parent) : QObject(parent) {}

#endif // Q_OS_WIN

// ============================================================
// HttpRequest 实现（任务19：可取消请求）
// ============================================================
void HttpRequest::cancel()
{
    // 先立标志：工作线程随后发现后不会再回调
    m_cancelled.store(true);

#ifdef Q_OS_WIN
    // 关掉底层句柄 → 阻塞中的 WinHttpConnect / SendRequest /
    // ReceiveResponse / ReadData 会立刻返回失败，线程很快收尾
    std::lock_guard<std::mutex> lk(m_mutex);
    if (m_closed) return;
    m_closed = true;

    if (m_request) {
        ::WinHttpCloseHandle(reinterpret_cast<HINTERNET>(m_request));
        m_request = nullptr;
    }
    if (m_connect) {
        ::WinHttpCloseHandle(reinterpret_cast<HINTERNET>(m_connect));
        m_connect = nullptr;
    }
    if (m_session) {
        ::WinHttpCloseHandle(reinterpret_cast<HINTERNET>(m_session));
        m_session = nullptr;
    }
#endif
}

void HttpRequest::closeAll()
{
#ifdef Q_OS_WIN
    std::lock_guard<std::mutex> lk(m_mutex);
    if (m_closed) return;              // cancel() 已关过，不能重复关
    m_closed = true;

    if (m_request) {
        ::WinHttpCloseHandle(reinterpret_cast<HINTERNET>(m_request));
        m_request = nullptr;
    }
    if (m_connect) {
        ::WinHttpCloseHandle(reinterpret_cast<HINTERNET>(m_connect));
        m_connect = nullptr;
    }
    if (m_session) {
        ::WinHttpCloseHandle(reinterpret_cast<HINTERNET>(m_session));
        m_session = nullptr;
    }
#endif
}

bool HttpRequest::attachSession(void* hSession)
{
    std::lock_guard<std::mutex> lk(m_mutex);
    if (m_closed || m_cancelled.load()) return false;   // 已取消：调用方自行关闭句柄
    m_session = hSession;
    return true;
}

bool HttpRequest::attachConnect(void* hConnect)
{
    std::lock_guard<std::mutex> lk(m_mutex);
    if (m_closed || m_cancelled.load()) return false;
    m_connect = hConnect;
    return true;
}

bool HttpRequest::attachRequest(void* hRequest)
{
    std::lock_guard<std::mutex> lk(m_mutex);
    if (m_closed || m_cancelled.load()) return false;
    m_request = hRequest;
    return true;
}

} // namespace wb
