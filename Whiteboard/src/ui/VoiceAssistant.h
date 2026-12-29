#pragma once
#include <QObject>
#include <QThread>
#include <QTimer>
#include <QMutex>
#include <QString>
#include <QStringList>

// ============================================================
// VoiceAssistant - 语音交互与语音唤醒模块
// 基于 Windows SAPI（ISpRecognizer） 实现
// 唤醒词："你好，小白" 或 "小白"
// 唤醒后进入命令识别模式，支持常用指令
// ============================================================

// 语音识别工作线程（前台运行避免 UI 阻塞）
class VoiceRecognitionWorker : public QThread
{
    Q_OBJECT
public:
    explicit VoiceRecognitionWorker(QObject* parent = nullptr);
    ~VoiceRecognitionWorker();

    void stopRecognition();
    bool isInitialized() const { return m_initialized; }

signals:
    void wakeWordDetected();                        // 检测到唤醒词
    void commandRecognized(const QString& command); // 命令被识别
    void recognitionError(const QString& error);    // 初始化/识别错误
    void statusChanged(const QString& status);      // 状态变化

protected:
    void run() override;

private:
    bool initSAPI();
    void processSAPIEvents();
    void uninitSAPI();

    bool            m_running     = false;
    bool            m_initialized = false;
    bool            m_awake       = false;   // 是否处于唤醒状态（命令模式）
    QMutex          m_mutex;

    // SAPI COM 指针（void* 避免头文件依赖）
    void*           m_recognizer  = nullptr; // ISpRecognizer*
    void*           m_context     = nullptr; // ISpRecoContext*
    void*           m_grammar     = nullptr; // ISpRecoGrammar*
    void*           m_audioIn     = nullptr; // ISpAudio*
};


// ============================================================
// VoiceAssistant - 主控制器（在主线程运行）
// ============================================================
class VoiceAssistant : public QObject
{
    Q_OBJECT
public:
    explicit VoiceAssistant(QObject* parent = nullptr);
    ~VoiceAssistant();

    bool isAvailable() const;
    bool isListening() const { return m_listening; }
    bool isAwake() const { return m_awake; }

    void start();
    void stop();

    // 合成语音播报（TTS）
    void speak(const QString& text);

signals:
    // 唤醒事件
    void wakeWordDetected();
    // 命令识别结果
    void commandRecognized(const QString& cmd);
    // 状态变化
    void statusChanged(const QString& status);
    // 是否可用
    void availabilityChanged(bool available);
    // 用户用语音主动退出语音唤醒
    void voiceStopRequested();

public slots:
    void onWakeWordDetected();
    void onCommandRecognized(const QString& cmd);
    void onRecognitionError(const QString& error);
    void onStatusChanged(const QString& status);

private slots:
    void onSleepTimeout();

private:
    QString parseCommand(const QString& rawText);
    void resetSleepTimer();

    VoiceRecognitionWorker* m_worker      = nullptr;
    QTimer*                 m_sleepTimer  = nullptr;  // 唤醒后超时返回待命
    bool                    m_listening   = false;
    bool                    m_awake       = false;    // 唤醒状态
    bool                    m_available   = false;
};
