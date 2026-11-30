// SwgCuiDatapadHost.h -- what the datapad / planet map / waypoint / quest journal screens need from the rest of the client.
//
// The screens (SwgCuiDataStorage, SwgCuiPlanetMap, SwgCuiLocations, SwgCuiWaypointMonitor(Box), SwgCuiQuestJournal) use the data managers of src/client/game
// (PlanetMapManagerClient, ClientRegionManager, QuestJournalManager, ClientWaypointObject, DatapadExternals) directly.  Everything else goes through
// this single interface, the way other screens reach their neighbours (SwgCuiCharacterHost, CuiManagersHost, SwgCuiProviderHost):
//   * widgets of other libraries (UITreeView 0x25, UIVolumePage 0x27, UIColorEffector 0x43 / UIOpacityEffector 0x49) and the container viewer family of the inventory library
//     container window, container viewer
//   * the camera and the player-object queries of the quest journal (PlayerObject helpers, the sharedGame Quest / QuestTask objects behind
//     QuestJournalManager, which are not part of this repository)
//   * ClientWaypointObject::setActive, the single waypoint mode switch, the preference store (CuiPreferences)
//     the locations.txt reader of the Locations dialog and the offline "teleport to terrain" code of that dialog.
// Every method has a default; a default that cannot do its work logs "UNIMPLEMENTED: <what>" once and answers neutrally -- nothing ever succeeds silently.  The
// executable installs the production host (DatapadScreenHost), a test its own, with SwgCuiDatapadHost::setHost.  The original function behind every method is named.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIDATAPADHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIDATAPADHOST_H

#include "NetworkId.h"
#include "UIString.h"
#include "UITypes.h"
#include "Unicode.h"
#include "Vector.h"

#include <cstdint>
#include <string>
#include <vector>

class ClientObject;
class ClientWaypointObject;
class CuiMediator;
class Object;
class SwgCuiContainerProvider;
class UIBaseObject;
class UIDataSourceContainer;
class UIPage;
class UIWidget;

// one quest row of the journal tree (QuestJournalManager records)
struct SwgCuiDatapadQuestEntry
{
    SwgCuiDatapadQuestEntry() : name(), title(), summary(), isActive(false), isTask(false), visible(true), taskId(0) {}
    std::string name;                 // the quest / task name (the row of the tree stores it)
    Unicode::String title;
    Unicode::String summary;
    bool isActive;
    bool isTask;
    bool visible;
    int taskId;                       // record +0x4c: 0 for a quest, the task number for a task
};

// a container viewer of the inventory library (SwgCuiContainerViewer, constructed on a "container*" page with a view type: 1 data, 3 draft, 4 waypoints, 5 poi)
class SwgCuiDatapadViewer
{
public:
    virtual ~SwgCuiDatapadViewer() {}
    virtual CuiMediator *getMediator() = 0;                                   // the CuiMediator face of the viewer (activate, deactivate, state +0x1c)
    virtual void setProvider(SwgCuiContainerProvider *provider) = 0;          // +0xd4; marks the provider's content dirty
    virtual void setViewMode(int mode) = 0;                                   // 0 list, 1 icon grid; +0xd0
    virtual int getViewMode() const = 0;
    virtual ClientObject *getContainerObject() = 0;                           // the provider's getContainerObject, slot 2
    virtual ClientObject *getLastSelectedObject() = 0;                        // last element of the selection vector +0xb0
    virtual void getSortSettings(int &column, int &selection) = 0;
    virtual int getSortColumn() = 0;
    virtual void setSortSettings(int column, int selection) = 0;
    virtual void setContainerObject(ClientObject *container, const std::string &slotName) = 0;   // the provider's setContainerObject, slot 4
    // `*(bool *)(viewer + 0xfc) = 1` (SwgCuiInventoryContainer::m_ownedByUI, which the original sets inline for the poi and the draft viewer): the objects the provider lists belong to
    // the window and are not in the world / a container the player alters, so getViewerForObject makes the icons' CuiWidget3dObjectListViewer alter them itself.
    // A viewer that does not implement the flag keeps its objects unaltered.
    virtual void setOwnedByUI(bool ownedByUI) { (void)ownedByUI; }
};

class SwgCuiDatapadHost
{
public:
    virtual ~SwgCuiDatapadHost() {}

    // the receiver the screens register with the preferences callback (CuiPreferences): told after any preference changed
    class PreferencesReceiver
    {
    public:
        virtual ~PreferencesReceiver() {}
        virtual void receive() = 0;
    };

    // ---- Game: the player and the camera ---------------------------------------------------------------------------------------------------------------------------
    virtual Object *getPlayerObject();                                         // Game::getPlayer (the default asks ClientObjectExternals::hooks.getPlayer)
    virtual Object *getClientPlayer();                                         // Game::getClientPlayer (the player as the client side object; the default = getPlayerObject)
    virtual Object *getCameraObject();                                         // Game::getCamera
    virtual bool getCameraFieldOfView(float &horizontal, float &vertical);     // camera object +0x100 / +0x104
    virtual bool getTerrainMapWidth(float &width);                             // TerrainObject::getInstance -> its ClientProceduralTerrainAppearance: the map size in metres
    virtual void preloadImageStyle(const std::string &path);                   // UIManager::GetObjectFromPath(path, TUIImageStyle) (the result is not used)
    virtual bool isSpace();                                                    // Game::isSpace (the distance of the waypoint monitor is 3D in space)

    // ClientWaypointObject
    virtual void setWaypointActive(ClientWaypointObject &waypoint, bool active);
    virtual void createWaypointAt(const std::string &name, const Vector &position);   // the server command "requestWaypointAtPosition" or, offline, a datapad waypoint
    virtual void destroyObject(const NetworkId &id, bool confirm);             // CuiInventoryManager::destroyObject
    virtual void promptRenameWaypoint(ClientWaypointObject &waypoint, int menuType);   // CuiRadialMenuManager::performDefaultAction with the SET_NAME entry
    virtual void setSingleWaypointMode(bool on, ClientObject *selected, bool force);   // sets the single waypoint flag; when on, the selected waypoint is passed along
    virtual void getWaypointVector(int which, std::vector<ClientWaypointObject *> &out);   // which: 1 active, 2 regular, 3 poi
    virtual void createWaypointAtPlayer(const Vector &position);               // DataStorage "buttonNewWaypoint": the waypoint under the player's feet
    virtual UIColor colorOfWaypoint(const ClientWaypointObject &waypoint);       // the colour name -> VectorArgb, then four __ftol into the four colour bytes

    // ---- preferences (CuiPreferences / CuiSettings) ------------------------------------------------------------------------------------------------------------------------
    virtual void setUseWaypointMonitor(bool on);
    virtual bool getShowGroupWaypointsTab();
    virtual bool getShowWaypointIndicators();
    virtual void setShowWaypointIndicators(bool on);
    virtual bool getSingleWaypointModeDefault();
    virtual bool getLoadListSettings();                                        // the guard of the viewer sort settings
    virtual void addPreferencesReceiver(PreferencesReceiver &receiver);
    virtual void removePreferencesReceiver(PreferencesReceiver &receiver);
    // CuiSettings: the values a mediator saves under its debug name.  The default keeps them in memory for the session (not persistent).
    virtual void settingsSaveInteger(const std::string &owner, const char *name, int value);
    virtual bool settingsLoadInteger(const std::string &owner, const char *name, int &value);
    virtual void settingsSaveBoolean(const std::string &owner, const char *name, bool value);
    virtual bool settingsLoadBoolean(const std::string &owner, const char *name, bool &value);
    virtual void settingsSaveString(const std::string &owner, const char *name, const UIString &value);
    virtual bool settingsLoadString(const std::string &owner, const char *name, UIString &value);

    // ---- widgets of other libraries --------------------------------------------------------------------------------------------------------------------------------------------
    // UITreeView (type 0x25): the data source container is at +0x120 (SetDataSourceContainer), selected row, node of a row
    // row of a node, expand, FindParentOfSelectedNode
    virtual UIDataSourceContainer *treeGetContainer(UIWidget &tree);           // +0x120
    virtual void treeSetContainer(UIWidget &tree, UIDataSourceContainer *container, bool rebuild);
    virtual int treeGetSelectedRow(UIWidget &tree);
    virtual void treeSelectRow(UIWidget &tree, int row);
    virtual UIBaseObject *treeGetNodeAt(UIWidget &tree, int row);
    virtual int treeFindRowOfNode(UIWidget &tree, const UIBaseObject *node, int *parentRow);   // 0 when the node is not shown
    virtual void treeExpandRow(UIWidget &tree, int row);
    virtual void treeShowRow(UIWidget &tree, int row);
    virtual void treeClear(UIWidget &tree);                                    // the data source container's slot 29 and the row table
    virtual bool treeHitTest(UIWidget &tree, const UIPoint &point, int &row);
    // UIVolumePage (type 0x27): the selected index
    virtual int volumeGetSelectedIndex(UIWidget &volume);
    virtual void volumeSetSelectedIndex(UIWidget &volume, int index);
    // UIWidget::CancelEffector(UIEffector *) / ExecuteEffector(UIEffector *) with a UIColorEffector (0x43) / UIOpacityEffector (0x49) (the default makes the real calls)
    virtual void effectorCancel(UIWidget &target, UIBaseObject &effector);
    virtual void effectorExecute(UIWidget &target, UIBaseObject &effector);

    // ---- the container viewers of the datapad window --------------------------------------------------------------------------------------------------------------------------
    virtual CuiMediator *createContainerWindow(UIPage &page, int flags);        // new SwgCuiContainerWindow(page, flags) (0xf8 bytes)
    virtual SwgCuiDatapadViewer *createViewer(UIPage &page, int type);          // new SwgCuiContainerViewer(page, type) (0x100 bytes)
    virtual SwgCuiContainerProvider *createDraftProvider();                    // new SwgCuiContainerProviderDraft (0x14 bytes; the draft schematics of the crafting manager); nullptr by default
    virtual void addViewerToWindow(CuiMediator &window, SwgCuiDatapadViewer &viewer);   // hooks the viewer's close callback, id = viewer +0xbc
    virtual void removeViewerFromWindow(CuiMediator &window, SwgCuiDatapadViewer &viewer);

    // the Locations dialog ("locations.txt" ..) -
    virtual bool loadLocations();                                              // new LocationsFile("locations.txt") / parser; false when it cannot be read
    virtual void unloadLocations();
    virtual int getPlanetCount();
    virtual std::string getPlanetName(int planet);
    virtual std::string getPlanetTerrain(int planet);                          // the string the terrain path / warp command uses
    virtual int getLocationCount(int planet);
    virtual std::string getLocationName(int planet, int location);
    virtual bool getLocationPosition(int planet, int location, float &x, float &y, float &z);
    virtual std::string getLocationTerrain(int planet, int location);          // the terrain file name of the location
    // offline mode: `terrainFile` is "terrain/<planet>.trn"; when it differs from the current terrain it must exist (Warning 'The specified terrain file does not exist.' and false
    // otherwise) and the ground scene is rebuilt; `zone` / `zoneChanged` carry the location's zone string, the player is then placed at `position`
    virtual bool teleportOffline(const std::string &terrainFile, const std::string &zone, bool zoneChanged, const Vector &position);
    virtual void activateLoadingScreen();                                      // the loading mediator of the scene type (CuiMediatorFactory::get), then activate(0)

    // the quest journal (QuestJournalManager and the PlayerObject quest helpers)
    virtual void getQuestCategories(bool excludeCompleted, std::vector<Unicode::String> &out);
    virtual void getQuestsOfCategory(const Unicode::String &category, bool excludeCompleted, std::vector<SwgCuiDatapadQuestEntry> &out);
    virtual void getQuestTasks(const std::string &quest, bool excludeCompleted, std::vector<SwgCuiDatapadQuestEntry> &out);
    virtual Unicode::String getQuestDescription(const std::string &quest);     // the text shown for the selected quest or task
    virtual Unicode::String formatTimeDuration(int seconds);                   // seconds, days 0, hours 0, minutes 1, seconds 1, short 1
    virtual bool questTaskIsComplete(uint32_t questCrc, int taskId);

    // ---- reporting -------------------------------------------------------------------------------------------------------------------------------------------------
    static void unimplemented(const char *what);                               // logs "UNIMPLEMENTED: <what>" once per distinct text
    static void setHost(SwgCuiDatapadHost *host);                              // nullptr restores the logging default
    static SwgCuiDatapadHost &get();                                           // the installed host, else the logging default
};

#endif
