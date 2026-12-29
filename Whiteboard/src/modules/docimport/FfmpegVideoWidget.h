#pragma once
// ============================================================
// FfmpegVideoWidget - 基于 FFmpeg SDK 的视频播放 Widget
//
// 架构：
//   - 解码线程（FfmpegDecodeThread）：avformat + avcodec + swscale
//     将视频帧解码成 RGB32 格式，投递 QImage 到主线程
//   - 主线程 FfmpegVideoWidget：接收 QImage，用 QPainter 绘制
//   - 无需 ffplay.exe，无需窗口嵌入，直接在文档视图区渲染
//
// 使用：
//   FfmpegVideoWidget* w = new FfmpegVideoWidget(parent);
//   w->openFile("/path/to/video.mp4");
//   w->play();
// ============================================================

#include <QWidget>
#include <QThread>
#include <QImage>
#include <QMutex>
#include <QTimer>
#include <QLabel>
#include <QSlider>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTime>
#include <QFileInfo>

// ── FFmpeg C headers ─────────────────────────────────────────
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
#include <libavutil/time.h>
}

// ============================================================
// FfmpegDecodeThread - 后台解码线程
// ============================================================
class FfmpegDecodeThread : public QThread
{
    Q_OBJECT
public:
    explicit FfmpegDecodeThread(QObject* parent = nullptr);
    ~FfmpegDecodeThread() override;

    bool openFile(const QString& path);
    void stop();
    void seekTo(qint64 ms);     // 跳转到指定毫秒位置
    void setPaused(bool p);
    bool isPaused() const { return m_paused; }
    qint64 durationMs() const { return m_durationMs; }

signals:
    void frameReady(const QImage& frame, qint64 posMs);
    void finished();
    void errorOccurred(const QString& msg);

protected:
    void run() override;

private:
    void cleanup();

    QString       m_filePath;
    bool          m_stop    = false;
    bool          m_paused  = false;
    bool          m_seekReq = false;
    qint64        m_seekTarget = 0;    // seek 目标（毫秒）
    qint64        m_durationMs = 0;    // 视频总时长（毫秒）
    QMutex        m_mutex;

    AVFormatContext* m_fmtCtx     = nullptr;
    AVCodecContext*  m_codecCtx   = nullptr;
    SwsContext*      m_swsCtx     = nullptr;
    int              m_videoStream = -1;
    AVFrame*         m_frame      = nullptr;
    AVFrame*         m_frameRGB   = nullptr;
    uint8_t*         m_buffer     = nullptr;
};

// ============================================================
// FfmpegVideoWidget - 主 Widget，集成画面 + 控制条
// ============================================================
class FfmpegVideoWidget : public QWidget
{
    Q_OBJECT
public:
    explicit FfmpegVideoWidget(QWidget* parent = nullptr);
    ~FfmpegVideoWidget() override;

    void openFile(const QString& filePath);
    void play();
    void pause();
    void stop();
    bool isPlaying() const;

    qint64 durationMs() const;
    qint64 positionMs() const { return m_posMs; }

signals:
    void positionChanged(qint64 ms);
    void durationChanged(qint64 ms);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* obj, QEvent* event) override;

private slots:
    void onFrameReady(const QImage& frame, qint64 posMs);
    void onDecodeFinished();
    void onSliderMoved(int val);
    void onPlayPauseClicked();
    void onStopClicked();

private:
    void setupUI();
    void updateTimeLabel(qint64 posMs, qint64 durMs);

    // 画面区域（直接在 paintEvent 中绘制）
    QImage         m_currentFrame;
    QMutex         m_frameMutex;
    QRect          m_videoRect;       // 保持宽高比的绘制区域

    // 控制条
    QWidget*       m_renderArea   = nullptr;  // 专用画面区 widget
    QWidget*       m_controlBar   = nullptr;
    QPushButton*   m_playPauseBtn = nullptr;
    QPushButton*   m_stopBtn      = nullptr;
    QSlider*       m_slider       = nullptr;
    QLabel*        m_timeLabel    = nullptr;

    // 解码线程
    FfmpegDecodeThread* m_decoder = nullptr;

    // 状态
    qint64  m_posMs    = 0;
    qint64  m_durMs    = 0;
    bool    m_playing  = false;
    bool    m_seeking  = false;     // 正在 seek，屏蔽帧更新防止闪烁
    QString m_filePath;
};
