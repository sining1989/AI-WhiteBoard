#include "ScreenshotTool.h"
#include "core/WhiteboardScene.h"
#include "modules/layers/LayerManager.h"
#include "modules/layers/LayerItem.h"
#include <QApplication>
#include <QScreen>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QFileDialog>
#include <QClipboard>
#include <QGraphicsPixmapItem>
#include <QMessageBox>
#include <QCursor>
#include <QDateTime>
#include <QStandardPaths>
#include <QPointer>
#include <QCloseEvent>

// ============================================================
// ScreenshotOverlay - 全屏半透明选区覆盖层
// ============================================================
ScreenshotOverlay::ScreenshotOverlay(const QPixmap& screen, QWidget* parent)
    : QWidget(parent, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool)
    , m_screen(screen)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_DeleteOnClose);  // 关闭时自动删除
    setCursor(Qt::CrossCursor);
    setFixedSize(screen.size());

    // 全屏显示
    move(0, 0);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
}

void ScreenshotOverlay::paintEvent(QPaintEvent*)
{
    QPainter p(this);

    // 1. 绘制屏幕截图（底图）
    p.drawPixmap(0, 0, m_screen);

    // 2. 半透明遮罩（整个屏幕）
    p.fillRect(rect(), QColor(0, 0, 0, 100));

    // 3. 如果正在选区，挖出透明孔（显示原始截图）
    if (m_selecting || (m_startPos != m_currentPos)) {
        QRect sel = QRect(m_startPos, m_currentPos).normalized();
        if (sel.width() > 2 && sel.height() > 2) {
            // 选区内显示清晰原图（挖孔效果）
            p.drawPixmap(sel, m_screen, sel);

            // 选区边框
            QPen borderPen(QColor(66, 133, 244), 2.0);
            p.setPen(borderPen);
            p.drawRect(sel);

            // 选区四角手柄
            QPen handlePen(QColor(66, 133, 244), 3.0);
            p.setPen(handlePen);
            int hs = 10;
            // 四个角
            p.drawLine(sel.topLeft(),     sel.topLeft()     + QPoint(hs, 0));
            p.drawLine(sel.topLeft(),     sel.topLeft()     + QPoint(0, hs));
            p.drawLine(sel.topRight(),    sel.topRight()    + QPoint(-hs, 0));
            p.drawLine(sel.topRight(),    sel.topRight()    + QPoint(0, hs));
            p.drawLine(sel.bottomLeft(),  sel.bottomLeft()  + QPoint(hs, 0));
            p.drawLine(sel.bottomLeft(),  sel.bottomLeft()  + QPoint(0, -hs));
            p.drawLine(sel.bottomRight(), sel.bottomRight() + QPoint(-hs, 0));
            p.drawLine(sel.bottomRight(), sel.bottomRight() + QPoint(0, -hs));

            // 尺寸标注
            QString sizeStr = QString("%1 x %2").arg(sel.width()).arg(sel.height());
            QFont font("Microsoft YaHei", 9);
            p.setFont(font);
            QRect labelRect(sel.left(), sel.top() - 22, 120, 18);
            if (labelRect.top() < 4) labelRect.moveTop(sel.bottom() + 4);
            p.fillRect(labelRect, QColor(66, 133, 244, 220));
            p.setPen(Qt::white);
            p.drawText(labelRect, Qt::AlignCenter, sizeStr);
        }
    }

    // 4. 顶部提示文字
    if (!m_selecting) {
        p.setPen(Qt::white);
        QFont hintFont("Microsoft YaHei", 12);
        p.setFont(hintFont);
        p.drawText(rect(), Qt::AlignTop | Qt::AlignHCenter | Qt::TextWordWrap,
                   "\n拖拽选取截图区域  |  ESC 取消");
    }
}

void ScreenshotOverlay::mousePressEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton) {
        m_selecting = true;
        m_startPos  = e->pos();
        m_currentPos = e->pos();
        update();
    }
}

void ScreenshotOverlay::mouseMoveEvent(QMouseEvent* e)
{
    if (m_selecting) {
        m_currentPos = e->pos();
        update();
    }
}

void ScreenshotOverlay::mouseReleaseEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton && m_selecting) {
        m_selecting = false;
        QRect sel = QRect(m_startPos, e->pos()).normalized();
        // 先隐藏，再发信号（避免截图包含覆盖层自身）
        hide();
        if (sel.width() > 5 && sel.height() > 5) {
            emit regionSelected(sel);
        } else {
            emit cancelled();
        }
        // 用 deleteLater 代替直接 delete，避免在事件处理期间析构
        deleteLater();
    }
}

void ScreenshotOverlay::keyPressEvent(QKeyEvent* e)
{
    if (e->key() == Qt::Key_Escape) {
        hide();
        emit cancelled();
        deleteLater();
    }
}

// ============================================================
// ScreenshotPreview - 截图预览与操作窗口
// ============================================================
ScreenshotPreview::ScreenshotPreview(const QPixmap& shot, QWidget* parent)
    : QWidget(parent, Qt::Window | Qt::WindowStaysOnTopHint)
    , m_shot(shot)
{
    setWindowTitle("截图预览");
    setWindowFlags(windowFlags() & ~Qt::WindowMaximizeButtonHint);
    // 使用 WA_DeleteOnClose，由 Qt 在窗口关闭后自动安全销毁对象
    // 配合 QPointer 使用，外部 lambda 不会使用已销毁的指针
    setAttribute(Qt::WA_DeleteOnClose, true);
    setupUI(shot);
}

void ScreenshotPreview::setupUI(const QPixmap& shot)
{
    QVBoxLayout* vl = new QVBoxLayout(this);
    vl->setSpacing(8);
    vl->setContentsMargins(12, 12, 12, 12);

    // 预览图
    QLabel* preview = new QLabel(this);
    // 限制预览图最大尺寸
    QPixmap scaled = shot.scaled(QSize(800, 600), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    preview->setPixmap(scaled);
    preview->setAlignment(Qt::AlignCenter);
    preview->setStyleSheet("border: 1px solid #ddd; background: #f5f5f5;");
    vl->addWidget(preview);

    // 尺寸信息
    QLabel* info = new QLabel(QString("尺寸: %1 x %2 px").arg(shot.width()).arg(shot.height()), this);
    info->setStyleSheet("color: #666; font-size: 11px;");
    vl->addWidget(info);

    // 操作按钮
    QHBoxLayout* btnLayout = new QHBoxLayout();
    btnLayout->setSpacing(8);

    auto makeBtn = [&](const QString& text, const QString& style) -> QPushButton* {
        QPushButton* btn = new QPushButton(text, this);
        btn->setFixedHeight(32);
        btn->setStyleSheet(style);
        return btn;
    };

    QString primaryStyle = "QPushButton { background: #4285f4; color: white; border: none; "
                           "border-radius: 4px; padding: 6px 16px; font-weight: bold; } "
                           "QPushButton:hover { background: #3574e2; } "
                           "QPushButton:pressed { background: #2c63c7; }";
    QString secondaryStyle = "QPushButton { background: #f5f5f5; color: #333; border: 1px solid #ddd; "
                             "border-radius: 4px; padding: 6px 16px; } "
                             "QPushButton:hover { background: #e8f0fe; border-color: #4285f4; color: #4285f4; }";

    QPushButton* saveBtn   = makeBtn("💾 保存图片", primaryStyle);
    QPushButton* copyBtn   = makeBtn("📋 复制到剪贴板", secondaryStyle);
    QPushButton* insertBtn = makeBtn("📌 插入到白板", secondaryStyle);
    QPushButton* closeBtn  = makeBtn("✕ 关闭", secondaryStyle);

    // 使用 Qt::UniqueConnection 避免重复连接导致重复信号
    connect(saveBtn, &QPushButton::clicked, this, [this]() {
        emit saveRequested(m_shot);
    }, Qt::UniqueConnection);
    connect(copyBtn, &QPushButton::clicked, this, [this]() {
        emit copyRequested(m_shot);
    }, Qt::UniqueConnection);
    connect(insertBtn, &QPushButton::clicked, this, [this]() {
        emit insertToWhiteboardRequested(m_shot);
        close();  // 触发 closeEvent → WA_DeleteOnClose 安全销毁
    }, Qt::UniqueConnection);
    connect(closeBtn, &QPushButton::clicked, this, [this]() {
        close();  // WA_DeleteOnClose 负责销毁，不需要手动 deleteLater
    }, Qt::UniqueConnection);

    btnLayout->addWidget(saveBtn);
    btnLayout->addWidget(copyBtn);
    btnLayout->addWidget(insertBtn);
    btnLayout->addStretch();
    btnLayout->addWidget(closeBtn);
    vl->addLayout(btnLayout);

    adjustSize();
}

void ScreenshotPreview::closeEvent(QCloseEvent* event)
{
    // WA_DeleteOnClose = true，Qt 会在 close() 后安全销毁对象
    // 无需手动 deleteLater，直接 accept 即可
    event->accept();
}

// ============================================================
// ScreenshotTool - 主控制器
// ============================================================
ScreenshotTool::ScreenshotTool(WhiteboardScene* scene, QObject* parent)
    : QObject(parent)
    , m_scene(scene)
{
}

void ScreenshotTool::startCapture()
{
    // 如果上一个覆盖层还在，先清理
    if (m_overlay) {
        m_overlay->disconnect();
        m_overlay->close();
        m_overlay = nullptr;
    }

    // 延迟 200ms 截屏（等待工具窗口隐藏）
    QTimer::singleShot(200, this, [this]() {
        // 截取全屏
        QScreen* screen = QApplication::primaryScreen();
        if (!screen) return;
        m_fullScreen = screen->grabWindow(0);

        // 显示覆盖层（WA_DeleteOnClose 将由覆盖层自己的 deleteLater 处理）
        m_overlay = new ScreenshotOverlay(m_fullScreen);

        // 使用 QPointer 保护 overlay 指针（overlay 可能在信号触发前已被销毁）
        QPointer<ScreenshotOverlay> safeOverlay = m_overlay;

        connect(m_overlay, &ScreenshotOverlay::regionSelected,
                this, [this, safeOverlay](const QRect& region) {
                    // overlay 已经在 mouseReleaseEvent 中调用了 deleteLater
                    // 这里只需清空指针
                    if (safeOverlay) {
                        // overlay 会在事件循环中被删除，这里只清空原始指针
                    }
                    m_overlay = nullptr;
                    onRegionSelected(region);
                });

        connect(m_overlay, &ScreenshotOverlay::cancelled, this, [this]() {
            m_overlay = nullptr;
        });

        m_overlay->showFullScreen();
        m_overlay->activateWindow();
        m_overlay->setFocus();
    });
}

void ScreenshotTool::onRegionSelected(const QRect& region)
{
    // overlay 已经在 startCapture 的 lambda 中将 m_overlay 置 nullptr
    // 此处无需再操作 m_overlay

    if (m_fullScreen.isNull() || !region.isValid()) return;

    // 裁剪选区
    QPixmap shot = m_fullScreen.copy(region);
    emit screenshotTaken(shot);

    // 弹出预览窗口（WA_DeleteOnClose，关闭后自动释放）
    ScreenshotPreview* preview = new ScreenshotPreview(shot);

    // 保存功能：用 QPointer 防止 preview 被销毁后 lambda 仍被调用
    QPointer<ScreenshotPreview> safePreview = preview;

    connect(preview, &ScreenshotPreview::saveRequested, this, [safePreview](const QPixmap& p) {
        if (!safePreview) return;  // 窗口已关闭，忽略
        QString defaultName = QString("截图_%1.png")
            .arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
        QString path = QFileDialog::getSaveFileName(
            nullptr, "保存截图", defaultName,
            "PNG 图片 (*.png);;JPG 图片 (*.jpg);;所有文件 (*.*)");
        if (!path.isEmpty()) {
            p.save(path);
        }
    });

    connect(preview, &ScreenshotPreview::copyRequested, this, [safePreview](const QPixmap& p) {
        if (!safePreview) return;
        QApplication::clipboard()->setPixmap(p);
    });

    // 插入到白板
    connect(preview, &ScreenshotPreview::insertToWhiteboardRequested,
            this, [this, safePreview](const QPixmap& p) {
        if (!safePreview) return;
        if (!m_scene) return;

        auto* item = new QGraphicsPixmapItem(p);
        // 放置到场景中心
        qreal cx = m_scene->width()  / 2.0;
        qreal cy = m_scene->height() / 2.0;
        item->setPos(cx - p.width() / 2.0, cy - p.height() / 2.0);
        item->setFlag(QGraphicsItem::ItemIsSelectable, true);
        item->setFlag(QGraphicsItem::ItemIsMovable, true);

        LayerManager* lm = m_scene->layerManager();
        LayerItem* drawLayer = lm ? lm->getLayer(LayerManager::DrawingLayer) : nullptr;
        if (drawLayer) {
            item->setParentItem(drawLayer);
        } else {
            m_scene->addItem(item);
        }
        // 通知 MainWindow 切换回白板视图
        emit insertedToWhiteboard();
        // preview 已通过 deleteLater 在 insertBtn clicked 里销毁，这里不需要再操作
    });

    preview->show();
    preview->raise();
    preview->activateWindow();
}

// 网页截图预览：直接显示已合并的网页+标注截图
void ScreenshotTool::showWebpagePreview(const QPixmap& combinedPixmap)
{
    if (combinedPixmap.isNull()) return;

    // 使用与普通截图相同的预览窗口样式
    ScreenshotPreview* preview = new ScreenshotPreview(combinedPixmap);

    // 保存功能
    QPointer<ScreenshotPreview> safePreview = preview;
    connect(preview, &ScreenshotPreview::saveRequested, this, [safePreview](const QPixmap& p) {
        if (!safePreview) return;
        QString defaultName = QString("网页截图_%1.png")
            .arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
        QString path = QFileDialog::getSaveFileName(
            nullptr, "保存截图", defaultName,
            "PNG 图片 (*.png);;JPG 图片 (*.jpg);;所有文件 (*.*)");
        if (!path.isEmpty()) {
            p.save(path);
        }
    });

    // 复制功能
    connect(preview, &ScreenshotPreview::copyRequested, this, [safePreview](const QPixmap& p) {
        if (!safePreview) return;
        QApplication::clipboard()->setPixmap(p);
    });

    // 插入白板功能：网页截图也支持插入白板，并返回白板视图
    connect(preview, &ScreenshotPreview::insertToWhiteboardRequested,
            this, [this, safePreview](const QPixmap& p) {
        if (!safePreview) return;
        if (!m_scene) return;

        auto* item = new QGraphicsPixmapItem(p);
        qreal cx = m_scene->width()  / 2.0;
        qreal cy = m_scene->height() / 2.0;
        item->setPos(cx - p.width() / 2.0, cy - p.height() / 2.0);
        item->setFlag(QGraphicsItem::ItemIsSelectable, true);
        item->setFlag(QGraphicsItem::ItemIsMovable, true);

        LayerManager* lm = m_scene->layerManager();
        LayerItem* drawLayer = lm ? lm->getLayer(LayerManager::DrawingLayer) : nullptr;
        if (drawLayer) {
            item->setParentItem(drawLayer);
        } else {
            m_scene->addItem(item);
        }
        // 通知 MainWindow 切换回白板视图
        emit insertedToWhiteboard();
    });

    preview->show();
    preview->raise();
    preview->activateWindow();
}



