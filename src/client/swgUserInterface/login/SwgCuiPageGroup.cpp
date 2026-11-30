// SwgCuiPageGroup.cpp -- see SwgCuiPageGroup.h.
#include "SwgCuiPageGroup.h"

#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "UIBaseObject.h"
#include "UIWidget.h"

#include <map>

namespace
{
    std::map<std::string, std::vector<std::string> > s_groups;
}

void SwgCuiPageGroup::registerMember(const std::string &groupName, const std::string &memberName)
{
    s_groups[groupName].push_back(memberName);
}

const std::vector<std::string> &SwgCuiPageGroup::getMembers(const std::string &groupName)
{
    return s_groups[groupName];                                                    // an empty group is created on a miss
}

bool SwgCuiPageGroup::isAnotherMemberActive(const std::string &groupName, const std::string &memberName)
{
    const std::vector<std::string> &members = s_groups[groupName];
    for (size_t i = 0; i < members.size(); ++i)
    {
        if (members[i] == memberName)
            continue;
        if (CuiMediatorFactory::isInstalled())
        {
            CuiMediator *const other = CuiMediatorFactory::get(members[i].c_str(), false);
            if (other && other->isActive())                                       // states & 0x800 (MS_active)
                return true;
        }
    }
    return false;
}

void SwgCuiPageGroup::setVisible(UIBaseObject &container, const UIBaseObject *thisPage, const std::string &memberName, bool visible)
{
    const bool other = isAnotherMemberActive(container.GetName(), memberName);
    UIWidget *const containerWidget = container.IsA(TUIWidget) ? static_cast<UIWidget *>(&container) : nullptr;
    if (!visible)
    {
        if (!other && containerWidget)
            containerWidget->SetVisible(false);
        return;
    }
    if (!other)
    {
        UIBaseObject::UIObjectList children;
        container.GetChildren(children);
        for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
            if (*it != thisPage && (*it)->IsA(TUIWidget))
                static_cast<UIWidget *>(*it)->SetVisible(false);
    }
    if (containerWidget)
        containerWidget->SetVisible(true);
}

void SwgCuiPageGroup::clear()
{
    s_groups.clear();
}
