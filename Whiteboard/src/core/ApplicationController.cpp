#include "ApplicationController.h"
#include <QStackedWidget>
#include <QDebug>

ApplicationController* ApplicationController::s_instance = nullptr;

ApplicationController::ApplicationController(QStackedWidget* viewStack, QObject* parent)
    : QObject(parent)
    , m_viewStack(viewStack)
    , m_currentView(View_Whiteboard)
    , m_whiteboardIndex(-1)
    , m_webpageIndex(-1)
    , m_documentIndex(-1)
    , m_desktopIndex(-1)
{
    s_instance = this;
    qDebug() << "ApplicationController initialized";
}

void ApplicationController::setViewIndex(ViewType type, int index)
{
    switch (type) {
        case View_Whiteboard: m_whiteboardIndex = index; break;
        case View_WebPage:    m_webpageIndex = index; break;
        case View_Document:    m_documentIndex = index; break;
        case View_Desktop:    m_desktopIndex = index; break;
    }
}

void ApplicationController::switchTo(ViewType view)
{
    if (m_currentView == view) return;
    
    ViewType oldView = m_currentView;
    int targetIndex = -1;
    
    switch (view) {
        case View_Whiteboard: targetIndex = m_whiteboardIndex; break;
        case View_WebPage:    targetIndex = m_webpageIndex; break;
        case View_Document:   targetIndex = m_documentIndex; break;
        case View_Desktop:    targetIndex = m_desktopIndex; break;
    }
    
    if (targetIndex >= 0 && m_viewStack) {
        m_viewStack->setCurrentIndex(targetIndex);
        m_currentView = view;
        qDebug() << "View switched from" << oldView << "to" << view;
        emit viewChanged(view, oldView);
    }
}
