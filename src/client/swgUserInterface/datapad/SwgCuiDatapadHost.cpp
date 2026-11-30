// SwgCuiDatapadHost.cpp -- see SwgCuiDatapadHost.h.  The default host answers neutrally and reports every use as UNIMPLEMENTED once.
#include "SwgCuiDatapadHost.h"

#include "ClientObjectExternals.h"
#include "ClientWaypointObject.h"
#include "DatapadExternals.h"
#include "UIBaseObject.h"
#include "UIEffector.h"
#include "UIWidget.h"
#include "UIDataSourceContainer.h"
#include "UITreeView.h"
#include "UITreeView_DataNode.h"
#include "UITypes.h"

#include <cstdio>
#include <map>
#include <set>

namespace
{
    SwgCuiDatapadHost *s_host = nullptr;

    // the session preferences / settings of the default host (not persistent: reported)
    bool s_useWaypointMonitor = false;
    bool s_showWaypointIndicators = true;
    std::map<std::string, int> &integers() { static std::map<std::string, int> *const m = new std::map<std::string, int>; return *m; }
    std::map<std::string, bool> &booleans() { static std::map<std::string, bool> *const m = new std::map<std::string, bool>; return *m; }
    std::map<std::string, UIString> &strings() { static std::map<std::string, UIString> *const m = new std::map<std::string, UIString>; return *m; }
    std::string key(const std::string &owner, const char *name) { return owner + "/" + name; }

    // the UITreeView behind a tree widget of a window (the loader makes the real widget); null for any other widget
    UITreeView *asTree(UIWidget &widget) { return widget.IsA(TUITreeView) ? static_cast<UITreeView *>(&widget) : nullptr; }
    // the row node found by treeFindRowOfNode, the handle treeExpandRow gets back (the original passes the DataNode pointer itself through the same two calls)
    UITreeView::DataNode *s_foundNode = nullptr;
}

void SwgCuiDatapadHost::unimplemented(const char *what)
{
    static std::set<std::string> reported;
    if (reported.insert(what ? what : "").second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what ? what : "");
}

void SwgCuiDatapadHost::setHost(SwgCuiDatapadHost *host) { s_host = host; }

SwgCuiDatapadHost &SwgCuiDatapadHost::get()
{
    static SwgCuiDatapadHost defaultHost;
    return s_host ? *s_host : defaultHost;
}

// ---- Game
Object *SwgCuiDatapadHost::getPlayerObject()
{
    Object *(*const getPlayer)() = ClientObjectExternals::hooks().getPlayer;                                  // Game::getPlayer
    return getPlayer ? getPlayer() : nullptr;
}
Object *SwgCuiDatapadHost::getClientPlayer() { return getPlayerObject(); }
Object *SwgCuiDatapadHost::getCameraObject() { unimplemented("SwgCuiDatapadHost::getCameraObject (Game::getCamera)"); return nullptr; }
bool SwgCuiDatapadHost::getCameraFieldOfView(float &horizontal, float &vertical)
{
    horizontal = 0.0f;
    vertical = 0.0f;
    unimplemented("SwgCuiDatapadHost::getCameraFieldOfView (camera +0x100 / +0x104)");
    return false;
}
bool SwgCuiDatapadHost::isSpace() { unimplemented("SwgCuiDatapadHost::isSpace (Game::isSpace)"); return false; }
bool SwgCuiDatapadHost::getTerrainMapWidth(float &) { unimplemented("SwgCuiDatapadHost::getTerrainMapWidth (TerrainObject, vtable +0xe4)"); return false; }
void SwgCuiDatapadHost::preloadImageStyle(const std::string &) { unimplemented("SwgCuiDatapadHost::preloadImageStyle (UIManager::GetObjectFromPath)"); }

// ---- ClientWaypointObject
void SwgCuiDatapadHost::setWaypointActive(ClientWaypointObject &, bool) { unimplemented("SwgCuiDatapadHost::setWaypointActive (ClientWaypointObject)"); }
void SwgCuiDatapadHost::createWaypointAt(const std::string &, const Vector &) { unimplemented("SwgCuiDatapadHost::createWaypointAt (ClientWaypointObject)"); }
void SwgCuiDatapadHost::destroyObject(const NetworkId &, bool) { unimplemented("SwgCuiDatapadHost::destroyObject (CuiInventoryManager)"); }
void SwgCuiDatapadHost::promptRenameWaypoint(ClientWaypointObject &, int) { unimplemented("SwgCuiDatapadHost::promptRenameWaypoint"); }
void SwgCuiDatapadHost::setSingleWaypointMode(bool, ClientObject *, bool) { unimplemented("SwgCuiDatapadHost::setSingleWaypointMode (ClientWaypointObject)"); }
void SwgCuiDatapadHost::createWaypointAtPlayer(const Vector &) { unimplemented("SwgCuiDatapadHost::createWaypointAtPlayer (ClientWaypointObject)"); }
void SwgCuiDatapadHost::getWaypointVector(int which, std::vector<ClientWaypointObject *> &out)
{
    out.clear();
    if (which == 3)                                                                                           // the active waypoints
    {
        std::vector<const ClientWaypointObject *> active;
        DatapadExternals::hooks().getActiveWaypoints(active);
        for (size_t i = 0; i < active.size(); ++i)
            out.push_back(const_cast<ClientWaypointObject *>(active[i]));
        return;
    }
    unimplemented(which == 1 ? "SwgCuiDatapadHost::getWaypointVector(1) (ClientWaypointObject)" : "SwgCuiDatapadHost::getWaypointVector(2) (ClientWaypointObject)");
}
UIColor SwgCuiDatapadHost::colorOfWaypoint(const ClientWaypointObject &)
{
    unimplemented("SwgCuiDatapadHost::colorOfWaypoint (ClientWaypointObject colour table)");
    return UIColor::white;
}

// ---- preferences
void SwgCuiDatapadHost::setUseWaypointMonitor(bool on) { unimplemented("SwgCuiDatapadHost::setUseWaypointMonitor (CuiPreferences)"); s_useWaypointMonitor = on; }
bool SwgCuiDatapadHost::getShowGroupWaypointsTab() { unimplemented("SwgCuiDatapadHost::getShowGroupWaypointsTab (CuiPreferences)"); return false; }
bool SwgCuiDatapadHost::getShowWaypointIndicators() { return s_showWaypointIndicators; }
void SwgCuiDatapadHost::setShowWaypointIndicators(bool on) { s_showWaypointIndicators = on; }
bool SwgCuiDatapadHost::getSingleWaypointModeDefault() { return false; }
bool SwgCuiDatapadHost::getLoadListSettings() { return true; }
void SwgCuiDatapadHost::addPreferencesReceiver(PreferencesReceiver &) { unimplemented("SwgCuiDatapadHost::addPreferencesReceiver (CuiPreferences callback)"); }
void SwgCuiDatapadHost::removePreferencesReceiver(PreferencesReceiver &) {}
void SwgCuiDatapadHost::settingsSaveInteger(const std::string &owner, const char *name, int value) { unimplemented("SwgCuiDatapadHost: CuiSettings are kept in memory only"); integers()[key(owner, name)] = value; }
bool SwgCuiDatapadHost::settingsLoadInteger(const std::string &owner, const char *name, int &value)
{
    const std::map<std::string, int>::const_iterator i = integers().find(key(owner, name));
    if (i == integers().end())
        return false;
    value = i->second;
    return true;
}
void SwgCuiDatapadHost::settingsSaveBoolean(const std::string &owner, const char *name, bool value) { unimplemented("SwgCuiDatapadHost: CuiSettings are kept in memory only"); booleans()[key(owner, name)] = value; }
bool SwgCuiDatapadHost::settingsLoadBoolean(const std::string &owner, const char *name, bool &value)
{
    const std::map<std::string, bool>::const_iterator i = booleans().find(key(owner, name));
    if (i == booleans().end())
        return false;
    value = i->second;
    return true;
}
void SwgCuiDatapadHost::settingsSaveString(const std::string &owner, const char *name, const UIString &value) { unimplemented("SwgCuiDatapadHost: CuiSettings are kept in memory only"); strings()[key(owner, name)] = value; }
bool SwgCuiDatapadHost::settingsLoadString(const std::string &owner, const char *name, UIString &value)
{
    const std::map<std::string, UIString>::const_iterator i = strings().find(key(owner, name));
    if (i == strings().end())
        return false;
    value = i->second;
    return true;
}

// the tree seams drive the real UITreeView (reconstructed)
UIDataSourceContainer *SwgCuiDatapadHost::treeGetContainer(UIWidget &tree)   // *(tree + 0x120)
{
    UITreeView *const t = asTree(tree);
    if (!t)
    {
        unimplemented("SwgCuiDatapadHost::treeGetContainer (the widget is not a UITreeView)");
        return nullptr;
    }
    return t->GetDataSourceContainer();
}
void SwgCuiDatapadHost::treeSetContainer(UIWidget &tree, UIDataSourceContainer *container, bool rebuild)   // UITreeView::SetDataSourceContainer
{
    if (UITreeView *const t = asTree(tree))
        t->SetDataSourceContainer(container, rebuild);
    else
        unimplemented("SwgCuiDatapadHost::treeSetContainer (the widget is not a UITreeView)");
}
int SwgCuiDatapadHost::treeGetSelectedRow(UIWidget &tree)   // UITreeView::GetLastSelectedRow
{
    UITreeView *const t = asTree(tree);
    if (!t)
    {
        unimplemented("SwgCuiDatapadHost::treeGetSelectedRow (the widget is not a UITreeView)");
        return -1;
    }
    return static_cast<int>(t->GetLastSelectedRow());
}
void SwgCuiDatapadHost::treeSelectRow(UIWidget &tree, int row)   // UITreeView::SelectRow
{
    if (UITreeView *const t = asTree(tree))
        t->SelectRow(row);
    else
        unimplemented("SwgCuiDatapadHost::treeSelectRow (the widget is not a UITreeView)");
}
UIBaseObject *SwgCuiDatapadHost::treeGetNodeAt(UIWidget &tree, int row)   // UITreeView::GetDataSourceContainerAtRow
{
    UITreeView *const t = asTree(tree);
    if (!t)
    {
        unimplemented("SwgCuiDatapadHost::treeGetNodeAt (the widget is not a UITreeView)");
        return nullptr;
    }
    return t->GetDataSourceContainerAtRow(row);
}
int SwgCuiDatapadHost::treeFindRowOfNode(UIWidget &tree, const UIBaseObject *node, int *parentRow)   // UITreeView::FindDataNodeByDataSource
{
    if (parentRow)
        *parentRow = 0;
    s_foundNode = nullptr;
    UITreeView *const t = asTree(tree);
    if (!t || !node)
    {
        if (!t)
            unimplemented("SwgCuiDatapadHost::treeFindRowOfNode (the widget is not a UITreeView)");
        return 0;
    }
    int row = 0;
    s_foundNode = t->FindDataNodeByDataSource(*node, row);
    if (parentRow)
        *parentRow = row;
    return s_foundNode ? 1 : 0;   // non-zero: the node is shown (the handle for treeExpandRow)
}
void SwgCuiDatapadHost::treeExpandRow(UIWidget &tree, int handle)   // UITreeView::ExpandParentNodes (of the node treeFindRowOfNode found)
{
    UITreeView *const t = asTree(tree);
    if (!t)
    {
        unimplemented("SwgCuiDatapadHost::treeExpandRow (the widget is not a UITreeView)");
        return;
    }
    if (handle != 0 && s_foundNode)
        t->ExpandParentNodes(*s_foundNode);
}
void SwgCuiDatapadHost::treeShowRow(UIWidget &tree, int row)   // UITreeView::ScrollToRow
{
    if (UITreeView *const t = asTree(tree))
        t->ScrollToRow(row);
    else
        unimplemented("SwgCuiDatapadHost::treeShowRow (the widget is not a UITreeView)");
}
void SwgCuiDatapadHost::treeClear(UIWidget &tree)   // UITreeView::ClearData
{
    if (UITreeView *const t = asTree(tree))
        t->ClearData();
    else
        unimplemented("SwgCuiDatapadHost::treeClear (the widget is not a UITreeView)");
}
bool SwgCuiDatapadHost::treeHitTest(UIWidget &tree, const UIPoint &point, int &row)   // UITreeView::GetRowFromPoint
{
    row = -1;
    UITreeView *const t = asTree(tree);
    if (!t)
    {
        unimplemented("SwgCuiDatapadHost::treeHitTest (the widget is not a UITreeView)");
        return false;
    }
    long r = -1;
    const bool hit = t->GetRowFromPoint(point, r, nullptr);
    row = static_cast<int>(r);
    return hit;
}
int SwgCuiDatapadHost::volumeGetSelectedIndex(UIWidget &) { unimplemented("SwgCuiDatapadHost::volumeGetSelectedIndex (UIVolumePage)"); return -1; }
void SwgCuiDatapadHost::volumeSetSelectedIndex(UIWidget &, int) { unimplemented("SwgCuiDatapadHost::volumeSetSelectedIndex (UIVolumePage)"); }
void SwgCuiDatapadHost::effectorCancel(UIWidget &target, UIBaseObject &effector)     // UIWidget::CancelEffector(UIEffector &)
{
    if (effector.IsA(TUIEffector))
        target.CancelEffector(static_cast<UIEffector &>(effector));
}
void SwgCuiDatapadHost::effectorExecute(UIWidget &target, UIBaseObject &effector)    // UIWidget::ExecuteEffector(UIEffector &)
{
    if (effector.IsA(TUIEffector))
        target.ExecuteEffector(static_cast<UIEffector &>(effector));
}

// ---- container viewers
CuiMediator *SwgCuiDatapadHost::createContainerWindow(UIPage &, int) { unimplemented("SwgCuiDatapadHost::createContainerWindow (SwgCuiInventoryInfo)"); return nullptr; }
SwgCuiDatapadViewer *SwgCuiDatapadHost::createViewer(UIPage &, int) { unimplemented("SwgCuiDatapadHost::createViewer (SwgCuiContainerViewer)"); return nullptr; }
SwgCuiContainerProvider *SwgCuiDatapadHost::createDraftProvider() { unimplemented("SwgCuiDatapadHost::createDraftProvider (SwgCuiContainerProviderDraft)"); return nullptr; }
void SwgCuiDatapadHost::addViewerToWindow(CuiMediator &, SwgCuiDatapadViewer &) { unimplemented("SwgCuiDatapadHost::addViewerToWindow"); }
void SwgCuiDatapadHost::removeViewerFromWindow(CuiMediator &, SwgCuiDatapadViewer &) {}

// ---- the Locations dialog
bool SwgCuiDatapadHost::loadLocations() { unimplemented("SwgCuiDatapadHost::loadLocations (locations.txt reader)"); return false; }
void SwgCuiDatapadHost::unloadLocations() {}
int SwgCuiDatapadHost::getPlanetCount() { return 0; }
std::string SwgCuiDatapadHost::getPlanetName(int) { return std::string(); }
std::string SwgCuiDatapadHost::getPlanetTerrain(int) { return std::string(); }
int SwgCuiDatapadHost::getLocationCount(int) { return 0; }
std::string SwgCuiDatapadHost::getLocationName(int, int) { return std::string(); }
bool SwgCuiDatapadHost::getLocationPosition(int, int, float &x, float &y, float &z) { x = y = z = 0.0f; return false; }
std::string SwgCuiDatapadHost::getLocationTerrain(int, int) { return std::string(); }
bool SwgCuiDatapadHost::teleportOffline(const std::string &, const std::string &, bool, const Vector &) { unimplemented("SwgCuiDatapadHost::teleportOffline (SwgCuiLocations offline branch)"); return false; }
void SwgCuiDatapadHost::activateLoadingScreen() { unimplemented("SwgCuiDatapadHost::activateLoadingScreen"); }

// ---- the quest journal
void SwgCuiDatapadHost::getQuestCategories(bool, std::vector<Unicode::String> &out) { out.clear(); unimplemented("SwgCuiDatapadHost::getQuestCategories (QuestJournalManager)"); }
void SwgCuiDatapadHost::getQuestsOfCategory(const Unicode::String &, bool, std::vector<SwgCuiDatapadQuestEntry> &out) { out.clear(); unimplemented("SwgCuiDatapadHost::getQuestsOfCategory (QuestJournalManager)"); }
void SwgCuiDatapadHost::getQuestTasks(const std::string &, bool, std::vector<SwgCuiDatapadQuestEntry> &out) { out.clear(); unimplemented("SwgCuiDatapadHost::getQuestTasks (QuestJournalManager)"); }
Unicode::String SwgCuiDatapadHost::getQuestDescription(const std::string &) { unimplemented("SwgCuiDatapadHost::getQuestDescription (QuestJournalManager)"); return Unicode::String(); }
Unicode::String SwgCuiDatapadHost::formatTimeDuration(int seconds) { unimplemented("SwgCuiDatapadHost::formatTimeDuration"); const std::string s = std::to_string(seconds) + "s"; return Unicode::String(s.begin(), s.end()); }
bool SwgCuiDatapadHost::questTaskIsComplete(uint32_t, int) { unimplemented("SwgCuiDatapadHost::questTaskIsComplete (PlayerObject)"); return false; }
