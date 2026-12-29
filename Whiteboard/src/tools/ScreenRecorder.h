#pragma once
#include <QObject>
#include <QTimer>
#include <QString>
#include <QStringList>
#include <QRect>
#include <QProcess>

// ============================================================
// ScreenRecorder - FFmpeg 录屏控制器（重写版）
//
// 修复的问题：
//   1. 分片文件扩展名正确（.mp4/.mkv 等），FFmpeg 可识别容器格式
//   2. stopSegment() 先断开 finished 信号再 waitForFinished，防止重入崩溃
//   3. onProcessFinished() 使用 deleteLater()，安全删除信号发送者
//   4. stop()/pause() 流程清晰，mergeAndFinish() 统一收尾
// ============================================================
class ScreenRecorder : public QObject
{
    Q_OBJECT
public:
    explicit ScreenRecorder(QObject* parent = nullptr);
    ~ScreenRecorder();

    // 输出格式
    enum VideoFormat {
        Format_MP4,    // H.264 + AAC
        Format_AVI,    // Motion JPEG
        Format_WebM,   // VP9 + Opus
        Format_MKV     // H.264 in MKV
    };
    Q_ENUM(VideoFormat)

    // 录制状态
    enum State {
        Idle,       // 未开始
        Recording,  // 录制中
        Paused      // 暂停中
    };
    Q_ENUM(State)

    // 格式工具
    static QString formatExtension(VideoFormat format);
    static QString formatDisplayName(VideoFormat format);

    // 设置/获取
    void setVideoFormat(VideoFormat format) { m_videoFormat = format; }
    VideoFormat videoFormat() const { return m_videoFormat; }

    void setCaptureRegion(const QRect& rect) { m_captureRect = rect; }
    QRect captureRegion() const { return m_captureRect; }

    void setFrameRate(int fps) { m_frameRate = fps; }
    int frameRate() const { return m_frameRate; }

    void setOutputPath(const QString& path) { m_outputPath = path; }
    QString outputPath() const { return m_outputPath; }

    void setFFmpegPath(const QString& path);
    QString ffmpegPath() const { return m_ffmpegPath; }

    // 状态查询
    State state() const { return m_state; }
    bool isRecording() const { return m_state == Recording; }
    bool isPaused()    const { return m_state == Paused; }
    bool isIdle()      const { return m_state == Idle; }

    qint64 duration() const { return m_duration; }  // 毫秒

    // FFmpeg 可用性
    bool isFFmpegAvailable();
    QString findFFmpegPath();

public slots:
    bool start();    // 开始录制
    void pause();    // 暂停（停止当前分片）
    void resume();   // 继续（启动下一分片）
    void stop();     // 停止并合并

signals:
    void stateChanged(State state);
    void durationChanged(qint64 ms);
    void error(const QString& msg);
    void recordingStarted();
    void recordingStopped(const QString& filePath);

private slots:
    void onTimeout();
    // 仅处理 FFmpeg 意外退出（手动停止时已断开此信号）
    void onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void onReadyReadStderr();

private:
    bool findOrInitFFmpeg();                         // 找到并验证 FFmpeg
    bool startSegment();                             // 启动新分片录制
    void stopSegment(bool graceful = true);          // 安全停止分片（断开信号后再等待）
    void mergeAndFinish();                           // 合并分片，发出完成信号
    QStringList buildFFmpegArgs(const QString& outputFile);
    QString makeSegmentPath(int index) const;        // 生成带正确扩展名的分片路径

    QRect        m_captureRect;
    QProcess*    m_process;
    QTimer*      m_timer;
    State        m_state;
    VideoFormat  m_videoFormat;
    QString      m_outputPath;
    QString      m_ffmpegPath;
    int          m_frameRate;
    qint64       m_duration;
    qint64       m_segmentStartTime;
    QByteArray   m_stderrBuffer;

    QStringList  m_segmentFiles;   // 已完成的分片文件路径
    int          m_segmentIndex;   // 当前分片编号（从 1 开始）
    qint64       m_accumulatedMs;  // 已累积录制时长（不含暂停）
};
