#pragma once
#include <QObject>
#include <QString>
#include <QRectF>

class QGraphicsScene;

// ============================================================
// 模块3：导出管理器
// 支持：PNG / JPG / SVG / PDF 四种格式
// ============================================================
class ExportManager : public QObject
{
    Q_OBJECT
public:
    enum ExportFormat {
        Format_PNG,
        Format_JPG,
        Format_SVG,
        Format_PDF
    };

    struct ExportOptions {
        ExportFormat format     = Format_PNG;
        int          dpi        = 300;          // 分辨率
        qreal        jpgQuality = 95;           // JPG质量(0-100)
        bool         transparent = false;        // PNG透明背景
        QRectF       exportRect;                 // 导出区域（空=全部）
        QString      author;                     // PDF元数据
        QString      title;                      // PDF元数据
    };

    explicit ExportManager(QGraphicsScene* scene, QObject* parent = nullptr);

    // 导出到文件
    bool exportToFile(const QString& filePath, const ExportOptions& options);

    // 弹出导出对话框（让用户选择格式和路径）
    void showExportDialog(QWidget* parent = nullptr);

    // 获取支持的格式过滤器字符串
    static QString formatFilter();

signals:
    void exportFinished(const QString& filePath, bool success);
    void exportProgress(int percent);

private:
    bool exportPNG(const QString& path, const ExportOptions& opts);
    bool exportJPG(const QString& path, const ExportOptions& opts);
    bool exportSVG(const QString& path, const ExportOptions& opts);
    bool exportPDF(const QString& path, const ExportOptions& opts);

    QImage renderToImage(const ExportOptions& opts);

    QGraphicsScene* m_scene;
};
