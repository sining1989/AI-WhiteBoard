#pragma once
#include <QApplication>
#include "ui/MainWindow.h"

// ============================================================
// WhiteboardApp - 应用程序入口封装
// 注意：高DPI属性须在 QApplication 构造前设置（见 main.cpp）
// ============================================================
class WhiteboardApp : public QApplication
{
    Q_OBJECT
public:
    WhiteboardApp(int& argc, char** argv)
        : QApplication(argc, argv)
    {
        setApplicationName("白板工具");
        setApplicationVersion("2.0");
        setOrganizationName("WhiteboardDev");
    }
};
