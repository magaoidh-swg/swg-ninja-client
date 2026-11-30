// SwgCuiExpMonitorBox.cpp -- see SwgCuiExpMonitorBox.h.
#include "SwgCuiExpMonitorBox.h"

#include "SwgCuiCharacterHost.h"
#include "SwgCuiExpMonitor.h"
#include "UIBaseObject.h"
#include "UIPage.h"

SwgCuiExpMonitorBox::SwgCuiExpMonitorBox(UIPage &page)
: CuiMediator("SwgCuiExpMonitorBox", page),
  m_monitors(new std::vector<SwgCuiExpMonitor *>)
{
    // one monitor per child page of the "comp" page, numbered in the order of the children (the experience monitor slot of CuiSkillManager)
    UIPage *comp = nullptr;
    getCodeDataObject(TUIPage, comp, "comp", false);
    const UIBaseObject::UIObjectList &children = comp->GetChildrenRef();
    int index = 0;
    for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
    {
        UIBaseObject *const child = *i;
        if (child->IsA(TUIPage))
        {
            SwgCuiExpMonitor *const monitor = new SwgCuiExpMonitor(*static_cast<UIPage *>(child), index++);
            monitor->fetch();
            m_monitors->push_back(monitor);
        }
    }
    setStickyVisible(true);
    setSettingsAutoSizeLocation(true, true);
    setState(MS_closeable);                                                         // states |= 4
    setState(MS_closeDeactivates);                                                  // states |= 0x4000
}

SwgCuiExpMonitorBox::~SwgCuiExpMonitorBox()
{
    for (std::vector<SwgCuiExpMonitor *>::iterator i = m_monitors->begin(); i != m_monitors->end(); ++i)
        (*i)->release();
    delete m_monitors;
    m_monitors = nullptr;
}

void SwgCuiExpMonitorBox::performActivate()
{
    SwgCuiCharacterHost::get().setUseExpMonitor(true);
    for (std::vector<SwgCuiExpMonitor *>::iterator i = m_monitors->begin(); i != m_monitors->end(); ++i)
        (*i)->activate(nullptr);
}

void SwgCuiExpMonitorBox::performDeactivate()
{
    for (std::vector<SwgCuiExpMonitor *>::iterator i = m_monitors->begin(); i != m_monitors->end(); ++i)
        (*i)->deactivate();
}
