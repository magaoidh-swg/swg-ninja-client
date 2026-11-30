// SwgCuiCharacterHost.cpp -- see SwgCuiCharacterHost.h.  The default host answers neutrally and reports every use as UNIMPLEMENTED once.
#include "SwgCuiCharacterHost.h"

#include "UIDataSourceContainer.h"
#include "UITreeView.h"
#include "UIWidget.h"

#include <cstdio>
#include <set>

namespace
{
    SwgCuiCharacterHost *s_host = nullptr;

    // the UITreeView behind a tree widget (the UI loader creates the real widget); null for any other widget
    UITreeView *asTree(UIWidget &widget) { return widget.IsA(TUITreeView) ? static_cast<UITreeView *>(&widget) : nullptr; }
}

void SwgCuiCharacterHost::unimplemented(const char *what)
{
    static std::set<std::string> reported;
    if (reported.insert(what ? what : "").second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what ? what : "");
}

void SwgCuiCharacterHost::setHost(SwgCuiCharacterHost *host) { s_host = host; }

SwgCuiCharacterHost &SwgCuiCharacterHost::get()
{
    static SwgCuiCharacterHost defaultHost;
    return s_host ? *s_host : defaultHost;
}

bool SwgCuiCharacterHost::hasPlayerGhost() { unimplemented("SwgCuiCharacterHost::hasPlayerGhost (CreatureObject::getPlayerObject)"); return false; }
bool SwgCuiCharacterHost::playerGhostInitialized() { return false; }
int SwgCuiCharacterHost::getTotalSkillPoints() { unimplemented("SwgCuiCharacterHost::getTotalSkillPoints (CreatureObject)"); return 0; }
void SwgCuiCharacterHost::getSkillMods(std::vector<SkillMod> &out) { out.clear(); unimplemented("SwgCuiCharacterHost::getSkillMods (creature +0x77c)"); }
void SwgCuiCharacterHost::getExperience(std::vector<Experience> &out) { out.clear(); unimplemented("SwgCuiCharacterHost::getExperience (PlayerObject +0x310)"); }
void SwgCuiCharacterHost::getCommands(std::vector<std::string> &out) { out.clear(); unimplemented("SwgCuiCharacterHost::getCommands (PlayerObject +0x2a0)"); }

bool SwgCuiCharacterHost::getPlayerCreatureInfo(SwgCuiCharacterCreatureInfo &out) { out = SwgCuiCharacterCreatureInfo(); unimplemented("SwgCuiCharacterHost::getPlayerCreatureInfo (Game::getPlayerCreature)"); return false; }
bool SwgCuiCharacterHost::getPlayerGhostInfo(SwgCuiCharacterGhostInfo &out) { out = SwgCuiCharacterGhostInfo(); unimplemented("SwgCuiCharacterHost::getPlayerGhostInfo (Game::getPlayerObject)"); return false; }
void SwgCuiCharacterHost::requestBiography() { unimplemented("SwgCuiCharacterHost::requestBiography (PlayerObject)"); }
void SwgCuiCharacterHost::requestBadges() { unimplemented("SwgCuiCharacterHost::requestBadges (PlayerObject)"); }
void SwgCuiCharacterHost::getBadgeNames(const std::vector<uint32_t> &, bool, std::vector<Unicode::String> &out) { out.clear(); unimplemented("SwgCuiCharacterHost::getBadgeNames (badge map)"); }
bool SwgCuiCharacterHost::isBadgeNameDisplayed(const Unicode::String &) { unimplemented("SwgCuiCharacterHost::isBadgeNameDisplayed"); return false; }
CuiMediator *SwgCuiCharacterHost::createAttributeTable(UIPage &) { unimplemented("SwgCuiCharacterHost::createAttributeTable (CuiCreatureAttributeTable)"); return nullptr; }
void SwgCuiCharacterHost::setAttributeTableFlag(CuiMediator &, bool) {}
void SwgCuiCharacterHost::updateAttributeTable(CuiMediator &) { unimplemented("SwgCuiCharacterHost::updateAttributeTable"); }

void SwgCuiCharacterHost::comboClear(UIWidget &) { unimplemented("SwgCuiCharacterHost::comboClear (UIComboBox)"); }
void SwgCuiCharacterHost::comboAddItem(UIWidget &, const Unicode::String &, const std::string &) { unimplemented("SwgCuiCharacterHost::comboAddItem (UIComboBox)"); }
bool SwgCuiCharacterHost::comboGetSelectedValue(UIWidget &, std::string &) { unimplemented("SwgCuiCharacterHost::comboGetSelectedValue (UIComboBox)"); return false; }
void SwgCuiCharacterHost::comboSetSelectedIndex(UIWidget &, int, bool) { unimplemented("SwgCuiCharacterHost::comboSetSelectedIndex (UIComboBox)"); }
UITableModelDefault *SwgCuiCharacterHost::tableGetModel(UIWidget &) { unimplemented("SwgCuiCharacterHost::tableGetModel (UITable +0x120)"); return nullptr; }
void SwgCuiCharacterHost::tableSetModel(UIWidget &, UITableModelDefault *) { unimplemented("SwgCuiCharacterHost::tableSetModel (UITable::SetTableModel)"); }
UIDataSourceContainer *SwgCuiCharacterHost::treeGetContainer(UIWidget &tree)   // *(tree + 0x120)
{
    UITreeView *const t = asTree(tree);
    if (!t)
    {
        unimplemented("SwgCuiCharacterHost::treeGetContainer (the widget is not a UITreeView)");
        return nullptr;
    }
    return t->GetDataSourceContainer();
}
void SwgCuiCharacterHost::treeSetContainer(UIWidget &tree, UIDataSourceContainer *container, bool rebuild)   // UITreeView::SetDataSourceContainer
{
    if (UITreeView *const t = asTree(tree))
        t->SetDataSourceContainer(container, rebuild);
    else
        unimplemented("SwgCuiCharacterHost::treeSetContainer (the widget is not a UITreeView)");
}
int SwgCuiCharacterHost::treeGetSelectedRow(UIWidget &tree)   // UITreeView::GetLastSelectedRow
{
    UITreeView *const t = asTree(tree);
    if (!t)
    {
        unimplemented("SwgCuiCharacterHost::treeGetSelectedRow (the widget is not a UITreeView)");
        return -1;
    }
    return static_cast<int>(t->GetLastSelectedRow());
}
void SwgCuiCharacterHost::treeSelectRow(UIWidget &tree, int row)   // UITreeView::SelectRow
{
    if (UITreeView *const t = asTree(tree))
        t->SelectRow(row);
    else
        unimplemented("SwgCuiCharacterHost::treeSelectRow (the widget is not a UITreeView)");
}
UIBaseObject *SwgCuiCharacterHost::treeGetNodeAt(UIWidget &tree, int row)   // UITreeView::GetDataSourceContainerAtRow
{
    UITreeView *const t = asTree(tree);
    if (!t)
    {
        unimplemented("SwgCuiCharacterHost::treeGetNodeAt (the widget is not a UITreeView)");
        return nullptr;
    }
    return t->GetDataSourceContainerAtRow(row);
}

void SwgCuiCharacterHost::setUseExpMonitor(bool) { unimplemented("SwgCuiCharacterHost::setUseExpMonitor (CuiPreferences)"); }
bool SwgCuiCharacterHost::getUseExpMonitor() { unimplemented("SwgCuiCharacterHost::getUseExpMonitor (CuiPreferences)"); return false; }
Callback *SwgCuiCharacterHost::getPreferencesCallback() { return nullptr; }

std::string SwgCuiCharacterHost::getCommandIconPath(const std::string &) { unimplemented("SwgCuiCharacterHost::getCommandIconPath (CuiIconManager)"); return std::string(); }
void SwgCuiCharacterHost::getDraftSchematicDescription(const DraftSchematicInfo &, Unicode::String &out) { out.clear(); unimplemented("SwgCuiCharacterHost::getDraftSchematicDescription"); }
