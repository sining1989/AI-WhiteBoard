#pragma once
#include <QUndoCommand>
#include <QGraphicsPathItem>
#include <QGraphicsScene>
#include <QRectF>
#include <QList>

class WhiteboardScene;

// ============================================================
// 模块1：撤销/重做命令体系
// 基于QUndoStack，统一操作管理
// ============================================================

// 添加笔画命令
class AddStrokeCommand : public QUndoCommand
{
public:
    AddStrokeCommand(QGraphicsScene* scene, QGraphicsPathItem* item,
                     QUndoCommand* parent = nullptr);
    ~AddStrokeCommand();

    void undo() override;
    void redo() override;

private:
    QGraphicsScene*     m_scene;
    QGraphicsPathItem*  m_item;
    bool                m_ownsItem;
};

// 删除笔画命令（橡皮擦）
class RemoveItemsCommand : public QUndoCommand
{
public:
    RemoveItemsCommand(QGraphicsScene* scene,
                       const QList<QGraphicsItem*>& items,
                       QUndoCommand* parent = nullptr);
    ~RemoveItemsCommand();

    void undo() override;
    void redo() override;

private:
    QGraphicsScene*         m_scene;
    QList<QGraphicsItem*>   m_items;
    bool                    m_ownsItems;
};

// 添加文字命令
class AddTextCommand : public QUndoCommand
{
public:
    AddTextCommand(QGraphicsScene* scene, QGraphicsItem* item,
                   QUndoCommand* parent = nullptr);
    ~AddTextCommand();

    void undo() override;
    void redo() override;

private:
    QGraphicsScene* m_scene;
    QGraphicsItem*  m_item;
    bool            m_ownsItem;
};

// 移动图元命令
class MoveItemCommand : public QUndoCommand
{
public:
    MoveItemCommand(QGraphicsItem* item, const QPointF& oldPos,
                    const QPointF& newPos, QUndoCommand* parent = nullptr);

    void undo() override;
    void redo() override;

private:
    QGraphicsItem*  m_item;
    QPointF         m_oldPos;
    QPointF         m_newPos;
};

// 添加形状命令
class AddShapeCommand : public QUndoCommand
{
public:
    AddShapeCommand(QGraphicsScene* scene, QGraphicsItem* item,
                    QUndoCommand* parent = nullptr);
    ~AddShapeCommand();

    void undo() override;
    void redo() override;

private:
    QGraphicsScene* m_scene;
    QGraphicsItem*  m_item;
    bool            m_ownsItem;
};
