#include "TextTool.h"
#include "core/WhiteboardScene.h"
#include "modules/undo/UndoCommands.h"
#include "modules/layers/LayerManager.h"
#include "modules/layers/LayerItem.h"
#include <QGraphicsTextItem>

TextTool::TextTool(WhiteboardScene* scene, QObject* parent)
    : DrawingTool(scene, parent)
    , m_textColor(Qt::black)
{
    m_font = QFont("微软雅黑", 20);
}

void TextTool::activate() {}
void TextTool::deactivate() {}

QCursor TextTool::cursor() const
{
    return Qt::IBeamCursor;
}

void TextTool::onMousePress(const QPointF& pos, Qt::MouseButton btn)
{
    if (btn == Qt::LeftButton) {
        m_pendingPos = pos;
        showTextInputDialog(pos);
    }
}

void TextTool::onMouseMove(const QPointF& pos) {}

void TextTool::onMouseRelease(const QPointF& pos, Qt::MouseButton btn) {}

void TextTool::onPaintOverlay(QPainter* painter, const QRectF&) {}

void TextTool::showTextInputDialog(const QPointF& pos)
{
    // 使用内联可编辑文字图元（工程化方式，用户直接在白板上输入）
    auto* textItem = new QGraphicsTextItem();
    textItem->setDefaultTextColor(m_textColor);
    textItem->setFont(m_font);
    textItem->setPos(pos);
    textItem->setTextInteractionFlags(
        Qt::TextEditorInteraction);
    textItem->setFlag(QGraphicsItem::ItemIsMovable, true);
    textItem->setFlag(QGraphicsItem::ItemIsSelectable, true);

    // 添加到文字图层
    LayerManager* lm = m_scene->layerManager();
    LayerItem* textLayer = lm->getLayer(LayerManager::TextLayer);
    if (textLayer) {
        textItem->setParentItem(textLayer);
    } else {
        m_scene->addItem(textItem);
    }

    // 提交到撤销栈
    m_scene->undoStack()->push(new AddTextCommand(m_scene, textItem));

    // 设置焦点，用户直接在白板上输入
    textItem->setFocus();
}
