#include "LayerPanel.h"
#include "modules/layers/LayerManager.h"
#include "modules/layers/LayerItem.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QCheckBox>
#include <QSlider>
#include <QLabel>
#include <QPushButton>
#include <QGroupBox>
#include <QFrame>

LayerPanel::LayerPanel(LayerManager* mgr, QWidget* parent)
    : QWidget(parent)
    , m_layerManager(mgr)
{
    setupUI();

    // 连接图层变化信号，定时更新统计
    if (m_layerManager) {
        connect(m_layerManager, &LayerManager::layerChanged,
                this, &LayerPanel::refreshLayerStats);
    }
}

void LayerPanel::setupUI()
{
    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(4);
    setMinimumWidth(200);

    QLabel* title = new QLabel("图层管理");
    title->setStyleSheet("color: #eee; font-weight: bold; font-size: 12px; padding: 4px;");
    layout->addWidget(title);

    // 四层（从上到下显示，Z顺序相反）
    struct LayerInfo { int idx; QString name; QString icon; };
    QList<LayerInfo> layers = {
        { LayerManager::ToolLayer,       "工具层",   "⚙" },
        { LayerManager::TextLayer,       "文字层",   "T" },
        { LayerManager::DrawingLayer,    "绘图层",   "✏" },
        { LayerManager::BackgroundLayer, "背景层",   "🖼" },
    };

    for (const auto& li : layers) {
        auto* frame = new QFrame(this);
        frame->setStyleSheet(
            "QFrame { background: #3a3a3a; border: 1px solid #555; "
            "border-radius: 4px; margin: 1px; }");
        buildLayerRow(frame, li.idx, li.name, li.icon);
        layout->addWidget(frame);
    }

    // 添加刷新按钮
    auto* refreshBtn = new QPushButton("🔄 刷新统计", this);
    refreshBtn->setFixedHeight(28);
    refreshBtn->setStyleSheet(
        "QPushButton { background: #4a4a4a; border: 1px solid #666; "
        "border-radius: 4px; color: #ccc; font-size: 11px; }"
        "QPushButton:hover { background: #5a5a5a; color: white; }");
    connect(refreshBtn, &QPushButton::clicked, this, &LayerPanel::refreshLayerStats);
    layout->addWidget(refreshBtn);

    layout->addStretch();

    // 初始化统计
    refreshLayerStats();
}

void LayerPanel::buildLayerRow(QWidget* container,
                                int layerIndex,
                                const QString& name,
                                const QString& icon)
{
    // 使用垂直布局作为容器主布局，避免二次 delete 问题
    auto* vbox = new QVBoxLayout(container);
    vbox->setContentsMargins(6, 4, 6, 4);
    vbox->setSpacing(2);

    // 第一行：图标 + 名称 + 控制按钮
    auto* hbox = new QHBoxLayout();

    // 图层图标和名称
    QLabel* iconLabel = new QLabel(icon, container);
    iconLabel->setStyleSheet("color: #aaa; font-size: 14px;");
    hbox->addWidget(iconLabel);

    QLabel* nameLabel = new QLabel(name, container);
    nameLabel->setStyleSheet("color: #ccc; font-size: 11px;");
    hbox->addWidget(nameLabel, 1);

    // 内容数量标签
    QLabel* countLabel = new QLabel("0项", container);
    countLabel->setObjectName(QString("count_%1").arg(layerIndex));
    countLabel->setStyleSheet("color: #888; font-size: 9px;");
    hbox->addWidget(countLabel);

    // 可见性切换（眼睛按钮）
    auto* visBtn = new QPushButton("👁", container);
    visBtn->setFixedSize(24, 24);
    visBtn->setCheckable(true);
    visBtn->setChecked(true);
    visBtn->setObjectName(QString("vis_%1").arg(layerIndex));
    visBtn->setStyleSheet(
        "QPushButton { background: transparent; border: none; color: #aaa; font-size: 12px; }"
        "QPushButton:checked { color: #4ec; }"
        "QPushButton:hover { color: white; }");
    connect(visBtn, &QPushButton::toggled,
            [this, layerIndex](bool checked) {
        onLayerVisibilityChanged(layerIndex, checked);
    });
    hbox->addWidget(visBtn);

    // 锁定按钮
    auto* lockBtn = new QPushButton("🔓", container);
    lockBtn->setFixedSize(24, 24);
    lockBtn->setCheckable(true);
    lockBtn->setObjectName(QString("lock_%1").arg(layerIndex));
    lockBtn->setStyleSheet(
        "QPushButton { background: transparent; border: none; color: #aaa; font-size: 12px; }"
        "QPushButton:checked { color: #fa0; }"
        "QPushButton:hover { color: white; }");
    connect(lockBtn, &QPushButton::toggled,
            [this, layerIndex, lockBtn](bool locked) {
        lockBtn->setText(locked ? "🔒" : "🔓");
        onLayerLockedChanged(layerIndex, locked);
    });
    hbox->addWidget(lockBtn);

    vbox->addLayout(hbox);

    // 第二行：透明度控制
    auto* opacityRow = new QHBoxLayout();
    QLabel* opLbl = new QLabel("透明度:", container);
    opLbl->setStyleSheet("color: #888; font-size: 9px;");
    auto* opSlider = new QSlider(Qt::Horizontal, container);
    opSlider->setRange(0, 100);
    opSlider->setValue(100);
    opSlider->setFixedHeight(14);
    opSlider->setObjectName(QString("opacity_%1").arg(layerIndex));
    connect(opSlider, &QSlider::valueChanged,
            [this, layerIndex](int v) {
        onLayerOpacityChanged(layerIndex, v);
    });
    opacityRow->addWidget(opLbl);
    opacityRow->addWidget(opSlider);
    vbox->addLayout(opacityRow);
}

void LayerPanel::refreshLayerStats()
{
    if (!m_layerManager) return;

    // 更新各图层的内容数量
    for (int i = LayerManager::BackgroundLayer; i <= LayerManager::ToolLayer; ++i) {
        LayerManager::LayerType type = static_cast<LayerManager::LayerType>(i);
        LayerItem* layer = m_layerManager->getLayer(type);
        if (layer) {
            int count = layer->itemCount();
            QString countStr = QString("%1项").arg(count);

            // 找到对应的数量标签
            QLabel* countLabel = findChild<QLabel*>(QString("count_%1").arg(i));
            if (countLabel) {
                countLabel->setText(countStr);
                countLabel->setStyleSheet(
                    count > 0 ? "color: #6c6; font-size: 9px;" : "color: #888; font-size: 9px;");
            }

            // 同步可见性按钮状态
            QPushButton* visBtn = findChild<QPushButton*>(QString("vis_%1").arg(i));
            if (visBtn) {
                visBtn->setChecked(layer->isVisible());
            }

            // 同步锁定按钮状态
            QPushButton* lockBtn = findChild<QPushButton*>(QString("lock_%1").arg(i));
            if (lockBtn) {
                lockBtn->setChecked(layer->isLocked());
                lockBtn->setText(layer->isLocked() ? "🔒" : "🔓");
            }

            // 同步透明度滑块
            QSlider* slider = findChild<QSlider*>(QString("opacity_%1").arg(i));
            if (slider) {
                slider->setValue(qRound(layer->opacity() * 100));
            }
        }
    }
}

void LayerPanel::onLayerVisibilityChanged(int layerIndex, bool visible)
{
    if (m_layerManager)
        m_layerManager->setLayerVisible(
            static_cast<LayerManager::LayerType>(layerIndex), visible);
}

void LayerPanel::onLayerLockedChanged(int layerIndex, bool locked)
{
    if (m_layerManager)
        m_layerManager->setLayerLocked(
            static_cast<LayerManager::LayerType>(layerIndex), locked);
}

void LayerPanel::onLayerOpacityChanged(int layerIndex, int opacity)
{
    if (m_layerManager)
        m_layerManager->setLayerOpacity(
            static_cast<LayerManager::LayerType>(layerIndex),
            opacity / 100.0);
}
