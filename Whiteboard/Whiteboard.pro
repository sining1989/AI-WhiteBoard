QT += core gui widgets printsupport svg webenginewidgets multimedia multimediawidgets network

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++14
TEMPLATE = app
TARGET = Whiteboard

# MSVC 2017 specific
win32-msvc* {
    QMAKE_CXXFLAGS += /W3 /wd4100 /wd4189 /wd4458
    DEFINES += _CRT_SECURE_NO_WARNINGS
    # 支持 UTF-8 源码（汉字注释）
    QMAKE_CXXFLAGS += /utf-8
    # MiniDumpWriteDump 来自 DbgHelp.lib
    LIBS += -lDbgHelp
    # 任务15：HTTPS 走系统 WinHTTP（Schannel），不再需要 OpenSSL DLL
    LIBS += -lwinhttp
}

# MinGW 也支持 minidump（链接 dbghelp）
win32-g++ {
    LIBS += -ldbghelp
    # 任务15：WinHTTP（系统自带，MinGW-w64 头文件与导入库均可用）
    LIBS += -lwinhttp
}

# ── FFmpeg SDK ─────────────────────────────────────────────
# FFmpeg SDK 已复制到 third_party/ffmpeg（避免路径中文问题）
FFMPEG_DIR = $$PWD/third_party/ffmpeg
INCLUDEPATH += $$FFMPEG_DIR/include
LIBS += -L$$FFMPEG_DIR/lib \
        -lavcodec \
        -lavformat \
        -lavutil \
        -lswscale \
        -lswresample

# ── Poppler 命令行工具 ─────────────────────────────────────
# 使用 pdftoppm.exe 渲染 PDF（QProcess 调用），无需链接 poppler 库
# pdftoppm.exe 路径在 DocumentImporter.cpp 中通过 QCoreApplication::applicationDirPath() 相对定位

INCLUDEPATH += src \
               src/core \
               src/modules/undo \
               src/modules/layers \
               src/modules/export \
               src/modules/webpage \
               src/modules/shapes \
               src/modules/calligraphy \
               src/modules/docimport \
               src/modules/courseware \
               src/tools \
               src/ui

HEADERS += \
    src/modules/courseware/CoursewareWidget.h \
    src/modules/courseware/AnalysisResultWindow.h \
    src/modules/courseware/FunctionPlotter.h \
    src/ui/SystemTrayManager.h \
    src/ui/VoiceAssistant.h \

SOURCES += \
    src/main.cpp \
    src/core/WhiteboardScene.cpp \
    src/core/WhiteboardView.cpp \
    src/core/WhiteboardApp.cpp \
    src/core/AppConfig.cpp \
    src/core/Translator.cpp \
    src/core/ApplicationController.cpp \
    src/core/CrashHandler.cpp \
    src/core/WBSetting.cpp \
    src/core/WBSettings.cpp \
    src/core/HttpClient.cpp \
    src/modules/undo/UndoCommands.cpp \
    src/modules/undo/EraserTool.cpp \
    src/modules/layers/LayerManager.cpp \
    src/modules/layers/LayerItem.cpp \
    src/modules/export/ExportManager.cpp \
    src/modules/webpage/WebPageWidget.cpp \
    src/modules/shapes/ShapeLibrary.cpp \
    src/modules/shapes/ShapeItem.cpp \
    src/modules/calligraphy/CalligraphyTemplate.cpp \
    src/modules/calligraphy/StrokeScorer.cpp \
    src/modules/docimport/DocumentImporter.cpp \
    src/modules/docimport/DocumentViewWidget.cpp \
    src/modules/docimport/FfmpegVideoWidget.cpp \
    src/modules/courseware/CoursewareWidget.cpp \
    src/modules/courseware/AnalysisResultWindow.cpp \
    src/modules/courseware/FunctionPlotter.cpp \
    src/tools/DrawingTool.cpp \
    src/tools/RulerTool.cpp \
    src/tools/ProtractorTool.cpp \
    src/tools/CompassTool.cpp \
    src/tools/TriangleRulerTool.cpp \
    src/tools/MagnifierTool.cpp \
    src/tools/MaskTool.cpp \
    src/tools/SelectTool.cpp \
    src/tools/TextTool.cpp \
    src/tools/BrushTool.cpp \
    src/tools/PenStyleTool.cpp \
    src/tools/CalligraphyMode.cpp \
    src/tools/ScreenRecorder.cpp \
    src/tools/ScreenshotTool.cpp \
    src/tools/DesktopDrawingOverlay.cpp \
    src/ui/MainWindow.cpp \
    src/ui/ToolBar.cpp \
    src/ui/FloatingToolBar.cpp \
    src/ui/TopDockWidget.cpp \
    src/ui/LayerPanel.cpp \
    src/ui/ColorPicker.cpp \
    src/ui/CalligraphyPanel.cpp \
    src/ui/OugishiPanel.cpp \
    src/ui/VoiceWakeOverlay.cpp \
    src/ui/SleepOverlay.cpp \
    src/ui/RecordingFloatingWidget.cpp \
    src/ui/StatusFloatingWidget.cpp \
    src/ui/SettingsDialog.cpp \
    src/ui/SystemTrayManager.cpp \
    src/ui/VoiceAssistant.cpp

HEADERS += \
    src/core/WhiteboardScene.h \
    src/core/WhiteboardView.h \
    src/core/WhiteboardApp.h \
    src/core/AppConfig.h \
    src/core/Logger.h \
    src/core/CrashHandler.h \
    src/core/WBSetting.h \
    src/core/WBSettings.h \
    src/core/HttpClient.h \
    src/core/Translator.h \
    src/core/ApplicationController.h \
    src/core/PluginInterface.h \
    src/modules/undo/UndoCommands.h \
    src/modules/undo/EraserTool.h \
    src/modules/layers/LayerManager.h \
    src/modules/layers/LayerItem.h \
    src/modules/export/ExportManager.h \
    src/modules/webpage/WebPageWidget.h \
    src/modules/shapes/ShapeLibrary.h \
    src/modules/shapes/ShapeItem.h \
    src/modules/calligraphy/CalligraphyTemplate.h \
    src/modules/calligraphy/StrokeScorer.h \
    src/modules/docimport/DocumentImporter.h \
    src/modules/docimport/DocumentViewWidget.h \
    src/modules/docimport/FfmpegVideoWidget.h \
    src/tools/DrawingTool.h \
    src/tools/RulerTool.h \
    src/tools/ProtractorTool.h \
    src/tools/CompassTool.h \
    src/tools/TriangleRulerTool.h \
    src/tools/MagnifierTool.h \
    src/tools/MaskTool.h \
    src/tools/SelectTool.h \
    src/tools/TextTool.h \
    src/tools/BrushTool.h \
    src/tools/PenStyleTool.h \
    src/tools/CalligraphyMode.h \
    src/tools/ScreenRecorder.h \
    src/tools/ScreenshotTool.h \
    src/tools/DesktopDrawingOverlay.h \
    src/ui/MainWindow.h \
    src/ui/ToolBar.h \
    src/ui/FloatingToolBar.h \
    src/ui/TopDockWidget.h \
    src/ui/LayerPanel.h \
    src/ui/ColorPicker.h \
    src/ui/CalligraphyPanel.h \
    src/ui/OugishiPanel.h \
    src/ui/VoiceWakeOverlay.h \
    src/ui/SleepOverlay.h \
    src/ui/RecordingFloatingWidget.h \
    src/ui/StatusFloatingWidget.h \
    src/ui/SettingsDialog.h \
    src/ui/SystemTrayManager.h \
    src/ui/VoiceAssistant.h

RESOURCES += resources/resources.qrc

# Application icon
win32: RC_ICONS += resources/icons/OpenBoard.ico

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
