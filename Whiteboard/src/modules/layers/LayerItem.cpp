#include "LayerItem.h"
#include <QPainter>
#include <QGraphicsScene>

LayerItem::LayerItem(const QString& name, int zOrder)
    : m_name(name)
    , m_locked(false)
{
    setZValue(zOrder);
    // 不设置 ItemHasNoContents，确保 boundingRect 返回正确的子项范围
    // 这样可以正确触发子项的重绘和可见性检查
    setAcceptedMouseButtons(Qt::NoButton);
    // 设置不接受任何鼠标事件
    setFlag(QGraphicsItem::ItemIsPanel, false);
}

QRectF LayerItem::boundingRect() const
{
    if (scene())
        return scene()->sceneRect();
    return QRectF();
}

void LayerItem::paint(QPainter*, const QStyleOptionGraphicsItem*, QWidget*)
{
    // 图层本身不绘制，只作为子图元容器
}

void LayerItem::clearItems()
{
    // Task6 修复：避免 QTimer 延迟导致的悬空指针崩溃
    // QPointer 不适用于 QGraphicsItem（不继承 QObject），改用两步同步删除：
    // 1. 先快照子项列表（此时所有指针有效）
    // 2. 全部 removeItem 断开 scene / parent 关联
    // 3. 统一 delete（已断开关联，无 double-free 风险）
    QList<QGraphicsItem*> snapshot = childItems();

    // 第一步：全部从 scene 移除（断开 parentItem 关联）
    for (auto* child : snapshot) {
        if (child && child->scene()) {
            child->scene()->removeItem(child);
        }
    }

    // 第二步：同步 delete（此时 child 不再属于任何 scene/parent，安全删除）
    for (auto* child : snapshot) {
        delete child;
    }
}


int LayerItem::itemCount() const
{
    return childItems().count();
}
