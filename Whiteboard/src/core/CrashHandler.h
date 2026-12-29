#pragma once
#include <Windows.h>
#include <DbgHelp.h>
#include <QString>
#include <QFileInfo>
#include <QDir>
#include <QDateTime>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QDebug>

// ============================================================
// CrashHandler - Windows 异常处理和 MiniDump 生成
// 程序崩溃时自动生成 crash_YYYY-MM-DD_HHMMSS.dmp 到 logs 目录
// 同时输出异常信息到日志
// ============================================================

// 强制链接 DbgHelp.lib —— 不依赖 qmake / .vcxproj 的 LIBS 转换
// MiniDumpWriteDump / MiniDumpWithIndirectlyReferencedMemory 等符号
// 全部在 DbgHelp.lib（属于 Windows SDK）里。
// 用 #pragma comment 是最稳的方式：编译器直接把 DbgHelp.lib
// 注入 link 命令行，无论走 qmake+Makefile 还是 qmake -tp vc → MSBuild
// 都能保证链接上。
#ifdef _MSC_VER
    #pragma comment(lib, "DbgHelp.lib")
#endif

// 解决 MSVC 下 min/max 宏与 std::min/max 冲突（DbgHelp.h 拉进来后常见）
#ifndef NOMINMAX
    #define NOMINMAX
#endif

class CrashHandler
{
public:
    static CrashHandler& instance()
    {
        static CrashHandler inst;
        return inst;
    }

    // 注册全局异常过滤器（应在 main 入口最早调用）
    void init()
    {
        SetUnhandledExceptionFilter(exceptionFilter);
    }

    // 触发一次崩溃（仅用于测试 MiniDump 是否正常工作）
    void testCrash()
    {
        int* p = nullptr;
        *p = 42;  // 0xC0000005 访问违例
    }

private:
    CrashHandler() = default;
    ~CrashHandler() = default;
    CrashHandler(const CrashHandler&) = delete;
    CrashHandler& operator=(const CrashHandler&) = delete;

    static LONG WINAPI exceptionFilter(struct _EXCEPTION_POINTERS* exp);
    static QString getDumpPath();
};

// 初始化宏（放在 main 函数最开头）
#define INIT_CRASH_HANDLER() CrashHandler::instance().init()
