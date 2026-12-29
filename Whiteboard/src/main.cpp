#include "core/WhiteboardApp.h"
#include "ui/MainWindow.h"
#include "core/Translator.h"
#include "core/AppConfig.h"
#include "core/CrashHandler.h"
#include "core/Logger.h"
#include "core/WBSettings.h"
#include <QSurfaceFormat>
#include <QDebug>
#include <QFile>
#include <QTextStream>
#include <QMutex>
#include <QMutexLocker>
#include <QDateTime>
#include <QDir>
#include <QStandardPaths>
#include <cstdio>

namespace {

// 全局互斥，保证多线程下日志写入原子
QMutex g_logMutex;

// 自定义 Qt 消息处理：把 qDebug/qInfo/qWarning/qCritical/qFatal
// 全部写到 logs/YYYY-MM-DD.log 文件，同时保留默认 stderr 输出
void wbMessageHandler(QtMsgType type, const QMessageLogContext& ctx, const QString& msg)
{
    QMutexLocker locker(&g_logMutex);

    // ── 1. 写入 .log 文件 ──────────────────────────────────
    QString logDir = WBSettings::logsDirectory();
    QDir().mkpath(logDir);
    QString logFile = logDir + "/" +
        QDateTime::currentDateTime().toString("yyyy-MM-dd") + ".log";

    QFile file(logFile);
    if (file.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&file);
        out << "[" << QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz") << "] ";

        const char* level = "INFO ";
        switch (type) {
        case QtDebugMsg:    level = "DEBUG"; break;
        case QtInfoMsg:     level = "INFO "; break;
        case QtWarningMsg:  level = "WARN "; break;
        case QtCriticalMsg: level = "ERROR"; break;
        case QtFatalMsg:    level = "FATAL"; break;
        }
        out << "[" << level << "] " << msg;

        // 源文件/行号（如有）
        if (ctx.file && *ctx.file) {
            out << "  (" << ctx.file << ":" << ctx.line << ")";
        }
        out << "\n";
        file.flush();
        file.close();
    }

    // ── 2. 同步输出到 stderr（开发期调试可见）───────────────
    const char* prefix = "[DEBUG]";
    switch (type) {
    case QtDebugMsg:    prefix = "[DEBUG]"; break;
    case QtInfoMsg:     prefix = "[INFO ]"; break;
    case QtWarningMsg:  prefix = "[WARN ]"; break;
    case QtCriticalMsg: prefix = "[ERROR]"; break;
    case QtFatalMsg:    prefix = "[FATAL]"; break;
    }
    fprintf(stderr, "%s %s\n", prefix, msg.toLocal8Bit().constData());
    fflush(stderr);
}

} // namespace

int main(int argc, char* argv[])
{
    // ── 0. 提前安装 Windows 异常过滤器 ────────────────────────
    // 必须在 QApplication 构造之前注册，避免遗漏早期崩溃
    INIT_CRASH_HANDLER();

    // ── 1. 开启高 DPI 支持（必须在 QApplication 之前设置）──
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling, true);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps, true);

    // ── 2. OpenGL 硬件加速（可选）──────────────────────────
    QSurfaceFormat fmt;
    fmt.setSamples(4); // 4x MSAA 抗锯齿
    fmt.setSwapInterval(1);
    QSurfaceFormat::setDefaultFormat(fmt);

    // ── 3. 创建应用对象 ─────────────────────────────────────
    WhiteboardApp app(argc, argv);
    app.setQuitOnLastWindowClosed(false);

    // ── 4. 初始化白板设置（含 logs/dumps/cache 等路径）─────
    WBSettings::instance().init();
    WBSettings::instance().ensureDirectories();

    // ── 5. 初始化 Logger（按日切分 .log 文件）──────────────
    Logger::instance().init(WBSettings::logsDirectory() + "/" +
        QDateTime::currentDateTime().toString("yyyy-MM-dd") + ".log");

    // ── 6. 安装自定义 Qt 消息处理（qDebug/qWarning/... → .log）──
    qInstallMessageHandler(wbMessageHandler);

    LOG_INFO("=========================================");
    LOG_INFO(QString("白板工具 v%1 启动").arg(app.applicationVersion()));
    LOG_INFO(QString("Qt 版本: %1").arg(QT_VERSION_STR));
    LOG_INFO(QString("日志目录: %1").arg(WBSettings::logsDirectory()));
    LOG_INFO(QString("数据目录: %1").arg(WBSettings::userDataDirectory()));

    // ── 7. 加载保存的语言设置 ───────────────────────────────
    QString savedLang = AppConfig::instance().language();
    if (savedLang == "en") {
        TranslatorManager::instance().switchLanguage("en");
    }

    // ── 8. 主窗口显示 ──────────────────────────────────────
    MainWindow *mainWin = new MainWindow(0, Qt::FramelessWindowHint);
    mainWin->setAttribute(Qt::WA_NativeWindow, true);
    mainWin->show();

    int ret = app.exec();

    LOG_INFO(QString("白板工具退出，返回码: %1").arg(ret));
    return ret;
}