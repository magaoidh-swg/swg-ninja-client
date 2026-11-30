// SwgCuiServerDisconnected.cpp -- see SwgCuiServerDisconnected.h.
#include "SwgCuiServerDisconnected.h"

#include "SwgCuiPageGroup.h"
#include "UIPage.h"

const char *const SwgCuiServerDisconnected::MediatorName = "ServerDisconnected";

SwgCuiServerDisconnected::SwgCuiServerDisconnected(UIPage &page)
: CuiMediator("SwgCuiServerDisconnected", page)
{
    if (const UIBaseObject *const parent = page.GetParent())              // *(page + 0x14)
        SwgCuiPageGroup::registerMember(parent->GetName(), MediatorName);
}

SwgCuiServerDisconnected::~SwgCuiServerDisconnected()
{
}

void SwgCuiServerDisconnected::performActivate()
{
    if (UIBaseObject *const parent = getPage().GetParent())
        SwgCuiPageGroup::setVisible(*parent, &getPage(), MediatorName, true);
}

void SwgCuiServerDisconnected::performDeactivate()
{
    if (UIBaseObject *const parent = getPage().GetParent())
        SwgCuiPageGroup::setVisible(*parent, &getPage(), MediatorName, false);
}
