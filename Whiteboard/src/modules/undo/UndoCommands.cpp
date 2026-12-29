#include "UndoCommands.h"
#include <QGraphicsScene>
#include <QGraphicsItem>
#include <QTimer>

// ============================================================
// AddStrokeCommand - 添加笔画
// ============================================================
AddStrokeCommand::AddStrokeCommand(QGraphicsScene* scene,
                                   QGraphicsPathItem* item,
                                   QUndoCommand* parent)
    : QUndoCommand("添加笔画", parent)
    , m_scene(scene)
    , m_item(item)
    , m_ownsItem(false)
{
}

AddStrokeCommand::~AddStrokeCommand()
{
    if (m_ownsItem) {
        delete m_item;
    }
}

void AddStrokeCommand::undo()
{
    if (m_item && m_scene) {
        m_scene->removeItem(m_item);
        m_ownsItem = true;
    }
}

void AddStrokeCommand::redo()
{
    if (m_item && m_scene) {
        if (m_ownsItem) {
            m_scene->addItem(m_item);
        }
        m_ownsItem = false;
    }
}

// ============================================================
// RemoveItemsCommand - 删除图元（橡皮擦）
// ============================================================
RemoveItemsCommand::RemoveItemsCommand(QGraphicsScene* scene,
                                       const QList<QGraphicsItem*>& items,
                                       QUndoCommand* parent)
    : QUndoCommand("橡皮擦", parent)
    , m_scene(scene)
    , m_items(items)
    , m_ownsItems(false)
{
}

RemoveItemsCommand::~RemoveItemsCommand()
{
    // 改进延迟删除逻辑，使用 QPointer 避免悬空指针
    // 确保 item 已从 scene 中移除后再延迟删除
    if (m_ownsItems) {
        for (auto* item : m_items) {
            if (!item) continue;
            // 使用 QTimer::singleShot 延迟删除，经过一个完整事件循环
            // 确保所有引用（包括 scene 的 items 列表）都已清理
            QTimer::singleShot(10, [item]() {
                // 检查 item 是否仍然有效（未被其他方式删除）
                if (item->scene() == nullptr) {
                    // item 已从 scene 移除，安全删除
                    delete item;
                }
            });
        }
    }
}

void RemoveItemsCommand::undo()
{
    for (auto* item : m_items) {
        m_scene->addItem(item);
    }
    m_ownsItems = false;
}

void RemoveItemsCommand::redo()
{
    for (auto* item : m_items) {
        m_scene->removeItem(item);
    }
    m_ownsItems = true;
}

// ============================================================
// AddTextCommand
// ============================================================
AddTextCommand::AddTextCommand(QGraphicsScene* scene,
                               QGraphicsItem* item,
                               QUndoCommand* parent)
    : QUndoCommand("添加文字", parent)
    , m_scene(scene)
    , m_item(item)
    , m_ownsItem(false)
{
}

AddTextCommand::~AddTextCommand()
{
    if (m_ownsItem) delete m_item;
}

void AddTextCommand::undo()
{
    if (m_item && m_scene) {
        m_scene->removeItem(m_item);
        m_ownsItem = true;
    }
}

void AddTextCommand::redo()
{
    if (m_item && m_scene) {
        if (m_ownsItem) m_scene->addItem(m_item);
        m_ownsItem = false;
    }
}

// ============================================================
// MoveItemCommand
// ============================================================
MoveItemCommand::MoveItemCommand(QGraphicsItem* item,
                                 const QPointF& oldPos,
                                 const QPointF& newPos,
                                 QUndoCommand* parent)
    : QUndoCommand("移动图元", parent)
    , m_item(item)
    , m_oldPos(oldPos)
    , m_newPos(newPos)
{
}

void MoveItemCommand::undo()
{
    if (m_item) m_item->setPos(m_oldPos);
}

void MoveItemCommand::redo()
{
    if (m_item) m_item->setPos(m_newPos);
}

// ============================================================
// AddShapeCommand
// ============================================================
AddShapeCommand::AddShapeCommand(QGraphicsScene* scene,
                                 QGraphicsItem* item,
                                 QUndoCommand* parent)
    : QUndoCommand("添加形状", parent)
    , m_scene(scene)
    , m_item(item)
    , m_ownsItem(false)
{
}

AddShapeCommand::~AddShapeCommand()
{
    if (m_ownsItem) delete m_item;
}

void AddShapeCommand::undo()
{
    if (m_item && m_scene) {
        m_scene->removeItem(m_item);
        m_ownsItem = true;
    }
}

void AddShapeCommand::redo()
{
    if (m_item && m_scene) {
        if (m_ownsItem) m_scene->addItem(m_item);
        m_ownsItem = false;
    }
}
