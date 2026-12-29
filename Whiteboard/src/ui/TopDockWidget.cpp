#include "TopDockWidget.h"
#include <QMouseEvent>
#include <QPropertyAnimation>
#include <QHBoxLayout>
#include <QLabel>
#include <QApplication>
#include <QScreen>
#include <QTimer>
#include <QDebug>

TopDockWidget::TopDockWidget(QWidget* parent)
    : QWidget(parent)
    , m_isDragging(false)
    , m_snapMargin(15)
    , m_content(nullptr)
{
    // 悬浮窗口标志：始终在最前
    setWindowFlags(Qt::FramelessWindowHint | Qt::Tool | Qt::WindowStaysOnTopHint);
    setAttribute(Qt::WA_TranslucentBackground, false);

    // 默认大小
    setFixedHeight(50);
    setMinimumWidth(32);
    setMaximumWidth(900);

    // 明亮风格样式
    setStyleSheet(R"(
        QWidget {
            background: rgba(255, 255, 255, 250);
            border-radius: 12px;
            border: 1px solid rgba(200, 200, 200, 180);
        }
    )");

    // 拖拽手柄（左侧）
    QWidget* dragHandle = new QWidget(this);
    dragHandle->setFixedWidth(32);
    dragHandle->setMouseTracking(true);
    dragHandle->setStyleSheet(R"(
        QWidget {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                stop:0 rgba(66, 133, 244, 0.35),
                stop:1 rgba(66, 133, 244, 0.15));
            border-top-left-radius: 11px;
            border-bottom-left-radius: 11px;
        }
    )");

    // 拖拽图标
    QLabel* gripLabel = new QLabel(dragHandle);
    gripLabel->setText("☰");
    gripLabel->setAlignment(Qt::AlignCenter);
    gripLabel->setStyleSheet("background: transparent; color: rgba(66, 133, 244, 0.8); font-size: 14px; font-weight: bold;");
    gripLabel->setFixedSize(32, 50);
    gripLabel->setCursor(Qt::SizeAllCursor);

    // 内容区域
    m_content = new QWidget(this);
    m_content->setStyleSheet("background: transparent;");

    // 水平布局
    QHBoxLayout* mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);
    mainLayout->addWidget(dragHandle);
    mainLayout->addWidget(m_content);
    setLayout(mainLayout);

    // 初始位置：顶部居中
    if (parent) {
        QTimer::singleShot(0, this, [this, parent]() {
            move((parent->width() - width()) / 2, 20);
        });
    }
}

TopDockWidget::~TopDockWidget()
{
}

void TopDockWidget::setContent(QWidget* content)
{
    if (m_content) {
        // 移除旧内容
        QLayout* oldLayout = m_content->layout();
        if (oldLayout) {
            QLayoutItem* item;
            while ((item = oldLayout->takeAt(0)) != nullptr) {
                delete item->widget();
                delete item;
            }
        }
    }

    if (content) {
        QHBoxLayout* layout = new QHBoxLayout(m_content);
        layout->setContentsMargins(8, 4, 8, 4);
        layout->setSpacing(12);
        layout->addWidget(content);
        m_content->setLayout(layout);
    }
}

void TopDockWidget::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        m_isDragging = true;
        m_dragStartPos = event->globalPos();
        m_windowStartPos = pos();
        event->accept();
    } else {
        QWidget::mousePressEvent(event);
    }
}

void TopDockWidget::mouseMoveEvent(QMouseEvent* event)
{
    if (m_isDragging && (event->buttons() & Qt::LeftButton)) {
        QPoint delta = event->globalPos() - m_dragStartPos;
        QPoint newPos = m_windowStartPos + delta;

        // 边缘吸附
        QRect screenRect = QApplication::primaryScreen()->geometry();
        bool snapped = false;

        // 左侧吸附
        if (qAbs(newPos.x()) < m_snapMargin) {
            newPos.setX(0);
            snapped = true;
        }
        // 右侧吸附
        else if (qAbs(newPos.x() + width() - screenRect.width()) < m_snapMargin) {
            newPos.setX(screenRect.width() - width());
            snapped = true;
        }

        // 顶部吸附
        if (qAbs(newPos.y()) < m_snapMargin) {
            newPos.setY(0);
            snapped = true;
        }
        // 底部吸附
        else if (qAbs(newPos.y() + height() - screenRect.height()) < m_snapMargin) {
            newPos.setY(screenRect.height() - height());
            snapped = true;
        }

        move(newPos);
        emit snapedToEdge(snapped);
        event->accept();
    } else {
        QWidget::mouseMoveEvent(event);
    }
}

void TopDockWidget::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        m_isDragging = false;
        checkEdgeSnap();
        event->accept();
    } else {
        QWidget::mouseReleaseEvent(event);
    }
}

void TopDockWidget::checkEdgeSnap()
{
    QPoint currentPos = pos();
    QRect screenRect = QApplication::primaryScreen()->geometry();
    bool snapped = false;

    if (qAbs(currentPos.x()) < m_snapMargin) {
        move(0, currentPos.y());
        snapped = true;
    }
    else if (qAbs(currentPos.x() + width() - screenRect.width()) < m_snapMargin) {
        move(screenRect.width() - width(), currentPos.y());
        snapped = true;
    }

    if (qAbs(currentPos.y()) < m_snapMargin) {
        move(currentPos.x(), 0);
        snapped = true;
    }
    else if (qAbs(currentPos.y() + height() - screenRect.height()) < m_snapMargin) {
        move(currentPos.x(), screenRect.height() - height());
        snapped = true;
    }

    emit snapedToEdge(snapped);
}
