#pragma once
#include <QGraphicsItem>
#include <QString>
#include <QList>

// ============================================================
// LayerItem - 图层图元
// 作为父节点容纳该层所有子图元，支持整体控制
// ============================================================
class LayerItem : public QGraphicsItem
{
public:
    explicit LayerItem(const QString& name, int zOrder);

    QString name() const { return m_name; }
    void setName(const QString& name) { m_name = name; }

    // 锁定状态（锁定后不可编辑）
    void setLocked(bool locked) { m_locked = locked; }
    bool isLocked() const { return m_locked; }

    // 清空本层所有子图元
    void clearItems();

    // 子项数量
    int itemCount() const;

    // QGraphicsItem 接口
    QRectF boundingRect() const override;
    void paint(QPainter* painter,
               const QStyleOptionGraphicsItem* option,
               QWidget* widget = nullptr) override;

private:
    QString m_name;
    bool    m_locked;
};
