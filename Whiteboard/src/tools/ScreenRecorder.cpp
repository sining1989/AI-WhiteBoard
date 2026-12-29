#include "ScreenRecorder.h"
#include <QScreen>
#include <QGuiApplication>
#include <QCoreApplication>
#include <QDateTime>
#include <QFileInfo>
#include <QDir>
#include <QFile>
#include <QDebug>
#include <QStandardPaths>
#include <QSettings>
#include <QTemporaryFile>
#include <QTextStream>

// ============================================================
// 工具函数：测试 FFmpeg 是否可启动
// ============================================================
static bool tryRunFFmpeg(const QString& program)
{
    QProcess proc;
    proc.setProgram(program);
    proc.setArguments({"-version"});
    proc.setProcessChannelMode(QProcess::MergedChannels);
    proc.start();
    if (!proc.waitForStarted(3000)) return false;
    proc.waitForFinished(5000);
    return proc.error() == QProcess::UnknownError;
}

// ============================================================
// 构造 / 析构
// ============================================================
ScreenRecorder::ScreenRecorder(QObject* parent)
    : QObject(parent)
    , m_captureRect(0, 0, 1920, 1080)
    , m_process(nullptr)
    , m_timer(nullptr)
    , m_state(Idle)
    , m_videoFormat(Format_MP4)
    , m_frameRate(25)
    , m_duration(0)
    , m_segmentStartTime(0)
    , m_segmentIndex(0)
    , m_accumulatedMs(0)
{
    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, &ScreenRecorder::onTimeout);
}

ScreenRecorder::~ScreenRecorder()
{
    if (m_state != Idle) {
        // 析构时强制停止，不做 merge，直接清理
        m_timer->stop();
        stopSegment(false);
        for (const QString& f : m_segmentFiles) QFile::remove(f);
    }
}

// ============================================================
// 格式信息
// ============================================================
QString ScreenRecorder::formatExtension(VideoFormat fmt)
{
    switch (fmt) {
    case Format_MP4:  return "mp4";
    case Format_AVI:  return "avi";
    case Format_WebM: return "webm";
    case Format_MKV:  return "mkv";
    default:          return "mp4";
    }
}

QString ScreenRecorder::formatDisplayName(VideoFormat fmt)
{
    switch (fmt) {
    case Format_MP4:  return "MP4 (H.264)";
    case Format_AVI:  return "AVI (Motion JPEG)";
    case Format_WebM: return "WebM (VP9)";
    case Format_MKV:  return "MKV (H.264)";
    default:          return "MP4";
    }
}

// ============================================================
// FFmpeg 路径管理
// ============================================================
void ScreenRecorder::setFFmpegPath(const QString& path)
{
    m_ffmpegPath = path;
    QSettings settings("Whiteboard", "WhiteboardApp");
    settings.setValue("Paths/ffmpegPath", path);
    qDebug() << "ScreenRecorder: FFmpeg path saved:" << path;
}

QString ScreenRecorder::findFFmpegPath()
{
    // 1. 从 QSettings 读取已保存路径
    QSettings settings("Whiteboard", "WhiteboardApp");
    QString saved = settings.value("Paths/ffmpegPath").toString();
    if (!saved.isEmpty() && tryRunFFmpeg(saved)) {
        qDebug() << "ScreenRecorder: Using saved FFmpeg:" << saved;
        return saved;
    }

    // 2. 优先检查程序目录（bundled FFmpeg）
    QString appDir = QCoreApplication::applicationDirPath();
    QStringList candidates = {
        appDir + "/ffmpeg.exe",
        appDir + "/ffmpeg/bin/ffmpeg.exe",
        appDir + "/tools/ffmpeg.exe",
        "ffmpeg",
        "ffmpeg.exe",
        "C:/ffmpeg/bin/ffmpeg.exe",
        "C:/ffmpeg/ffmpeg.exe",
        "C:/Program Files/ffmpeg/bin/ffmpeg.exe",
        "C:/Program Files (x86)/ffmpeg/bin/ffmpeg.exe",
        "C:/tools/ffmpeg/bin/ffmpeg.exe",
    };

    for (const QString& p : candidates) {
        if (tryRunFFmpeg(p)) {
            qDebug() << "ScreenRecorder: Found FFmpeg:" << p;
            return p;
        }
    }

    // 3. where 命令搜索（Windows 系统 PATH）
    {
        QProcess wp;
        wp.setProgram("where");
        wp.setArguments({"ffmpeg"});
        wp.setProcessChannelMode(QProcess::MergedChannels);
        wp.start();
        if (wp.waitForStarted(2000)) {
            wp.waitForFinished(3000);
            QString output = QString::fromLocal8Bit(wp.readAll());
            for (const QString& line : output.split("\n", QString::SkipEmptyParts)) {
                QString c = line.trimmed();
                if (!c.isEmpty() && tryRunFFmpeg(c)) {
                    qDebug() << "ScreenRecorder: Found FFmpeg via where:" << c;
                    return c;
                }
            }
        }
    }

    qDebug() << "ScreenRecorder: FFmpeg not found";
    return {};
}

bool ScreenRecorder::isFFmpegAvailable()
{
    if (!m_ffmpegPath.isEmpty() && tryRunFFmpeg(m_ffmpegPath)) return true;
    QString found = findFFmpegPath();
    if (!found.isEmpty()) {
        m_ffmpegPath = found;
        return true;
    }
    return false;
}

// 内部：确保 m_ffmpegPath 已找到，找不到则 emit error
bool ScreenRecorder::findOrInitFFmpeg()
{
    if (m_ffmpegPath.isEmpty()) {
        m_ffmpegPath = findFFmpegPath();
    }
    if (m_ffmpegPath.isEmpty()) {
        emit error(
            "未找到可用的 FFmpeg！\n\n"
            "请将 ffmpeg.exe 放到程序目录下，\n"
            "或安装 FFmpeg 并添加到系统 PATH。\n\n"
            "下载地址：https://ffmpeg.org/download.html");
        return false;
    }
    return true;
}

// ============================================================
// 生成分片文件路径（关键修复：带正确扩展名，FFmpeg 才能识别容器格式）
//   例：C:/Videos/record.mp4  →  C:/Videos/record_seg001.mp4
// ============================================================
QString ScreenRecorder::makeSegmentPath(int index) const
{
    QString ext = formatExtension(m_videoFormat);
    QFileInfo fi(m_outputPath);
    return QString("%1/%2_seg%3.%4")
        .arg(fi.absolutePath())
        .arg(fi.completeBaseName())
        .arg(index, 3, 10, QChar('0'))
        .arg(ext);
}

// ============================================================
// 构建 FFmpeg 命令行参数
// ============================================================
QStringList ScreenRecorder::buildFFmpegArgs(const QString& outputFile)
{
    QStringList args;

    // --- 输入：Windows gdigrab 屏幕捕获 ---
    args << "-f" << "gdigrab";
    args << "-framerate" << QString::number(m_frameRate);

    int capX = qMax(0, m_captureRect.x());
    int capY = qMax(0, m_captureRect.y());
    int capW = qMax(16, m_captureRect.width());
    int capH = qMax(16, m_captureRect.height());

    // 宽高必须为偶数（H.264 等编码器要求）
    if (capW % 2 != 0) capW++;
    if (capH % 2 != 0) capH++;

    args << "-offset_x" << QString::number(capX);
    args << "-offset_y" << QString::number(capY);
    args << "-video_size" << QString("%1x%2").arg(capW).arg(capH);
    args << "-i" << "desktop";

    // --- 编码参数 ---
    switch (m_videoFormat) {
    case Format_MP4:
    case Format_MKV:
        args << "-c:v" << "libx264"
             << "-preset" << "ultrafast"    // 快速编码，减少延迟
             << "-crf"    << "23"
             << "-pix_fmt" << "yuv420p";
        break;
    case Format_AVI:
        args << "-c:v" << "mjpeg"
             << "-q:v"  << "5";
        break;
    case Format_WebM:
        args << "-c:v" << "libvpx-vp9"
             << "-crf"  << "30"
             << "-b:v"  << "0"
             << "-pix_fmt" << "yuv420p";
        break;
    }

    args << "-y";  // 覆盖已有文件

    // 使用原生路径分隔符（Windows 路径）
    args << QDir::toNativeSeparators(outputFile);

    return args;
}

// ============================================================
// 启动分片 FFmpeg 进程
// ============================================================
bool ScreenRecorder::startSegment()
{
    Q_ASSERT(!m_process);

    QString segPath = makeSegmentPath(m_segmentIndex);

    // 确保输出目录存在
    QDir dir = QFileInfo(segPath).dir();
    if (!dir.exists() && !dir.mkpath(".")) {
        emit error(QString("无法创建录制目录：%1").arg(dir.absolutePath()));
        return false;
    }

    QStringList args = buildFFmpegArgs(segPath);
    qDebug().noquote() << "ScreenRecorder: FFmpeg cmd:"
                       << m_ffmpegPath << args.join(" ");

    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::SeparateChannels);
    m_stderrBuffer.clear();

    // 连接 stderr 读取（用于错误诊断）
    connect(m_process, &QProcess::readyReadStandardError,
            this, &ScreenRecorder::onReadyReadStderr);

    // 连接意外退出处理（手动停止时会先 disconnect，所以此 slot 只处理意外情况）
    connect(m_process,
            QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &ScreenRecorder::onProcessFinished);

    m_process->setProgram(m_ffmpegPath);
    m_process->setArguments(args);
    m_process->start();

    if (!m_process->waitForStarted(8000)) {
        QString detail = m_stderrBuffer.isEmpty()
            ? QString("QProcess error=%1").arg((int)m_process->error())
            : QString::fromLocal8Bit(m_stderrBuffer).left(1000);
        emit error(QString("无法启动 FFmpeg：\n%1\n\n%2").arg(m_ffmpegPath, detail));
        delete m_process;
        m_process = nullptr;
        m_stderrBuffer.clear();
        return false;
    }

    return true;
}

// ============================================================
// 停止当前分片（安全版本）
// 关键修复：先 disconnect 所有信号，再 waitForFinished
//   → 防止 onProcessFinished 在 waitForFinished 内重入，导致双重状态清理崩溃
// ============================================================
void ScreenRecorder::stopSegment(bool graceful)
{
    if (!m_process) return;

    // ★ 先断开 ALL 信号，防止 waitForFinished 触发 onProcessFinished 重入
    disconnect(m_process, nullptr, this, nullptr);

    if (m_process->state() != QProcess::NotRunning) {
        if (graceful) {
            // 向 FFmpeg stdin 发送 'q'，让其优雅退出并完成文件写入
            m_process->write("q\n");
            if (!m_process->waitForFinished(8000)) {
                qWarning() << "ScreenRecorder: FFmpeg did not exit gracefully, killing";
                m_process->kill();
                m_process->waitForFinished(2000);
            }
        } else {
            m_process->kill();
            m_process->waitForFinished(2000);
        }
    }

    // 读取残留 stderr（用于后续错误诊断）
    QByteArray remaining = m_process->readAllStandardError();
    if (!remaining.isEmpty()) m_stderrBuffer.append(remaining);

    delete m_process;
    m_process = nullptr;
}

// ============================================================
// 开始录制
// ============================================================
bool ScreenRecorder::start()
{
    if (m_state != Idle) {
        emit error("录制已在进行中，请先停止当前录制");
        return false;
    }

    // 如果未设置输出路径，生成默认路径
    if (m_outputPath.isEmpty()) {
        QString moviesDir = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
        if (moviesDir.isEmpty()) moviesDir = QDir::homePath();
        QDir().mkpath(moviesDir);
        QString ts = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
        m_outputPath = moviesDir + "/Whiteboard_" + ts + "." + formatExtension(m_videoFormat);
    }

    // 验证并初始化 FFmpeg
    if (!findOrInitFFmpeg()) return false;

    // 确保最终输出目录存在
    QDir outDir = QFileInfo(m_outputPath).dir();
    if (!outDir.exists() && !outDir.mkpath(".")) {
        emit error(QString("无法创建输出目录：%1").arg(outDir.absolutePath()));
        return false;
    }

    // 初始化分片状态
    m_segmentFiles.clear();
    m_segmentIndex = 1;
    m_accumulatedMs = 0;
    m_duration = 0;

    if (!startSegment()) {
        m_segmentFiles.clear();
        m_segmentIndex = 0;
        return false;
    }

    m_segmentFiles << makeSegmentPath(m_segmentIndex);

    m_state = Recording;
    m_segmentStartTime = QDateTime::currentMSecsSinceEpoch();
    m_timer->start();

    emit stateChanged(m_state);
    emit recordingStarted();
    qDebug() << "ScreenRecorder: started, seg 1 ->" << m_segmentFiles.last();
    return true;
}

// ============================================================
// 暂停录制
// ============================================================
void ScreenRecorder::pause()
{
    if (m_state != Recording) return;

    m_timer->stop();

    // 累积当前分片时长
    if (m_segmentStartTime > 0) {
        m_accumulatedMs += QDateTime::currentMSecsSinceEpoch() - m_segmentStartTime;
        m_segmentStartTime = 0;
    }

    // 停止当前分片（优雅退出，确保文件写入完整）
    stopSegment(true);

    m_state = Paused;
    emit stateChanged(m_state);
    qDebug() << "ScreenRecorder: paused after seg" << m_segmentIndex
             << ", accumulated:" << m_accumulatedMs << "ms";
}

// ============================================================
// 继续录制
// ============================================================
void ScreenRecorder::resume()
{
    if (m_state != Paused) return;

    m_segmentIndex++;

    if (!startSegment()) {
        // 启动失败：尝试以已有分片保存
        emit error("继续录制失败（FFmpeg 无法启动）。\n将尝试保存已录制的内容...");
        m_segmentIndex--;
        mergeAndFinish();
        return;
    }

    m_segmentFiles << makeSegmentPath(m_segmentIndex);
    m_segmentStartTime = QDateTime::currentMSecsSinceEpoch();
    m_timer->start();
    m_state = Recording;

    emit stateChanged(m_state);
    qDebug() << "ScreenRecorder: resumed, seg" << m_segmentIndex << "->" << m_segmentFiles.last();
}

// ============================================================
// 停止录制
// ============================================================
void ScreenRecorder::stop()
{
    if (m_state == Idle) return;

    m_timer->stop();

    // 累积最后一个分片的时长（仅录制中状态）
    if (m_state == Recording && m_segmentStartTime > 0) {
        m_accumulatedMs += QDateTime::currentMSecsSinceEpoch() - m_segmentStartTime;
        m_segmentStartTime = 0;
    }

    // 停止当前 FFmpeg 进程（优雅退出）
    if (m_process) {
        stopSegment(true);
    }

    // 合并分片并完成
    mergeAndFinish();
}

// ============================================================
// 合并分片并完成录制（统一收尾）
// ============================================================
void ScreenRecorder::mergeAndFinish()
{
    QString finalPath = m_outputPath;

    if (m_segmentFiles.size() > 1) {
        // 有多个分片：用 FFmpeg concat demuxer 合并
        QTemporaryFile listFile;
        listFile.setAutoRemove(false);
        bool mergeOk = false;

        if (listFile.open()) {
            QTextStream ts(&listFile);
            for (const QString& f : m_segmentFiles) {
                // 使用正斜杠路径，FFmpeg concat 在 Windows 上更兼容
                QString fwd = QFileInfo(f).absoluteFilePath().replace("\\", "/");
                // 转义单引号（安全处理）
                fwd.replace("'", "\\'");
                ts << "file '" << fwd << "'\n";
            }
            listFile.close();

            QProcess mergeProc;
            mergeProc.setProgram(m_ffmpegPath);
            QStringList mergeArgs;
            mergeArgs << "-f" << "concat"
                      << "-safe" << "0"
                      << "-i" << QDir::toNativeSeparators(listFile.fileName())
                      << "-c" << "copy"
                      << "-y"
                      << QDir::toNativeSeparators(finalPath);
            mergeProc.setArguments(mergeArgs);
            mergeProc.setProcessChannelMode(QProcess::MergedChannels);
            mergeProc.start();

            if (mergeProc.waitForFinished(120000)) {
                mergeOk = (mergeProc.exitCode() == 0);
                if (!mergeOk) {
                    qWarning() << "ScreenRecorder: merge failed, exit="
                               << mergeProc.exitCode()
                               << mergeProc.readAll().left(500);
                } else {
                    qDebug() << "ScreenRecorder: merged" << m_segmentFiles.size()
                             << "segments ->" << finalPath;
                }
            } else {
                qWarning() << "ScreenRecorder: merge timed out";
            }

            QFile::remove(listFile.fileName());
        }

        // 删除分片临时文件（合并失败时也删除，避免占用磁盘）
        for (const QString& f : m_segmentFiles) QFile::remove(f);

        if (!mergeOk) {
            emit error("视频分片合并失败，请检查 FFmpeg 版本是否支持 concat 操作。");
        }

    } else if (m_segmentFiles.size() == 1) {
        // 只有一个分片：直接重命名为最终文件
        QFile::remove(finalPath);
        if (!QFile::rename(m_segmentFiles.first(), finalPath)) {
            qWarning() << "ScreenRecorder: rename failed"
                       << m_segmentFiles.first() << "->" << finalPath;
            // 重命名失败（如跨驱动器）：把分片作为最终文件
            finalPath = m_segmentFiles.first();
        }
    }

    // 重置所有状态
    m_segmentFiles.clear();
    m_segmentIndex  = 0;
    m_accumulatedMs = 0;
    m_duration      = 0;
    m_outputPath.clear();  // 清空路径，下次重新设置
    m_state = Idle;

    emit stateChanged(m_state);
    emit recordingStopped(finalPath);
    qDebug() << "ScreenRecorder: finished, saved to" << finalPath;
}

// ============================================================
// Timer 槽：更新录制时长
// ============================================================
void ScreenRecorder::onTimeout()
{
    if (m_state == Recording && m_segmentStartTime > 0) {
        m_duration = m_accumulatedMs
                     + (QDateTime::currentMSecsSinceEpoch() - m_segmentStartTime);
        emit durationChanged(m_duration);
    }
}

// ============================================================
// FFmpeg stderr 缓冲（用于错误诊断）
// ============================================================
void ScreenRecorder::onReadyReadStderr()
{
    if (m_process) {
        m_stderrBuffer.append(m_process->readAllStandardError());
        // 限制缓冲大小（保留最后 64 KB）
        if (m_stderrBuffer.size() > 65536)
            m_stderrBuffer = m_stderrBuffer.right(32768);
    }
}

// ============================================================
// FFmpeg 意外退出处理
//
// 重要：此 slot 只在 FFmpeg 意外崩溃/非正常退出时触发。
// 正常的 pause()/stop() 操作会在 stopSegment() 中先 disconnect，
// 所以那些情况不会到达这里。
// ============================================================
void ScreenRecorder::onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    // 读取剩余 stderr
    if (m_process) {
        m_stderrBuffer.append(m_process->readAllStandardError());
    }
    QString stderrStr = QString::fromLocal8Bit(m_stderrBuffer).right(2000);

    // ★ 使用 deleteLater 安全删除（不能在 slot 内直接 delete 信号发送者）
    if (m_process) {
        m_process->deleteLater();
        m_process = nullptr;
    }
    m_stderrBuffer.clear();

    // 若不在录制状态（例如已被 pause/stop 处理），忽略此信号
    if (m_state != Recording) return;

    // FFmpeg 意外退出：停止 timer，重置状态，报告错误
    m_timer->stop();
    m_duration       = 0;
    m_segmentStartTime = 0;

    QString msg;
    if (exitStatus == QProcess::CrashExit) {
        msg = "FFmpeg 进程崩溃，录制已中断。\n请检查 FFmpeg 版本是否完整。";
    } else if (exitCode != 0) {
        msg = QString("FFmpeg 异常退出（错误码: %1）").arg(exitCode);
        if (!stderrStr.isEmpty()) {
            msg += "\n\n[FFmpeg 输出]\n" + stderrStr;
        }
        msg += "\n\n提示：请检查录制区域是否合法（宽高 > 0），"
               "以及 FFmpeg 是否支持所选编码格式（libx264 等）。";
    } else {
        msg = "FFmpeg 意外停止（退出码 0）。";
    }

    // 清理未完成的分片文件
    for (const QString& f : m_segmentFiles) QFile::remove(f);
    m_segmentFiles.clear();
    m_segmentIndex  = 0;
    m_accumulatedMs = 0;
    m_outputPath.clear();
    m_state = Idle;

    emit stateChanged(m_state);
    emit error(msg);
}
