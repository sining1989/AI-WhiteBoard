#pragma once
#include <QFile>
#include <QTextStream>
#include <QMutex>
#include <QDateTime>
#include <QFileInfo>
#include <QDir>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QMutexLocker>

// ============================================================
// Logger - 线程安全的日志系统
// ============================================================
class Logger
{
public:
    enum Level { DEBUG = 0, INFO = 1, WARNING = 2, ERR = 3, CRITICAL = 4 };

    static Logger& instance()
    {
        static Logger inst;
        return inst;
    }

    // 初始化日志系统（可在 QApplication 构造后调用）
    void init(const QString& logFile = QString())
    {
        QString filePath = logFile;
        if (filePath.isEmpty()) {
            // 默认日志路径：程序目录下的 logs 文件夹
            QString appPath = QCoreApplication::applicationFilePath();
            if (!appPath.isEmpty()) {
                QFileInfo fi(appPath);
                QDir logsDir(fi.absolutePath() + "/logs");
                if (!logsDir.exists()) {
                    logsDir.mkpath(".");
                }
                filePath = logsDir.filePath(QDateTime::currentDateTime().toString("yyyy-MM-dd") + ".log");
            } else {
                filePath = "./whiteboard.log";  // 回退方案
            }
        }
        
        QMutexLocker locker(&m_mutex);
        m_logFile = filePath;
    }

    void log(Level level, const QString& msg)
    {
        // 确保已初始化
        if (m_logFile.isEmpty()) {
            init();
        }
        
        QMutexLocker locker(&m_mutex);
        if (m_logFile.isEmpty()) return;  // 初始化失败，直接返回

        // 直接写入，不每次打开关闭文件（避免卡顿）
        QFile file(m_logFile);
        if (file.open(QIODevice::Append | QIODevice::Text)) {
            QTextStream out(&file);
            out << "[" << QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz") << "] "
                << "[" << levelString(level) << "] " << msg << "\n";
            file.flush();  // 确保写入磁盘
            file.close();
        }
    }

    void debug(const QString& msg) { log(DEBUG, msg); }
    void info(const QString& msg) { log(INFO, msg); }
    void warning(const QString& msg) { log(WARNING, msg); }
    void error(const QString& msg) { log(ERR, msg); }
    void critical(const QString& msg) { log(CRITICAL, msg); }

private:
    Logger() = default;
    ~Logger() = default;
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    QString levelString(Level level)
    {
        switch (level) {
            case DEBUG:    return "DEBUG";
            case INFO:     return "INFO ";
            case WARNING:  return "WARN ";
            case ERR:      return "ERROR";
            case CRITICAL: return "CRIT ";
            default:       return "???? ";
        }
    }

    QString m_logFile;
    QMutex m_mutex;
};

// 便捷宏
#define LOG_DEBUG(msg)   Logger::instance().debug(msg)
#define LOG_INFO(msg)    Logger::instance().info(msg)
#define LOG_WARNING(msg) Logger::instance().warning(msg)
#define LOG_ERROR(msg)   Logger::instance().error(msg)
#define LOG_CRITICAL(msg) Logger::instance().critical(msg)
