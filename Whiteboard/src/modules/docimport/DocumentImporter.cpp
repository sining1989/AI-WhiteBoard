#include "DocumentImporter.h"
#include <QFileDialog>
#include <QGraphicsPixmapItem>
#include <QGraphicsSimpleTextItem>
#include <QGraphicsRectItem>
#include <QGraphicsProxyWidget>
#include <QWebEngineView>
#include <QMessageBox>
#include <QImageReader>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QDebug>
#include <QProcess>
#include <QApplication>
#include <QDesktopServices>
#include <QUrl>
#include <QFont>
#include <QPen>
#include <QBrush>
#include <QColor>
#include <QProgressDialog>
#include <QTemporaryDir>

static const int PAGE_MARGIN = 40;   // 页面间距（px）
static const int PAGE_COLS   = 2;    // 每行最多显示页数

DocumentImporter::DocumentImporter(QGraphicsScene* scene, QWidget* parent)
    : QObject(parent)
    , m_scene(scene)
    , m_parentWidget(parent)
{
}

void DocumentImporter::openFileDialog()
{
    QString filePath = QFileDialog::getOpenFileName(
        m_parentWidget,
        "打开文件",
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
        "所有支持的文件 (*.pdf *.docx *.doc *.pptx *.ppt *.xlsx *.xls "
        "*.png *.jpg *.jpeg *.bmp *.gif *.tiff *.svg *.webp "
        "*.mp4 *.avi *.mov *.mkv *.wmv *.flv *.webm "
        "*.wb);;"
        "图片文件 (*.png *.jpg *.jpeg *.bmp *.gif *.tiff *.svg *.webp);;"
        "视频文件 (*.mp4 *.avi *.mov *.mkv *.wmv *.flv *.webm);;"
        "PDF 文件 (*.pdf);;"
        "Word 文档 (*.docx *.doc);;"
        "PPT 演示 (*.pptx *.ppt);;"
        "Excel 表格 (*.xlsx *.xls);;"
        "白板文件 (*.wb);;"
        "所有文件 (*.*)");

    if (!filePath.isEmpty())
        importFile(filePath);
}

void DocumentImporter::importFile(const QString& filePath)
{
    if (filePath.isEmpty()) return;

    QFileInfo fi(filePath);
    QString ext = fi.suffix().toLower();

    emit importStarted(fi.fileName());

    // 图片文件直接插入
    static const QStringList imgExts = {"png","jpg","jpeg","bmp","gif","tiff","webp","svg"};
    if (imgExts.contains(ext)) {
        importImage(filePath);
        return;
    }

    // 视频文件：嵌入白板视图（用 WebEngine HTML5 video 播放）
    static const QStringList videoExts = {"mp4","avi","mov","mkv","wmv","flv","webm","mpg","mpeg","m4v"};
    if (videoExts.contains(ext)) {
        importVideo(filePath);
        return;
    }

    // 白板文件：作为图片导入
    if (ext == "wb") {
        importImage(filePath);
        return;
    }

    // PDF 文件
    if (ext == "pdf") {
        importPdf(filePath);
        return;
    }

    // Office 文件
    if (ext == "docx" || ext == "doc" || ext == "pptx" || ext == "ppt"
     || ext == "xlsx" || ext == "xls") {
        importOffice(filePath);
        return;
    }

    // 其他：当图片尝试打开
    importImage(filePath);
}

// ─── 图片直接插入 ──────────────────────────────────────────────
void DocumentImporter::importImage(const QString& filePath)
{
    QPixmap pix(filePath);
    if (pix.isNull()) {
        QImageReader reader(filePath);
        reader.setAutoTransform(true);
        QImage img = reader.read();
        if (!img.isNull()) {
            pix = QPixmap::fromImage(img);
        } else {
            emit importError(QString("无法读取图片：%1").arg(filePath));
            return;
        }
    }

    const int MAX_W = 1200;
    if (pix.width() > MAX_W)
        pix = pix.scaledToWidth(MAX_W, Qt::SmoothTransformation);

    insertPagesIntoScene({pix}, filePath);
    emit importFinished(1);
}

// ─── PDF 导入（使用 pdftoppm.exe 命令行工具渲染）────────────────
void DocumentImporter::importPdf(const QString& filePath)
{
    QList<QPixmap> pages = pdfToPixmapsViaProcess(filePath, 120);

    if (pages.isEmpty()) {
        // pdftoppm 渲染失败，回退到 WebEngine
        qWarning() << "pdftoppm 渲染失败，回退到 WebEngine:" << filePath;
        importPdfViaWebEngine(filePath);
        return;
    }

    insertPagesIntoScene(pages, filePath);
    emit importFinished(pages.size());
}

// ─── 查找 pdftoppm.exe ────────────────────────────────────────
QString DocumentImporter::findPdfToPpm(const QStringList& extraDirs) const
{
    // 搜索候选列表
    QStringList candidates;
    if (!m_pdfToPpmPath.isEmpty()) candidates << m_pdfToPpmPath;
    candidates << extraDirs;
    candidates << "pdftoppm.exe";

    // 搜索 poppler 工具目录（相对于程序路径或常见位置）
    {
        // 程序同目录下的 poppler 工具
        candidates << QCoreApplication::applicationDirPath() + "/pdftoppm.exe";
        // third_party 下预置的 poppler 包
        candidates << QCoreApplication::applicationDirPath() + "/third_party/poppler/poppler-24.08.0/Library/bin/pdftoppm.exe";
    }

    for (const QString& c : candidates) {
        if (QFile::exists(c)) {
            m_pdfToPpmPath = c;
            return c;
        }
        // 尝试系统 PATH
        QString found = QStandardPaths::findExecutable(c);
        if (!found.isEmpty()) {
            m_pdfToPpmPath = found;
            return found;
        }
    }
    return QString();
}

// ─── pdftoppm.exe 渲染 PDF → QPixmap 列表（核心方法）────────────
QList<QPixmap> DocumentImporter::pdfToPixmapsViaProcess(const QString& pdfPath, int dpi) const
{
    QList<QPixmap> pages;

    // 1. 查找 pdftoppm.exe
    QString pdftoppm = findPdfToPpm({});
    if (pdftoppm.isEmpty()) {
        qWarning() << "DocumentImporter: 未找到 pdftoppm.exe";
        return pages;
    }

    // 2. 创建临时目录
    QTemporaryDir tmpDir;
    if (!tmpDir.isValid()) {
        qWarning() << "DocumentImporter: 无法创建临时目录";
        return pages;
    }

    // 3. 调用 pdftoppm 渲染所有页面
    QString outputPrefix = tmpDir.path() + "/page";
    QProcess proc;
    proc.setProgram(pdftoppm);
    // 关键：设置工作目录为 pdftoppm.exe 所在目录，确保能加载同目录的 DLL
    proc.setWorkingDirectory(QFileInfo(pdftoppm).absolutePath());
    QStringList args;
    args << "-r" << QString::number(dpi)     // DPI（必须在输入文件之前）
         << "-png"                           // 输出 PNG
         << pdfPath                          // 输入文件
         << outputPrefix;                    // 输出前缀
    proc.setArguments(args);
    proc.setProcessChannelMode(QProcess::MergedChannels);

    qDebug() << "DocumentImporter: 启动 pdftoppm:" << pdftoppm << args;
    proc.start();

    // 等待完成（最多 60 秒）
    if (!proc.waitForFinished(60000)) {
        qWarning() << "DocumentImporter: pdftoppm 超时";
        proc.kill();
        return pages;
    }

    if (proc.exitCode() != 0) {
        QByteArray err = proc.readAll();
        qWarning() << "DocumentImporter: pdftoppm 退出码" << proc.exitCode()
                   << "错误:" << QString::fromLocal8Bit(err).left(300);
        return pages;
    }

    // 4. 读取渲染结果（命名规则：page-1.png, page-2.png, ...）
    QDir tmpDirObj(tmpDir.path());
    QStringList pngFiles = tmpDirObj.entryList({"page-*.png"}, QDir::Files, QDir::Name);
    for (const QString& f : pngFiles) {
        QPixmap pix(tmpDir.path() + "/" + f);
        if (!pix.isNull()) {
            pages.append(pix);
        }
    }

    qDebug() << "DocumentImporter: pdftoppm 渲染完成" << pages.size()
             << "页，DPI=" << dpi << "，文件:" << pdfPath;
    return pages;
}

// ─── PDF WebEngine 回退渲染 ────────────────────────────────────
void DocumentImporter::importPdfViaWebEngine(const QString& filePath)
{
    QWebEngineView* webView = new QWebEngineView();
    webView->setFixedSize(900, 1200);
    QUrl url = QUrl::fromLocalFile(filePath);
    webView->load(url);

    webView->setStyleSheet(
        "QWebEngineView { border: 2px solid #cccccc; border-radius: 4px; }");

    QGraphicsProxyWidget* proxy = m_scene->addWidget(webView);
    proxy->setFlag(QGraphicsItem::ItemIsMovable, true);
    proxy->setFlag(QGraphicsItem::ItemIsSelectable, true);
    proxy->setZValue(1.0);

    QRectF used = m_scene->itemsBoundingRect();
    if (used.isNull()) {
        proxy->setPos(100, 100);
    } else {
        proxy->setPos(used.right() + PAGE_MARGIN * 2, 100);
    }

    m_scene->setSceneRect(m_scene->itemsBoundingRect().adjusted(-100, -100, 100, 100));
    emit importFinished(1);
}

// ─── Office 文件：LibreOffice 转 PDF 再渲染 ───────────────────
void DocumentImporter::importOffice(const QString& filePath)
{
    m_libreOfficePath = findTool({
        "soffice",
        "C:/Program Files/LibreOffice/program/soffice.exe",
        "C:/Program Files (x86)/LibreOffice/program/soffice.exe"
    });

    if (m_libreOfficePath.isEmpty()) {
        importPdfViaWebEngine(filePath);
        QMessageBox::information(m_parentWidget, "提示",
            "已在白板中嵌入文档视图。\n\n"
            "安装 LibreOffice 可获得更好的转换效果：\n"
            "https://www.libreoffice.org/download/");
        return;
    }

    QTemporaryDir tmpDir;
    if (!tmpDir.isValid()) {
        emit importError("无法创建临时目录");
        return;
    }

    QProgressDialog progress("正在转换文档...", "取消", 0, 0, m_parentWidget);
    progress.setWindowModality(Qt::WindowModal);
    progress.show();
    QApplication::processEvents();

    QProcess proc;
    QStringList args;
    args << "--headless" << "--convert-to" << "pdf"
         << "--outdir" << tmpDir.path() << filePath;
    proc.start(m_libreOfficePath, args);
    if (!proc.waitForFinished(60000)) {
        progress.close();
        emit importError("LibreOffice 转换超时");
        return;
    }
    progress.close();

    QFileInfo fi(filePath);
    QString pdfPath = tmpDir.path() + "/" + fi.completeBaseName() + ".pdf";
    if (!QFile::exists(pdfPath)) {
        emit importError("LibreOffice 未生成 PDF 文件");
        return;
    }

    // 使用 pdftoppm.exe 渲染转换后的 PDF
    QList<QPixmap> pages = pdfToPixmapsViaProcess(pdfPath, 120);
    if (pages.isEmpty()) {
        importPdfViaWebEngine(pdfPath);
        return;
    }
    insertPagesIntoScene(pages, filePath);
    emit importFinished(pages.size());
}

// ─── 将图片页面插入白板场景 ────────────────────────────────────
void DocumentImporter::insertPagesIntoScene(const QList<QPixmap>& pages,
                                             const QString& sourceFile)
{
    if (pages.isEmpty()) return;

    QRectF used = m_scene->itemsBoundingRect();
    qreal startX = used.isNull() ? 100.0 : used.right() + PAGE_MARGIN * 2;
    qreal startY = 100.0;

    const int LIMIT_W = 900;
    qreal x = startX;
    qreal y = startY;
    int col = 0;
    qreal rowHeight = 0;

    QFileInfo fi(sourceFile);
    QString baseName = fi.completeBaseName();

    for (int i = 0; i < pages.size(); ++i) {
        QPixmap pix = pages[i];
        if (pix.width() > LIMIT_W)
            pix = pix.scaledToWidth(LIMIT_W, Qt::SmoothTransformation);

        // 阴影
        QGraphicsRectItem* shadow = new QGraphicsRectItem(
            QRectF(x + 4, y + 4, pix.width(), pix.height()));
        shadow->setBrush(QColor(0, 0, 0, 35));
        shadow->setPen(Qt::NoPen);
        shadow->setZValue(0.9);
        m_scene->addItem(shadow);

        // 图片
        QGraphicsPixmapItem* item = new QGraphicsPixmapItem(pix);
        item->setPos(x, y);
        item->setFlag(QGraphicsItem::ItemIsMovable, true);
        item->setFlag(QGraphicsItem::ItemIsSelectable, true);
        item->setTransformationMode(Qt::SmoothTransformation);
        item->setZValue(1.0);
        m_scene->addItem(item);

        // 页码
        if (pages.size() > 1) {
            QGraphicsSimpleTextItem* label = new QGraphicsSimpleTextItem(
                QString("%1 · 第 %2/%3 页").arg(baseName).arg(i + 1).arg(pages.size()));
            label->setPos(x, y + pix.height() + 3);
            label->setBrush(QColor(100, 100, 120));
            QFont f; f.setPointSize(8); label->setFont(f);
            m_scene->addItem(label);
        }

        rowHeight = qMax(rowHeight, (qreal)pix.height());
        col++;
        if (col >= PAGE_COLS) {
            col = 0;
            x = startX;
            y += rowHeight + PAGE_MARGIN * 3;
            rowHeight = 0;
        } else {
            x += pix.width() + PAGE_MARGIN;
        }

        emit progressChanged(i + 1, pages.size());
    }

    m_scene->setSceneRect(m_scene->itemsBoundingRect().adjusted(-100, -100, 200, 200));
}

// ─── 工具路径查找 ─────────────────────────────────────────────
QString DocumentImporter::findTool(const QStringList& candidates) const
{
    for (const QString& candidate : candidates) {
        if (QFile::exists(candidate)) return candidate;
        QString found = QStandardPaths::findExecutable(candidate);
        if (!found.isEmpty()) return found;
    }
    return QString();
}

// ─── 视频文件：嵌入 WebEngine HTML5 视频播放器 ──────────────────
void DocumentImporter::importVideo(const QString& filePath)
{
    QFileInfo fi(filePath);
    QString localUrl = QUrl::fromLocalFile(filePath).toString();

    QString html = QString(R"HTML(
<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<style>
  * { margin:0; padding:0; box-sizing:border-box; }
  body { background:#111; display:flex; flex-direction:column;
         align-items:center; justify-content:center; height:100vh; }
  .title { color:#ccc; font-family:sans-serif; font-size:13px;
           padding:6px 0 4px; max-width:760px; overflow:hidden;
           text-overflow:ellipsis; white-space:nowrap; }
  video { max-width:760px; max-height:460px; border-radius:6px;
          box-shadow:0 4px 18px rgba(0,0,0,0.6);
          background:#000; outline:none; }
</style>
</head>
<body>
  <div class="title">%1</div>
  <video controls autoplay>
    <source src="%2">
    您的浏览器不支持 HTML5 视频播放。
  </video>
</body>
</html>
)HTML").arg(fi.fileName().toHtmlEscaped(), localUrl);

    QWebEngineView* webView = new QWebEngineView();
    webView->setFixedSize(800, 520);
    webView->setHtml(html, QUrl::fromLocalFile(filePath));
    webView->setStyleSheet(
        "QWebEngineView { border: 2px solid #555; border-radius: 8px; background: #111; }");

    QGraphicsProxyWidget* proxy = m_scene->addWidget(webView);
    proxy->setFlag(QGraphicsItem::ItemIsMovable, true);
    proxy->setFlag(QGraphicsItem::ItemIsSelectable, true);
    proxy->setZValue(1.0);

    QRectF used = m_scene->itemsBoundingRect();
    proxy->setPos(used.isNull() ? QPointF(100, 100)
                                : QPointF(used.right() + PAGE_MARGIN * 2, 100));

    m_scene->setSceneRect(m_scene->itemsBoundingRect().adjusted(-100, -100, 100, 100));
    emit importFinished(1);
}

// ─── 获取文档页面（用于 DocumentViewWidget）────────────────────────
QList<QPixmap> DocumentImporter::getDocumentPages(const QString& filePath)
{
    if (filePath.isEmpty()) return {};

    QFileInfo fi(filePath);
    QString ext = fi.suffix().toLower();

    // 图片文件：直接返回单页
    static const QStringList imgExts = {"png", "jpg", "jpeg", "bmp", "gif", "tiff", "webp", "svg"};
    if (imgExts.contains(ext)) {
        QPixmap pix(filePath);
        if (pix.isNull()) {
            QImageReader reader(filePath);
            reader.setAutoTransform(true);
            QImage img = reader.read();
            if (!img.isNull()) {
                pix = QPixmap::fromImage(img);
            }
        }
        const int MAX_W = 1200;
        if (!pix.isNull() && pix.width() > MAX_W) {
            pix = pix.scaledToWidth(MAX_W, Qt::SmoothTransformation);
        }
        return {pix};
    }

    // PDF 文件：使用 pdftoppm.exe 渲染（更高 DPI 用于查看）
    if (ext == "pdf") {
        return pdfToPixmapsViaProcess(filePath, 150);
    }

    // Office 文件：先转 PDF，再用 poppler 库渲染
    if (ext == "docx" || ext == "doc" || ext == "pptx" || ext == "ppt"
        || ext == "xlsx" || ext == "xls") {
        QString loPath = findTool({
            "soffice",
            "C:/Program Files/LibreOffice/program/soffice.exe",
            "C:/Program Files (x86)/LibreOffice/program/soffice.exe"
        });

        if (!loPath.isEmpty()) {
            QTemporaryDir tmpDir;
            if (tmpDir.isValid()) {
                QProcess proc;
                QStringList args;
                args << "--headless" << "--convert-to" << "pdf"
                     << "--outdir" << tmpDir.path() << filePath;
                proc.start(loPath, args);
                if (proc.waitForFinished(60000)) {
                    QString pdfPath = tmpDir.path() + "/" + fi.completeBaseName() + ".pdf";
                    if (QFile::exists(pdfPath)) {
                        return pdfToPixmapsViaProcess(pdfPath, 150);
                    }
                }
            }
        }
    }

    // 不支持的格式或转换失败：尝试作为图片返回
    QPixmap pix(filePath);
    if (!pix.isNull()) {
        return {pix};
    }

    return {};
}
