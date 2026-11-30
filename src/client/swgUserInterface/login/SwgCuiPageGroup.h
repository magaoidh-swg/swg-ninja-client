// SwgCuiPageGroup.h -- the registry that lets several mediators share one container page: a mediator registers its factory name under its parent page's name; showing
// it hides the sibling widgets of the container and shows the container, hiding it hides the container again unless another member of the group is still active.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUIPAGEGROUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUIPAGEGROUP_H

#include <string>
#include <vector>

class UIBaseObject;

namespace SwgCuiPageGroup
{
    void registerMember(const std::string &groupName, const std::string &memberName);          // push_back, duplicates allowed as in the original
    // true when a member OTHER than `memberName` (compared byte for byte) is an active mediator in the CuiMediatorFactory
    bool isAnotherMemberActive(const std::string &groupName, const std::string &memberName);
    // `container` is the parent page of `thisPage` (the group's name is the container's name)
    //   visible == false: hides the container unless another member is active
    //   visible == true:  unless another member is active, hides every other widget child of the container; then shows the container
    void setVisible(UIBaseObject &container, const UIBaseObject *thisPage, const std::string &memberName, bool visible);
    const std::vector<std::string> &getMembers(const std::string &groupName);
    void clear();
}

#endif
