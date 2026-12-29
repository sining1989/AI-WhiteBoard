// ============================================================
// CrashHandler.cpp - Windows 异常处理 + MiniDump 实现
// ============================================================
#include "CrashHandler.h"
#include "Logger.h"

#include <cstdio>

// CrashHandler 头文件中的 static 方法必须在 .cpp 中提供实现，
// 否则链接器会找不到 exceptionFilter 和 getDumpPath 符号。
LONG WINAPI CrashHandler::exceptionFilter(struct _EXCEPTION_POINTERS* exp)
{
    QString dumpPath = CrashHandler::getDumpPath();

    HANDLE hFile = ::CreateFileW(
        (LPCWSTR)dumpPath.utf16(),
        GENERIC_WRITE,
        FILE_SHARE_WRITE,
        nullptr,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );

    if (hFile != INVALID_HANDLE_VALUE) {
        MINIDUMP_EXCEPTION_INFORMATION mdei;
        mdei.ThreadId = ::GetCurrentThreadId();
        mdei.ExceptionPointers = exp;
        mdei.ClientPointers = FALSE;

        // 写入 mini dump（含堆栈、模块、线程等基本调试信息）
        ::MiniDumpWriteDump(
            ::GetCurrentProcess(),
            ::GetCurrentProcessId(),
            hFile,
            MiniDumpWithIndirectlyReferencedMemory,
            &mdei,
            nullptr,
            nullptr
        );

        ::CloseHandle(hFile);
    }

    // 同时向 stderr 留痕（崩溃时 .log 文件可能已被关闭）
    std::fprintf(stderr, "\n[FATAL] Unhandled exception, dump saved: %s\n",
                 dumpPath.toLocal8Bit().constData());

    // 也尝试写到 Logger（如果还没被析构）
    LOG_ERROR(QString("[FATAL] Unhandled exception, dump saved: %1").arg(dumpPath));

    return EXCEPTION_EXECUTE_HANDLER;
}

QString CrashHandler::getDumpPath()
{
    QString appPath = QCoreApplication::applicationFilePath();
    QString baseDir = appPath.isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        : QFileInfo(appPath).absolutePath();

    QString dumpsDir = baseDir + "/logs/dumps";
    QDir().mkpath(dumpsDir);

    QString timeStr = QDateTime::currentDateTime().toString("yyyy-MM-dd_hh-mm-ss");
    return dumpsDir + "/crash_" + timeStr + ".dmp";
}
