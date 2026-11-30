// AnimationStateNameIdManager.cpp -- see AnimationStateNameIdManager.h.
#include "AnimationStateNameIdManager.h"
#include "ExitChain.h"
#include "StateGraphCommon.h"
#include "UniqueNameList.h"

#include <memory>

namespace
{
    bool                          s_installed = false;
    StateGraph::UniqueNameList    s_stateNameList;
    AnimationStateNameId          s_rootId;
}

void AnimationStateNameIdManager::install()
{
    const int rootId = s_stateNameList.submitName(std::shared_ptr<CrcLowerString>(new ConstCharCrcLowerString("root")));
    s_rootId = AnimationStateNameId(rootId);
    s_installed = true;
    ExitChain::add(AnimationStateNameIdManager::remove, "AnimationStateNameIdManager");
}

bool AnimationStateNameIdManager::isInstalled() { return s_installed; }

AnimationStateNameId AnimationStateNameIdManager::createId(const CrcLowerString &stateName)
{
    return AnimationStateNameId(s_stateNameList.submitName(std::shared_ptr<CrcLowerString>(new CrcLowerString(static_cast<const CrcString &>(stateName)))));
}

const AnimationStateNameId &AnimationStateNameIdManager::getRootId() { return s_rootId; }

const CrcLowerString &AnimationStateNameIdManager::getNameString(const AnimationStateNameId &id)
{
    if (id.getId() >= 0)
        return s_stateNameList.getName(id.getId());
    return CrcLowerString::getEmpty();
}

void AnimationStateNameIdManager::remove()
{
    s_stateNameList.reset();
    s_installed = false;
}
