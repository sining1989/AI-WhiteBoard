#include "VoiceAssistant.h"
#include <QDebug>
#include <QTimer>
#include <QThread>
#include <QCoreApplication>

// Windows SAPI 头文件（仅 Windows 平台）
#ifdef Q_OS_WIN
#  include <windows.h>
#  include <sapi.h>
#  include <sphelper.h>
#  pragma comment(lib, "ole32.lib")
#  pragma comment(lib, "oleaut32.lib")
#  pragma comment(lib, "sapi.lib")
#endif

// ============================================================
// 唤醒词列表（简体中文 + 拼音备用）
// ============================================================
static const wchar_t* WAKE_WORDS[] = {
    L"你好小白",
    L"小白",
    L"你好 小白",
    nullptr
};

// ============================================================
// 命令词列表（唤醒后识别）
// ============================================================
static const wchar_t* COMMAND_WORDS[] = {
    L"新建白板",
    L"清空白板",
    L"截图",
    L"开始录屏",
    L"停止录屏",
    L"撤销",
    L"重做",
    L"放大",
    L"缩小",
    L"全屏",
    L"退出全屏",
    L"打开文档",
    L"切换到白板",
    L"切换到网页",
    L"切换到课件",
    L"切换到文档",
    L"显示桌面",
    L"返回白板",
    L"休眠",
    L"退出",
    L"小白退出",      // 退出语音唤醒监听
    L"关闭语音",      // 同义词
    L"停止监听",      // 同义词
    nullptr
};

// ============================================================
// VoiceRecognitionWorker 实现
// ============================================================

VoiceRecognitionWorker::VoiceRecognitionWorker(QObject* parent)
    : QThread(parent)
{}

VoiceRecognitionWorker::~VoiceRecognitionWorker()
{
    stopRecognition();
    wait(4000);
}

void VoiceRecognitionWorker::stopRecognition()
{
    QMutexLocker locker(&m_mutex);
    m_running = false;
}

bool VoiceRecognitionWorker::initSAPI()
{
#ifdef Q_OS_WIN
    // ── COM 初始化：必须在子线程中用 STA（SAPI 要求 STA） ─────────────────
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr) && hr != S_FALSE) {
        if (hr == RPC_E_CHANGED_MODE) {
            // 线程已以不同模式初始化，尝试继续
            qDebug() << "[Voice] CoInitializeEx RPC_E_CHANGED_MODE, try continue";
        } else {
            emit recognitionError(QString("CoInitialize 失败: 0x%1").arg((uint)hr, 8, 16, QChar('0')));
            return false;
        }
    }

    // ── 第一优先：进程内识别器（不依赖系统语音服务） ──────────────────────
    ISpRecognizer* recognizer = nullptr;
    hr = CoCreateInstance(CLSID_SpInprocRecognizer,
                          nullptr, CLSCTX_INPROC_SERVER,
                          IID_ISpRecognizer, (void**)&recognizer);
    if (FAILED(hr)) {
        qDebug() << "[Voice] SpInprocRecognizer 失败，尝试 SpSharedRecognizer, hr="
                 << QString("0x%1").arg((uint)hr, 8, 16, QChar('0'));
        // ── 第二优先：共享识别器（系统语音服务） ──────────────────────────
        hr = CoCreateInstance(CLSID_SpSharedRecognizer,
                              nullptr, CLSCTX_LOCAL_SERVER,
                              IID_ISpRecognizer, (void**)&recognizer);
        if (FAILED(hr)) {
            emit recognitionError(
                QString("无法创建 SAPI 识别器 (0x%1)\n"
                        "请在 Windows 设置→时间和语言→语音 中安装中文语音识别引擎")
                    .arg((uint)hr, 8, 16, QChar('0')));
            CoUninitialize();
            return false;
        }
        qDebug() << "[Voice] 使用 SpSharedRecognizer";
    } else {
        qDebug() << "[Voice] 使用 SpInprocRecognizer";

        // 进程内识别器需要手动设置音频输入（默认麦克风）
        ISpObjectToken* audioToken = nullptr;
        hr = SpGetDefaultTokenFromCategoryId(SPCAT_AUDIOIN, &audioToken);
        if (SUCCEEDED(hr) && audioToken) {
            recognizer->SetInput(audioToken, TRUE);
            audioToken->Release();
            qDebug() << "[Voice] 音频输入设置成功";
        } else {
            qDebug() << "[Voice] 音频输入设置失败 hr=" << QString("0x%1").arg((uint)hr, 8, 16, QChar('0'));
        }
    }
    m_recognizer = recognizer;

    // ── 中文语言引擎设置 ────────────────────────────────────────────────────
    // 尝试设置中文识别引擎（可选，失败不影响主流程）
    {
        ISpObjectToken* langToken = nullptr;
        // 中文（简体）语言代码 2052 = 0x0804
        hr = SpFindBestToken(SPCAT_RECOGNIZERS,
                             L"Language=804",
                             nullptr, &langToken);
        if (SUCCEEDED(hr) && langToken) {
            recognizer->SetRecognizer(langToken);
            langToken->Release();
            qDebug() << "[Voice] 已设置中文识别引擎";
        } else {
            qDebug() << "[Voice] 未找到中文语音引擎（语言=0x804），将使用默认引擎";
        }
    }

    // ── 创建识别上下文 ──────────────────────────────────────────────────────
    ISpRecoContext* context = nullptr;
    hr = recognizer->CreateRecoContext(&context);
    if (FAILED(hr)) {
        recognizer->Release();
        m_recognizer = nullptr;
        emit recognitionError(QString("创建识别上下文失败: 0x%1").arg((uint)hr, 8, 16, QChar('0')));
        CoUninitialize();
        return false;
    }
    m_context = context;

    // ── 设置感兴趣事件 ──────────────────────────────────────────────────────
    hr = context->SetInterest(
        SPFEI(SPEI_RECOGNITION) | SPFEI(SPEI_FALSE_RECOGNITION),
        SPFEI(SPEI_RECOGNITION));
    if (FAILED(hr)) {
        qDebug() << "[Voice] SetInterest 失败 hr=" << QString("0x%1").arg((uint)hr, 8, 16, QChar('0'));
    }

    // ── 设置 Win32 事件通知 ──────────────────────────────────────────────────
    hr = context->SetNotifyWin32Event();
    if (FAILED(hr)) {
        qDebug() << "[Voice] SetNotifyWin32Event 失败 hr=" << QString("0x%1").arg((uint)hr, 8, 16, QChar('0'));
    }

    HANDLE hEvent = context->GetNotifyEventHandle();
    qDebug() << "[Voice] 通知事件句柄:" << (void*)hEvent;

    // ── 创建语法 ────────────────────────────────────────────────────────────
    ISpRecoGrammar* grammar = nullptr;
    hr = context->CreateGrammar(1, &grammar);
    if (FAILED(hr)) {
        context->Release();
        recognizer->Release();
        m_context = nullptr;
        m_recognizer = nullptr;
        emit recognitionError(QString("创建语法失败: 0x%1").arg((uint)hr, 8, 16, QChar('0')));
        CoUninitialize();
        return false;
    }
    m_grammar = grammar;

    // ── 添加词条：唤醒词 + 命令词 ────────────────────────────────────────────
    SPSTATEHANDLE hState;
    hr = grammar->GetRule(L"WhiteBoardCmds", 0,
                          SPRAF_TopLevel | SPRAF_Active, TRUE, &hState);
    if (FAILED(hr)) {
        qDebug() << "[Voice] GetRule 失败 hr=" << QString("0x%1").arg((uint)hr, 8, 16, QChar('0'));
        grammar->Release(); context->Release(); recognizer->Release();
        m_grammar = m_context = m_recognizer = nullptr;
        CoUninitialize(); return false;
    }

    for (int i = 0; WAKE_WORDS[i]; ++i)
        grammar->AddWordTransition(hState, nullptr, WAKE_WORDS[i], L" ", SPWT_LEXICAL, 1.0f, nullptr);
    for (int i = 0; COMMAND_WORDS[i]; ++i)
        grammar->AddWordTransition(hState, nullptr, COMMAND_WORDS[i], L" ", SPWT_LEXICAL, 1.0f, nullptr);

    // ── 提交并激活语法 ──────────────────────────────────────────────────────
    hr = grammar->Commit(0);
    if (FAILED(hr))
        qDebug() << "[Voice] Commit 失败 hr=" << QString("0x%1").arg((uint)hr, 8, 16, QChar('0'));

    hr = grammar->SetRuleState(nullptr, nullptr, SPRS_ACTIVE);
    if (FAILED(hr))
        qDebug() << "[Voice] SetRuleState 失败 hr=" << QString("0x%1").arg((uint)hr, 8, 16, QChar('0'));

    hr = recognizer->SetRecoState(SPRST_ACTIVE);
    if (FAILED(hr))
        qDebug() << "[Voice] SetRecoState 失败 hr=" << QString("0x%1").arg((uint)hr, 8, 16, QChar('0'));

    m_initialized = true;
    qDebug() << "[Voice] SAPI 初始化成功，开始监听...";
    emit statusChanged(QString::fromUtf8("语音助手已就绪，请说[你好，小白]唤醒"));
    return true;
#else
    emit recognitionError("语音识别仅支持 Windows 平台");
    return false;
#endif
}

void VoiceRecognitionWorker::uninitSAPI()
{
#ifdef Q_OS_WIN
    if (m_grammar)    { ((ISpRecoGrammar*)m_grammar)->Release();   m_grammar    = nullptr; }
    if (m_context)    { ((ISpRecoContext*)m_context)->Release();    m_context    = nullptr; }
    if (m_recognizer) { ((ISpRecognizer*)m_recognizer)->Release();  m_recognizer = nullptr; }
    CoUninitialize();
    m_initialized = false;
    qDebug() << "[Voice] SAPI 已释放";
#endif
}

void VoiceRecognitionWorker::run()
{
    qDebug() << "[Voice] VoiceRecognitionWorker::run() 启动，线程ID:" << QThread::currentThreadId();
    m_running = true;

    if (!initSAPI()) {
        qDebug() << "[Voice] initSAPI 失败，线程退出";
        return;
    }

#ifdef Q_OS_WIN
    ISpRecoContext* context = (ISpRecoContext*)m_context;
    HANDLE hEvent = context->GetNotifyEventHandle();

    // 如果句柄为 NULL，降级为定时轮询（100ms）
    bool useEvent = (hEvent != nullptr && hEvent != INVALID_HANDLE_VALUE);
    qDebug() << "[Voice] 事件等待模式:" << (useEvent ? "Win32Event" : "轮询");

    int pollCount = 0;
    while (true) {
        {
            QMutexLocker locker(&m_mutex);
            if (!m_running) break;
        }

        bool shouldProcess = false;
        if (useEvent) {
            DWORD waitResult = ::WaitForSingleObject(hEvent, 300);
            shouldProcess = (waitResult == WAIT_OBJECT_0);
        } else {
            // 轮询模式：每 100ms 检查一次
            ::Sleep(100);
            shouldProcess = true;
            ++pollCount;
            if (pollCount % 50 == 0) {
                qDebug() << "[Voice] 轮询中... count=" << pollCount;
            }
        }

        if (shouldProcess) {
            processSAPIEvents();
        }

        QMutexLocker locker(&m_mutex);
        if (!m_running) break;
    }
#endif

    uninitSAPI();
    qDebug() << "[Voice] VoiceRecognitionWorker::run() 退出";
}

void VoiceRecognitionWorker::processSAPIEvents()
{
#ifdef Q_OS_WIN
    if (!m_context) return;
    ISpRecoContext* context = (ISpRecoContext*)m_context;

    CSpEvent event;
    while (event.GetFrom(context) == S_OK) {
        if (event.eEventId == SPEI_RECOGNITION) {
            ISpRecoResult* result = event.RecoResult();
            if (!result) continue;

            LPWSTR pwszText = nullptr;
            HRESULT hr = result->GetText(SP_GETWHOLEPHRASE, SP_GETWHOLEPHRASE,
                                          TRUE, &pwszText, nullptr);
            if (SUCCEEDED(hr) && pwszText) {
                QString text = QString::fromWCharArray(pwszText);
                CoTaskMemFree(pwszText);
                qDebug() << "[Voice] 识别到:" << text;

                // 判断是否唤醒词
                bool isWakeWord = false;
                for (int i = 0; WAKE_WORDS[i]; ++i) {
                    if (text.contains(QString::fromWCharArray(WAKE_WORDS[i]))) {
                        isWakeWord = true;
                        break;
                    }
                }

                if (isWakeWord) {
                    m_awake = true;
                    qDebug() << "[Voice] 唤醒词触发:" << text;
                    emit wakeWordDetected();
                } else if (m_awake) {
                    qDebug() << "[Voice] 指令识别:" << text;
                    emit commandRecognized(text);
                    // "小白退出/关闭语音/停止监听" 指令不重置唤醒状态，
                    // 由 VoiceAssistant::onCommandRecognized 处理停止逻辑
                    bool isExitCmd = text.contains(QString::fromUtf8("小白退出"))
                                  || text.contains(QString::fromUtf8("关闭语音"))
                                  || text.contains(QString::fromUtf8("停止监听"));
                    if (!isExitCmd && text != "继续" && text != "下一步") {
                        m_awake = false;
                    }
                } else {
                    // 未唤醒时识别到内容（调试用）
                    qDebug() << "[Voice] 未唤醒状态识别到（忽略）:" << text;
                }
            }
        }
    }
#endif
}

// ============================================================
// VoiceAssistant 实现
// ============================================================

VoiceAssistant::VoiceAssistant(QObject* parent)
    : QObject(parent)
{
    m_sleepTimer = new QTimer(this);
    m_sleepTimer->setSingleShot(true);
    m_sleepTimer->setInterval(12000);  // 唤醒后12秒无命令返回待命
    connect(m_sleepTimer, &QTimer::timeout, this, &VoiceAssistant::onSleepTimeout);
}

VoiceAssistant::~VoiceAssistant()
{
    stop();
}

bool VoiceAssistant::isAvailable() const
{
    return m_available;
}

void VoiceAssistant::start()
{
    if (m_listening) return;

    qDebug() << "[Voice] VoiceAssistant::start() 启动工作线程";

    // !! 关键：parent 必须为 nullptr，否则 QThread 归属于主线程
    //    导致线程对象无法正常 moveToThread
    m_worker = new VoiceRecognitionWorker(nullptr);
    connect(m_worker, &VoiceRecognitionWorker::wakeWordDetected,
            this, &VoiceAssistant::onWakeWordDetected, Qt::QueuedConnection);
    connect(m_worker, &VoiceRecognitionWorker::commandRecognized,
            this, &VoiceAssistant::onCommandRecognized, Qt::QueuedConnection);
    connect(m_worker, &VoiceRecognitionWorker::recognitionError,
            this, &VoiceAssistant::onRecognitionError, Qt::QueuedConnection);
    connect(m_worker, &VoiceRecognitionWorker::statusChanged,
            this, &VoiceAssistant::onStatusChanged, Qt::QueuedConnection);
    connect(m_worker, &QThread::finished, this, [this]() {
        qDebug() << "[Voice] 工作线程已结束，initialized=" << (m_worker ? m_worker->isInitialized() : false);
        m_available = m_worker && m_worker->isInitialized();
        emit availabilityChanged(m_available);
    }, Qt::QueuedConnection);

    m_worker->start(QThread::NormalPriority);
    m_listening = true;
    emit statusChanged(QString::fromUtf8("语音助手启动中..."));
    qDebug() << "[Voice] 工作线程 start() 已调用，线程running=" << m_worker->isRunning();
}

void VoiceAssistant::stop()
{
    if (!m_listening) return;
    m_listening = false;
    m_awake = false;
    m_sleepTimer->stop();

    if (m_worker) {
        m_worker->stopRecognition();
        if (!m_worker->wait(4000)) {
            qDebug() << "[Voice] 强制终止工作线程";
            m_worker->terminate();
            m_worker->wait(1000);
        }
        delete m_worker;
        m_worker = nullptr;
    }
    emit statusChanged(QString::fromUtf8("语音助手已停止"));
}

void VoiceAssistant::speak(const QString& text)
{
#ifdef Q_OS_WIN
    // 异步 TTS（在独立 COM 上下文中）
    ISpVoice* pVoice = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL,
                                   IID_ISpVoice, (void**)&pVoice);
    if (SUCCEEDED(hr) && pVoice) {
        pVoice->Speak(text.toStdWString().c_str(), SPF_ASYNC, nullptr);
        pVoice->Release();
    }
#else
    Q_UNUSED(text)
#endif
}

void VoiceAssistant::onWakeWordDetected()
{
    m_awake = true;
    resetSleepTimer();
    emit wakeWordDetected();
    emit statusChanged(QString::fromUtf8("小白已就绪，请说出指令..."));
    speak(QString::fromUtf8("我在，请说"));
}

void VoiceAssistant::onCommandRecognized(const QString& cmd)
{
    if (!m_awake) return;
    resetSleepTimer();

    QString parsedCmd = parseCommand(cmd);
    if (!parsedCmd.isEmpty()) {
        emit commandRecognized(parsedCmd);
        emit statusChanged(QString::fromUtf8("执行命令：") + cmd);
    }

    // ── 特殊命令：退出语音监听 ──────────────────────────────────────
    if (parsedCmd == "stop_voice") {
        m_awake = false;
        speak(QString::fromUtf8("好的，语音监听已关闭"));
        emit statusChanged(QString::fromUtf8("语音唤醒已关闭，如需再次唤醒请重新启动"));
        emit voiceStopRequested();
        // 延迟 1.5 秒后真正停止（等 TTS 播完）
        QTimer::singleShot(1500, this, [this]() { stop(); });
        return;
    }

    m_awake = false;
}

void VoiceAssistant::onRecognitionError(const QString& error)
{
    qDebug() << "[Voice] 识别错误:" << error;
    m_available = false;
    emit statusChanged(QString::fromUtf8("错误：") + error);
    emit availabilityChanged(false);
}

void VoiceAssistant::onStatusChanged(const QString& status)
{
    if (status.contains(QString::fromUtf8("就绪"))) {
        m_available = true;
        emit availabilityChanged(true);
    }
    emit statusChanged(status);
}

void VoiceAssistant::onSleepTimeout()
{
    if (m_awake) {
        m_awake = false;
        emit statusChanged(QString::fromUtf8("已返回待命，请说[你好，小白]重新唤醒"));
    }
}

void VoiceAssistant::resetSleepTimer()
{
    m_sleepTimer->stop();
    m_sleepTimer->start();
}

QString VoiceAssistant::parseCommand(const QString& rawText)
{
    struct CmdMap { QString keyword; QString id; };
    static const CmdMap maps[] = {
        {QString::fromUtf8("新建白板"),    "new_board"},
        {QString::fromUtf8("清空白板"),    "clear_board"},
        {QString::fromUtf8("截图"),        "screenshot"},
        {QString::fromUtf8("开始录屏"),    "start_record"},
        {QString::fromUtf8("停止录屏"),    "stop_record"},
        {QString::fromUtf8("撤销"),        "undo"},
        {QString::fromUtf8("重做"),        "redo"},
        {QString::fromUtf8("放大"),        "zoom_in"},
        {QString::fromUtf8("缩小"),        "zoom_out"},
        {QString::fromUtf8("全屏"),        "fullscreen"},
        {QString::fromUtf8("退出全屏"),    "exit_fullscreen"},
        {QString::fromUtf8("打开文档"),    "open_doc"},
        {QString::fromUtf8("切换到白板"),  "switch_whiteboard"},
        {QString::fromUtf8("切换到网页"),  "switch_webpage"},
        {QString::fromUtf8("切换到课件"),  "switch_courseware"},
        {QString::fromUtf8("切换到文档"),  "switch_document"},
        {QString::fromUtf8("显示桌面"),    "show_desktop"},
        {QString::fromUtf8("返回白板"),    "switch_whiteboard"},
        {QString::fromUtf8("休眠"),        "sleep"},
        {QString::fromUtf8("小白退出"),    "stop_voice"},  // 退出语音唤醒（优先于"退出"）
        {QString::fromUtf8("关闭语音"),    "stop_voice"},
        {QString::fromUtf8("停止监听"),    "stop_voice"},
        {QString::fromUtf8("退出"),        "stop_voice"},
        {"", ""}
    };

    for (int i = 0; !maps[i].keyword.isEmpty(); ++i) {
        if (rawText.contains(maps[i].keyword)) {
            return maps[i].id;
        }
    }
    return rawText;
}
