#include "DrawingTool.h"
#include "core/WhiteboardScene.h"

DrawingTool::DrawingTool(WhiteboardScene* scene, QObject* parent)
    : QObject(parent)
    , m_scene(scene)
{}
