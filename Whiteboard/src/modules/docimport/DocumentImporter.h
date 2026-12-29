#pragma once
#include <QObject>
#include <QString>
#include <QList>
#include <QPixmap>
#include <QGraphicsScene>

// ============================================================
// DocumentImporter - 将 PDF/PPT/Word 文件内容渲染为图片，
// 然后作为 QGraphicsPixmapItem 插入白板场景
//
// 支持：
//   PDF   - 使用 pdftoppm.exe 命令行工具渲染（QProcess，无需链接库）
//   DOCX  - 使用 LibreOffice 命令行转 PDF，再转图片
//   PPTX  - 同上
//   PNG/JPG/BMP/SVG - 直接作为图片插入
//
// 若外部工具不可用，回退到 WebEngine 显示
// ============================================================
class DocumentImporter : public QObject
{
    Q_OBJECT
public:
    explicit DocumentImporter(QGraphicsScene* scene, QWidget* parent = nullptr);

    // 打开文件对话框，让用户选择文件
    void openFileDialog();

    // 直接导入指定文件
    void importFile(const QString& filePath);

    // 获取文档页面（用于 DocumentViewWidget 显示）
    // 返回页面图像列表，空表示不支持或失败
    QList<QPixmap> getDocumentPages(const QString& filePath);

signals:
    void importStarted(const QString& fileName);
    void importFinished(int pageCount);
    void importError(const QString& errorMsg);
    void progressChanged(int current, int total);

private:
    // 各类型文件的导入实现
    void importImage(const QString& filePath);
    void importVideo(const QString& filePath);    // 视频嵌入 WebEngine 播放
    void importPdf(const QString& filePath);
    void importPdfViaWebEngine(const QString& filePath);
    void importOffice(const QString& filePath);   // DOCX/PPTX/XLSX

    // 将图片页面插入白板场景（自动布局）
    void insertPagesIntoScene(const QList<QPixmap>& pages,
                              const QString& sourceFile);

    // 使用 pdftoppm.exe 渲染 PDF 为图片列表（QProcess 调用）
    QList<QPixmap> pdfToPixmapsViaProcess(const QString& pdfPath, int dpi = 120) const;

    // 查找 pdftoppm.exe 路径
    QString findPdfToPpm(const QStringList& extraDirs) const;

    QGraphicsScene* m_scene;
    QWidget*        m_parentWidget;

    // LibreOffice 路径缓存（Office 转换仍需外部进程）
    QString m_libreOfficePath;
    // pdftoppm.exe 路径缓存
    mutable QString m_pdfToPpmPath;

    QString findTool(const QStringList& candidates) const;
};
