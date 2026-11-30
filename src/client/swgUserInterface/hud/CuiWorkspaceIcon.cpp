// CuiWorkspaceIcon.cpp -- see CuiWorkspaceIcon.h.
#include "CuiWorkspaceIcon.h"

#include "CuiMediator.h"
#include "CuiWorkspace.h"
#include "UIWidgetRectangleStyles.h"

// UIPage constructor, the UIEventCallback sub-object, then mediator = param, everything else zero
CuiWorkspaceIcon::CuiWorkspaceIcon(CuiMediator *mediator)
    : UIPage(),
      UIEventCallback(),
      m_mediator(mediator),
      m_workspace(nullptr),
      m_mouseDown(false),
      m_mouseDownLocation(0, 0),
      m_originalLocation(0, 0)
{
}

// the members are plain fields; UIPage's destructor follows
CuiWorkspaceIcon::~CuiWorkspaceIcon()
{
}

// once the icon has a parent it takes the shared icon background
void CuiWorkspaceIcon::OnShow(UIWidget *)
{
    if (GetParent())
        SetProperty(UIWidgetRectangleStyles::GetPropertyName(UIWidgetRectangleStyles::S_Default), UIUnicode::narrowToWide("/styles.icon.style"));    // RStyleDefault
}

bool CuiWorkspaceIcon::ProcessMessage(const UIMessage &msg)
{
    const int type = msg.Type;
    if (!(type > 5 && type < 0x18))        // not a mouse message
        return false;

    if (type == UIMessage::LeftMouseDown)
    {
        m_mouseDown = true;
        m_mouseDownLocation = msg.MouseCoords;
        m_originalLocation = GetLocation();
        GetParent()->MoveChild(this, UIBaseObject::Top);
        return true;
    }
    if (type == UIMessage::LeftMouseUp)
    {
        m_mouseDown = false;
        SetActivated(false);
        return false;
    }
    if (type == UIMessage::LeftMouseDoubleClick)
    {
        if (m_workspace)
            m_workspace->restoreFromIcon(this, *m_mediator);
        else
        {
            // runs with a null workspace in the original: RemoveCallback(icon, null) is a no-op, the icon is hidden and the mediator restored
            SetVisible(false);
            m_mediator->setIconified(false);
            m_mediator->deactivate();
            m_mediator->activate();
        }
        return false;
    }
    if (m_mouseDown && type == UIMessage::MouseMove && m_workspace)
    {
        const UIPoint diff = msg.MouseCoords - m_mouseDownLocation;
        m_workspace->moveIcon(*this, GetLocation() + diff);
        return true;
    }
    return false;
}
