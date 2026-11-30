// SetupStateGraph.cpp -- see SetupStateGraph.h.
#include "SetupStateGraph.h"
#include "AnimationStateHierarchyTemplateList.h"
#include "AnimationStateNameIdManager.h"
#include "EditableAnimationStateHierarchyTemplate.h"
#include "EditableBasicAnimationAction.h"
#include "EditableMovementAnimationAction.h"
#include "LogicalAnimationTableTemplate.h"
#include "LogicalAnimationTableTemplateList.h"

void SetupStateGraph::install()
{
    AnimationStateHierarchyTemplateList::install();
    LogicalAnimationTableTemplate::install();
    LogicalAnimationTableTemplateList::install();
    AnimationStateNameIdManager::install();
    EditableBasicAnimationAction::install();
    EditableMovementAnimationAction::install();
    EditableAnimationStateHierarchyTemplate::install();
}

bool SetupStateGraph::isInstalled()
{
    return AnimationStateHierarchyTemplateList::isInstalled() && LogicalAnimationTableTemplateList::isInstalled() && AnimationStateNameIdManager::isInstalled();
}
