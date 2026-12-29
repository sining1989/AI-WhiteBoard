#pragma once
#include <QObject>
#include <QWidget>
#include <QPoint>
#include <QRect>
#include <QPixmap>
#include <QRubberBand>
#include <QLabel>
#include <QTimer>
#include <QPointer>

// ============================================================
// ScreenshotTool - 截图工具
//
// 功能：
//   - 全屏截图选区（鼠标拖拽）
//   - 截取后弹出预览窗口，支持：
//       保存为 PNG/JPG
//       复制到剪贴板
//       插入到白板场景
// ============================================================

class WhiteboardScene;

// ---- 截图选区覆盖层 ----
// 全屏覆盖透明窗口，用于鼠标拖选截图区域
class ScreenshotOverlay : public QWidget
{
    Q_OBJECT
public:
    explicit ScreenshotOverlay(const QPixmap& screen, QWidget* parent = nullptr);

signals:
    void regionSelected(const QRect& region);
    void cancelled();

protected:
    void paintEvent(QPaintEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;

private:
    QPixmap m_screen;
    bool    m_selecting = false;
    QPoint  m_startPos;
    QPoint  m_currentPos;
};

// ---- 截图结果预览/操作窗口 ----
class ScreenshotPreview : public QWidget
{
    Q_OBJECT
public:
    explicit ScreenshotPreview(const QPixmap& shot, QWidget* parent = nullptr);

signals:
    void saveRequested(const QPixmap& shot);
    void copyRequested(const QPixmap& shot);
    void insertToWhiteboardRequested(const QPixmap& shot);

protected:
    void closeEvent(QCloseEvent* event) override;  // 重写关闭事件

private:
    void setupUI(const QPixmap& shot);
    QPixmap m_shot;
};

// ---- 主截图工具控制器 ----
class ScreenshotTool : public QObject
{
    Q_OBJECT
public:
    explicit ScreenshotTool(WhiteboardScene* scene, QObject* parent = nullptr);

    // 开始截图（捕获屏幕 -> 弹出选区覆盖层）
    void startCapture();

    // 网页截图：传入已截取的网页+标注合并图，显示预览窗口
    void showWebpagePreview(const QPixmap& combinedPixmap);

signals:
    void screenshotTaken(const QPixmap& shot);
    // 截图已插入到白板（通知 MainWindow 切换回白板视图）
    void insertedToWhiteboard();

private slots:
    void onRegionSelected(const QRect& region);

private:
    WhiteboardScene*    m_scene;
    QPixmap             m_fullScreen;
    QPointer<ScreenshotOverlay>  m_overlay;  // 用 QPointer 防止悬空指针
};
