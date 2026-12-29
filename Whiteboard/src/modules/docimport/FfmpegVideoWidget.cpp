#include "FfmpegVideoWidget.h"
#include <QPainter>
#include <QResizeEvent>
#include <QApplication>
#include <QStyle>

// ============================================================
// FfmpegDecodeThread - 实现
// ============================================================

FfmpegDecodeThread::FfmpegDecodeThread(QObject* parent)
    : QThread(parent)
{
    // avformat_network_init() 已在现代 ffmpeg 中为 noop，但保留调用无害
    avformat_network_init();
}

FfmpegDecodeThread::~FfmpegDecodeThread()
{
    stop();
    wait(5000);
    cleanup();
}

bool FfmpegDecodeThread::openFile(const QString& path)
{
    m_filePath = path;
    m_durationMs = 0;

    // 预探测时长（非必须，但可以提前获知 durationMs）
    AVFormatContext* tmpCtx = nullptr;
    QByteArray pathBytes = path.toLocal8Bit();
    if (avformat_open_input(&tmpCtx, pathBytes.constData(), nullptr, nullptr) == 0) {
        avformat_find_stream_info(tmpCtx, nullptr);
        if (tmpCtx->duration != AV_NOPTS_VALUE) {
            m_durationMs = static_cast<qint64>(tmpCtx->duration / 1000);  // us -> ms
        }
        avformat_close_input(&tmpCtx);
    }
    return true;
}

void FfmpegDecodeThread::stop()
{
    QMutexLocker locker(&m_mutex);
    m_stop = true;
    m_paused = false;
}

void FfmpegDecodeThread::seekTo(qint64 ms)
{
    QMutexLocker locker(&m_mutex);
    m_seekTarget = ms;
    m_seekReq = true;
    m_paused = false;  // seek 时自动恢复播放
}

void FfmpegDecodeThread::setPaused(bool p)
{
    QMutexLocker locker(&m_mutex);
    m_paused = p;
}

void FfmpegDecodeThread::cleanup()
{
    if (m_buffer)    { av_free(m_buffer);  m_buffer    = nullptr; }
    if (m_frameRGB)  { av_frame_free(&m_frameRGB);  m_frameRGB  = nullptr; }
    if (m_frame)     { av_frame_free(&m_frame);     m_frame     = nullptr; }
    if (m_swsCtx)    { sws_freeContext(m_swsCtx);   m_swsCtx    = nullptr; }
    if (m_codecCtx)  { avcodec_free_context(&m_codecCtx); m_codecCtx = nullptr; }
    if (m_fmtCtx)    { avformat_close_input(&m_fmtCtx); m_fmtCtx  = nullptr; }
    m_videoStream = -1;
}

void FfmpegDecodeThread::run()
{
    QByteArray pathBytes = m_filePath.toLocal8Bit();

    // 1. 打开文件
    if (avformat_open_input(&m_fmtCtx, pathBytes.constData(), nullptr, nullptr) < 0) {
        emit errorOccurred(QString("无法打开视频文件：%1").arg(m_filePath));
        return;
    }
    if (avformat_find_stream_info(m_fmtCtx, nullptr) < 0) {
        emit errorOccurred("无法读取流信息");
        cleanup();
        return;
    }

    // 更新时长（更准确）
    if (m_fmtCtx->duration != AV_NOPTS_VALUE) {
        m_durationMs = static_cast<qint64>(m_fmtCtx->duration / 1000);
    }

    // 2. 找视频流
    m_videoStream = -1;
    for (unsigned i = 0; i < m_fmtCtx->nb_streams; ++i) {
        if (m_fmtCtx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            m_videoStream = static_cast<int>(i);
            break;
        }
    }
    if (m_videoStream < 0) {
        emit errorOccurred("未找到视频流");
        cleanup();
        return;
    }

    // 3. 打开解码器
    AVCodecParameters* codecPar = m_fmtCtx->streams[m_videoStream]->codecpar;
    const AVCodec* codec = avcodec_find_decoder(codecPar->codec_id);
    if (!codec) {
        emit errorOccurred(QString("未找到解码器：%1").arg(avcodec_get_name(codecPar->codec_id)));
        cleanup();
        return;
    }
    m_codecCtx = avcodec_alloc_context3(codec);
    avcodec_parameters_to_context(m_codecCtx, codecPar);
    // 多线程解码（提升性能）
    m_codecCtx->thread_count = qMax(1, QThread::idealThreadCount() - 1);
    if (avcodec_open2(m_codecCtx, codec, nullptr) < 0) {
        emit errorOccurred("无法打开解码器");
        cleanup();
        return;
    }

    int w = m_codecCtx->width;
    int h = m_codecCtx->height;

    // 4. 创建 SwsContext（解码帧 → RGB32）
    m_swsCtx = sws_getContext(w, h, m_codecCtx->pix_fmt,
                               w, h, AV_PIX_FMT_RGB32,
                               SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (!m_swsCtx) {
        emit errorOccurred("无法创建色彩空间转换器");
        cleanup();
        return;
    }

    // 5. 分配帧缓冲
    m_frame    = av_frame_alloc();
    m_frameRGB = av_frame_alloc();
    int bufSize = av_image_get_buffer_size(AV_PIX_FMT_RGB32, w, h, 1);
    m_buffer = static_cast<uint8_t*>(av_malloc(static_cast<size_t>(bufSize)));
    av_image_fill_arrays(m_frameRGB->data, m_frameRGB->linesize,
                         m_buffer, AV_PIX_FMT_RGB32, w, h, 1);

    // 视频流的时间基
    AVRational timeBase = m_fmtCtx->streams[m_videoStream]->time_base;
    // 帧率（用于计算帧时长）
    double fps = 25.0;
    AVRational r_fps = m_fmtCtx->streams[m_videoStream]->r_frame_rate;
    if (r_fps.num > 0 && r_fps.den > 0) {
        fps = static_cast<double>(r_fps.num) / r_fps.den;
    }
    // 帧间隔（微秒）
    int64_t frameDurationUs = static_cast<int64_t>(1000000.0 / fps);

    AVPacket* packet = av_packet_alloc();
    int64_t   lastFrameWallClock = av_gettime_relative();

    // 6. 解码主循环
    while (!m_stop) {
        // 处理 seek 请求
        {
            QMutexLocker locker(&m_mutex);
            if (m_seekReq) {
                m_seekReq = false;
                int64_t seekTs = static_cast<int64_t>(m_seekTarget)
                                 * AV_TIME_BASE / 1000;
                av_seek_frame(m_fmtCtx, -1, seekTs, AVSEEK_FLAG_BACKWARD);
                avcodec_flush_buffers(m_codecCtx);
                lastFrameWallClock = av_gettime_relative();
            }
        }

        // 暂停
        {
            QMutexLocker locker(&m_mutex);
            if (m_paused) {
                locker.unlock();
                msleep(30);
                continue;
            }
        }

        // 读包
        int ret = av_read_frame(m_fmtCtx, packet);
        if (ret < 0) {
            // EOF
            break;
        }

        if (packet->stream_index == m_videoStream) {
            // 送包给解码器
            if (avcodec_send_packet(m_codecCtx, packet) == 0) {
                while (avcodec_receive_frame(m_codecCtx, m_frame) == 0) {
                    if (m_stop) break;

                    // 计算帧的时间戳（毫秒）
                    qint64 posMs = 0;
                    if (m_frame->best_effort_timestamp != AV_NOPTS_VALUE) {
                        posMs = static_cast<qint64>(
                            av_rescale_q(m_frame->best_effort_timestamp,
                                         timeBase, {1, 1000}));
                    }

                    // 色彩空间转换
                    sws_scale(m_swsCtx,
                              m_frame->data, m_frame->linesize,
                              0, h,
                              m_frameRGB->data, m_frameRGB->linesize);

                    // 构造 QImage（深拷贝 buffer，避免生命周期问题）
                    QImage img(m_frameRGB->data[0],
                               w, h, m_frameRGB->linesize[0],
                               QImage::Format_RGB32);
                    emit frameReady(img.copy(), posMs);

                    // 帧率同步：等待到下一帧应该显示的时刻
                    int64_t now = av_gettime_relative();
                    int64_t elapsed = now - lastFrameWallClock;
                    int64_t waitUs  = frameDurationUs - elapsed;
                    if (waitUs > 2000) {
                        usleep(static_cast<unsigned long>(waitUs));
                    }
                    lastFrameWallClock = av_gettime_relative();
                }
            }
        }
        av_packet_unref(packet);
    }

    av_packet_free(&packet);
    cleanup();
    emit finished();
}

// ============================================================
// FfmpegVideoWidget - 实现
// ============================================================

FfmpegVideoWidget::FfmpegVideoWidget(QWidget* parent)
    : QWidget(parent)
{
    setupUI();
    setMinimumSize(320, 200);
}

FfmpegVideoWidget::~FfmpegVideoWidget()
{
    if (m_decoder) {
        m_decoder->stop();
        m_decoder->wait(5000);
        delete m_decoder;
        m_decoder = nullptr;
    }
}

void FfmpegVideoWidget::setupUI()
{
    QVBoxLayout* main = new QVBoxLayout(this);
    main->setContentsMargins(0, 0, 0, 0);
    main->setSpacing(0);

    // 画面区域（黑底，此 widget 本身用 paintEvent 绘制）
    m_renderArea = new QWidget(this);
    m_renderArea->setStyleSheet("background:#000;");
    m_renderArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_renderArea->setAttribute(Qt::WA_OpaquePaintEvent);
    m_renderArea->installEventFilter(this);
    main->addWidget(m_renderArea, 1);

    // 控制条
    m_controlBar = new QWidget(this);
    m_controlBar->setFixedHeight(52);
    m_controlBar->setStyleSheet("QWidget { background:rgba(15,15,15,230); }");
    QHBoxLayout* cLayout = new QHBoxLayout(m_controlBar);
    cLayout->setContentsMargins(10, 0, 10, 0);
    cLayout->setSpacing(6);

    static const char* VIDEO_BTN_QSS =
        "QPushButton { background:rgba(30,30,30,180); color:white; border:none; border-radius:5px; "
        "font-size:13px; padding:4px 10px; }"
        "QPushButton:hover { background:rgba(66,133,244,200); }"
        "QPushButton:disabled { background:rgba(80,80,80,120); color:#aaa; }";

    m_playPauseBtn = new QPushButton("▶ 播放", m_controlBar);
    m_playPauseBtn->setFixedSize(72, 36);
    m_playPauseBtn->setStyleSheet(VIDEO_BTN_QSS);
    m_playPauseBtn->setCursor(Qt::PointingHandCursor);
    connect(m_playPauseBtn, &QPushButton::clicked, this, &FfmpegVideoWidget::onPlayPauseClicked);

    m_stopBtn = new QPushButton("⏹ 停止", m_controlBar);
    m_stopBtn->setFixedSize(64, 36);
    m_stopBtn->setStyleSheet(VIDEO_BTN_QSS);
    m_stopBtn->setCursor(Qt::PointingHandCursor);
    connect(m_stopBtn, &QPushButton::clicked, this, &FfmpegVideoWidget::onStopClicked);

    m_slider = new QSlider(Qt::Horizontal, m_controlBar);
    m_slider->setMinimumHeight(20);
    m_slider->setRange(0, 0);
    m_slider->setStyleSheet(
        "QSlider::groove:horizontal { height:5px; background:#444; border-radius:2px; }"
        "QSlider::handle:horizontal { width:14px; height:14px; background:#4285f4; "
        "border-radius:7px; margin:-5px 0; }"
        "QSlider::sub-page:horizontal { background:#4285f4; border-radius:2px; }");
    connect(m_slider, &QSlider::sliderMoved, this, &FfmpegVideoWidget::onSliderMoved);

    m_timeLabel = new QLabel("00:00 / 00:00", m_controlBar);
    m_timeLabel->setStyleSheet(
        "color:#bbb; font-size:12px; padding:0 6px; background:transparent; min-width:108px;");
    m_timeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    cLayout->addWidget(m_playPauseBtn);
    cLayout->addWidget(m_stopBtn);
    cLayout->addWidget(m_slider, 1);
    cLayout->addWidget(m_timeLabel);

    main->addWidget(m_controlBar);
}

bool FfmpegVideoWidget::eventFilter(QObject* obj, QEvent* event)
{
    if (obj == m_renderArea && event->type() == QEvent::Paint) {
        QPainter p(m_renderArea);
        p.fillRect(m_renderArea->rect(), Qt::black);
        QMutexLocker locker(&m_frameMutex);
        if (!m_currentFrame.isNull()) {
            // 保持宽高比居中绘制
            QSize frameSize = m_currentFrame.size();
            QSize areaSize  = m_renderArea->size();
            frameSize.scale(areaSize, Qt::KeepAspectRatio);
            QRect target(QPoint(0,0), frameSize);
            target.moveCenter(m_renderArea->rect().center());
            p.drawImage(target, m_currentFrame);
        }
        return true;
    }
    return QWidget::eventFilter(obj, event);
}

void FfmpegVideoWidget::paintEvent(QPaintEvent*)
{
    // 背景由 m_renderArea 处理，此处只负责布局
}

void FfmpegVideoWidget::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    if (m_renderArea) m_renderArea->update();
}

void FfmpegVideoWidget::openFile(const QString& filePath)
{
    stop();
    m_filePath = filePath;
    m_posMs    = 0;
    m_durMs    = 0;
    m_currentFrame = QImage();
    if (m_renderArea) m_renderArea->update();

    // 预加载时长
    m_decoder = new FfmpegDecodeThread(this);
    if (m_decoder->openFile(filePath)) {
        m_durMs = m_decoder->durationMs();
        m_slider->setRange(0, static_cast<int>(m_durMs));
        updateTimeLabel(0, m_durMs);
        emit durationChanged(m_durMs);
    } else {
        delete m_decoder;
        m_decoder = nullptr;
    }
    if (m_playPauseBtn) m_playPauseBtn->setText("▶ 播放");
}

void FfmpegVideoWidget::play()
{
    if (!m_decoder) {
        if (m_filePath.isEmpty()) return;
        m_decoder = new FfmpegDecodeThread(this);
        m_decoder->openFile(m_filePath);
        m_durMs = m_decoder->durationMs();
        m_slider->setRange(0, static_cast<int>(m_durMs));
        emit durationChanged(m_durMs);
    }

    connect(m_decoder, &FfmpegDecodeThread::frameReady,
            this, &FfmpegVideoWidget::onFrameReady, Qt::QueuedConnection);
    connect(m_decoder, &FfmpegDecodeThread::finished,
            this, &FfmpegVideoWidget::onDecodeFinished, Qt::QueuedConnection);

    m_decoder->setPaused(false);
    m_playing = true;
    if (!m_decoder->isRunning()) {
        m_decoder->start(QThread::NormalPriority);
    }
    if (m_playPauseBtn) m_playPauseBtn->setText("⏸ 暂停");
}

void FfmpegVideoWidget::pause()
{
    if (m_decoder && m_playing) {
        m_decoder->setPaused(true);
        m_playing = false;
        if (m_playPauseBtn) m_playPauseBtn->setText("▶ 播放");
    }
}

void FfmpegVideoWidget::stop()
{
    m_playing = false;
    if (m_decoder) {
        m_decoder->stop();
        m_decoder->wait(3000);
        m_decoder->deleteLater();
        m_decoder = nullptr;
    }
    m_posMs = 0;
    if (m_slider) { m_slider->blockSignals(true); m_slider->setValue(0); m_slider->blockSignals(false); }
    updateTimeLabel(0, m_durMs);
    m_currentFrame = QImage();
    if (m_renderArea) m_renderArea->update();
    if (m_playPauseBtn) m_playPauseBtn->setText("▶ 播放");
}

bool FfmpegVideoWidget::isPlaying() const
{
    return m_playing;
}

qint64 FfmpegVideoWidget::durationMs() const
{
    return m_durMs;
}

void FfmpegVideoWidget::onFrameReady(const QImage& frame, qint64 posMs)
{
    if (m_seeking) return;  // seek 期间跳过帧更新

    {
        QMutexLocker locker(&m_frameMutex);
        m_currentFrame = frame;
    }
    if (m_renderArea) m_renderArea->update();

    // 更新进度（不触发 sliderMoved）
    m_posMs = posMs;
    if (m_slider && !m_slider->isSliderDown()) {
        m_slider->blockSignals(true);
        m_slider->setValue(static_cast<int>(posMs));
        m_slider->blockSignals(false);
    }
    updateTimeLabel(posMs, m_durMs);
    emit positionChanged(posMs);
}

void FfmpegVideoWidget::onDecodeFinished()
{
    m_playing = false;

    // ★ 修复进度条不同步：视频播放完毕时强制将进度条和时间标签推到终点。
    // 原因：最后一帧的 best_effort_timestamp 天然比 duration 少一帧时长，
    //       导致进度条停在接近但不等于 100% 的位置。
    if (m_durMs > 0) {
        m_posMs = m_durMs;
        if (m_slider) {
            m_slider->blockSignals(true);
            m_slider->setValue(static_cast<int>(m_durMs));
            m_slider->blockSignals(false);
        }
        updateTimeLabel(m_durMs, m_durMs);
        emit positionChanged(m_durMs);
    }

    if (m_playPauseBtn) m_playPauseBtn->setText("▶ 播放");
}

void FfmpegVideoWidget::onSliderMoved(int val)
{
    m_seeking = true;
    if (m_decoder) {
        m_decoder->seekTo(static_cast<qint64>(val));
    } else {
        // 未开始播放，先 openFile+play 再 seek
        if (!m_filePath.isEmpty()) {
            play();
            if (m_decoder) m_decoder->seekTo(static_cast<qint64>(val));
        }
    }
    // 短暂延迟后解除 seeking 标记
    QTimer::singleShot(400, this, [this]() { m_seeking = false; });
}

void FfmpegVideoWidget::onPlayPauseClicked()
{
    if (!m_decoder || !m_decoder->isRunning()) {
        play();
    } else if (m_playing) {
        pause();
    } else {
        // 恢复播放
        m_decoder->setPaused(false);
        m_playing = true;
        if (m_playPauseBtn) m_playPauseBtn->setText("⏸ 暂停");
    }
}

void FfmpegVideoWidget::onStopClicked()
{
    stop();
}

void FfmpegVideoWidget::updateTimeLabel(qint64 posMs, qint64 durMs)
{
    if (!m_timeLabel) return;
    QString cur = QTime(0, 0, 0).addMSecs(static_cast<int>(posMs)).toString("mm:ss");
    QString tot = QTime(0, 0, 0).addMSecs(static_cast<int>(durMs)).toString("mm:ss");
    m_timeLabel->setText(cur + " / " + tot);
}
