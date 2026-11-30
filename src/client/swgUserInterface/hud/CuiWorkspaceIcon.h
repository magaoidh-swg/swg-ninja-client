// CuiWorkspaceIcon.h -- the draggable icon a minimised window turns into (SwgCuiStatusGround creates one for the chat window: "ChatIcon").
#ifndef SWG_CLIENT_HUD_CUIWORKSPACEICON_H
#define SWG_CLIENT_HUD_CUIWORKSPACEICON_H

#include "UIEventCallback.h"
#include "UIMessage.h"
#include "UIPage.h"

class CuiMediator;
class CuiWorkspace;

class CuiWorkspaceIcon : public UIPage, public UIEventCallback
{
public:
    explicit CuiWorkspaceIcon(CuiMediator *mediator);

    virtual bool ProcessMessage(const UIMessage &msg);
    virtual void OnShow(UIWidget *context);

    void setWorkspace(CuiWorkspace *workspace) { m_workspace = workspace; }            // the store at +0x130
    CuiWorkspace *getWorkspace() const { return m_workspace; }
    CuiMediator *getMediator() const { return m_mediator; }
    bool isMouseDown() const { return m_mouseDown; }
    const UIPoint &getMouseDownLocation() const { return m_mouseDownLocation; }
    const UIPoint &getOriginalLocation() const { return m_originalLocation; }

protected:
    virtual ~CuiWorkspaceIcon();

private:
    CuiWorkspaceIcon(const CuiWorkspaceIcon &);
    CuiWorkspaceIcon &operator=(const CuiWorkspaceIcon &);

    CuiMediator *m_mediator;            // +12c
    CuiWorkspace *m_workspace;          // +130
    bool m_mouseDown;                   // +134
    UIPoint m_mouseDownLocation;        // +138
    UIPoint m_originalLocation;         // +140
};

#endif
