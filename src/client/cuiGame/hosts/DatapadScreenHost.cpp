// DatapadScreenHost.cpp -- the production SwgCuiDatapadHost: the datapad window (SwgCuiDataStorage), the planet map, the waypoint monitor and the locations dialog over Game, the
// camera and terrain, the preferences / settings stores, UIVolumePage, the inventory container as the datapad's container viewer and the server waypoint request.
// The quest journal queries (QuestJournalManager, the player's quest map through DatapadExternals) and the
// locations.txt reader of the Locations dialog (CuiLocationManager) are live.  The offline teleport of that dialog is
// OfflineScene::teleport; still logged by the default: the loading screen it needs (offline mode only).  The single waypoint mode and ClientWaypointObject::setWaypointActive are bound below; the waypoint rename prompt is
// CuiRadialMenuManager::performDefaultAction(waypoint, false, SET_NAME 0x32), which the radial menu's "setName" action turns into the input box.
#include "SwgCuiDatapadHost.h"

#include "Camera.h"
#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "CuiInventoryManager.h"
#include "CuiLocationManager.h"
#include "CuiPreferences.h"
#include "CuiRadialMenuManager.h"
#include "CuiSettings.h"
#include "CuiUtils.h"
#include "DatapadExternals.h"
#include "Game.h"
#include "Object.h"
#include "OfflineScene.h"
#include "QuestJournalManager.h"
#include "ScreenHostsInternal.h"
#include "SwgCuiContainerProviderDraft.h"
#include "SwgCuiInventoryContainer.h"
#include "SwgCuiInventoryInfo.h"
#include "TerrainObject.h"
#include "UIManager.h"
#include "UIVolumePage.h"
#include "UnicodeUtils.h"
#include "Callback.h"

#include <cstdio>
#include <map>

namespace
{
    class PreferencesAdapter : public CallbackReceiver
    {
    public:
        explicit PreferencesAdapter(SwgCuiDatapadHost::PreferencesReceiver &receiver) : m_receiver(receiver) {}
        virtual void performCallback() { m_receiver.receive(); }
        SwgCuiDatapadHost::PreferencesReceiver &m_receiver;
    };

    // new SwgCuiInventoryContainer(page, type) as the datapad's container viewer (view types 1 data, 3 draft, 4 waypoints, 5 poi)
    class ContainerViewer : public SwgCuiDatapadViewer
    {
    public:
        ContainerViewer(UIPage &page, int type) : m_container(new SwgCuiInventoryContainer(page, static_cast<SwgCuiInventoryContainer::Type>(type))) { m_container->fetch(); }
        virtual ~ContainerViewer() { m_container->release(); }
        virtual CuiMediator *getMediator() { return m_container; }
        virtual void setProvider(SwgCuiContainerProvider *provider) { m_container->setContainerProvider(provider); }
        virtual void setViewMode(int mode) { m_container->setViewType(static_cast<SwgCuiInventoryContainer::ViewType>(mode)); }
        virtual int getViewMode() const { return static_cast<int>(m_container->getViewType()); }
        virtual ClientObject *getContainerObject() { return m_container->getContainerObject(); }
        virtual ClientObject *getLastSelectedObject() { return m_container->getLastSelection(); }
        virtual void getSortSettings(int &column, int &selection)
        {
            UITableModel::SortDirection direction = UITableModel::SD_up;
            m_container->getCurrentSortOnColumnState(column, direction);
            selection = static_cast<int>(direction);
        }
        virtual int getSortColumn() { return m_container->getDefaultSortColumn(); }
        virtual void setSortSettings(int column, int selection) { m_container->setCurrentSortOnColumnState(column, static_cast<UITableModel::SortDirection>(selection)); }
        virtual void setContainerObject(ClientObject *container, const std::string &slotName) { m_container->setContainerObject(container, slotName); }
        virtual void setOwnedByUI(bool ownedByUI) { m_container->setOwnedByUI(ownedByUI); }                                    // 0x0fc (the inline store)

    private:
        SwgCuiInventoryContainer *m_container;
    };

    // one quest journal row of the tree (a QuestJournalManager record): the summary text, the active flag (+0x48), the visible flag (+0x40) and the task
    // number (+0x4c: -1 for a quest of the player, 0 for a row of quests.iff, the task id for a task)
    SwgCuiDatapadQuestEntry toEntry(const QuestJournalManager::QuestRecord &record)
    {
        SwgCuiDatapadQuestEntry entry;
        entry.name = record.name;
        entry.title = record.detailed;
        entry.summary = record.summary;
        entry.isActive = record.active;
        entry.isTask = record.task >= 0 && record.name.find(':') != std::string::npos;
        entry.visible = record.visible;
        entry.taskId = record.task;
        return entry;
    }

    class ProductionDatapadHost : public SwgCuiDatapadHost
    {
    public:
        ~ProductionDatapadHost()
        {
            delete m_locations;
            for (std::map<PreferencesReceiver *, PreferencesAdapter *>::iterator i = m_adapters.begin(); i != m_adapters.end(); ++i)
                delete i->second;
        }

        // ---- Game: the player and the camera -------------------------------------------------------------------------------------------------------
        Object *getPlayerObject() override { return Game::getPlayer(); }
        Object *getClientPlayer() override { return Game::getPlayer(); }
        Object *getCameraObject() override { return Game::getCamera(); }
        bool getCameraFieldOfView(float &horizontal, float &vertical) override                                           // camera +0x100 / +0x104
        {
            const Camera *const camera = dynamic_cast<const Camera *>(Game::getCamera());
            if (!camera)
                return false;
            horizontal = camera->getHorizontalFieldOfView();
            vertical = camera->getVerticalFieldOfView();
            return true;
        }
        bool getTerrainMapWidth(float &width) override
        {
            const TerrainObject *const terrain = TerrainObject::getConstInstance();
            if (!terrain)
                return false;
            width = terrain->getMapWidthInMeters();
            return true;
        }
        void preloadImageStyle(const std::string &path) override { UIManager::gUIManager().GetObjectFromPath(path.c_str()); }   // the result is not used
        bool isSpace() override { return Game::isSpace(); }
        // the single player branch of SwgCuiLocations::OnButtonPressed: another terrain builds a new single player GroundScene
        // a new camera path goes to the portal camera, the player is warped through its controller (OfflineScene.cpp)
        bool teleportOffline(const std::string &terrainFile, const std::string &zone, bool zoneChanged, const Vector &position) override
        {
            return OfflineScene::teleport(terrainFile, zone, zoneChanged, position);
        }

        // ---- waypoints -----------------------------------------------------------------------------------------------------------------------------
        void createWaypointAt(const std::string &name, const Vector &position) override
        {
            ClientWaypointObject::requestWaypoint(Unicode::narrowToWide(name), position);
        }
        void createWaypointAtPlayer(const Vector &position) override { ClientWaypointObject::requestWaypoint(Unicode::String(), position); }
        void setWaypointActive(ClientWaypointObject &waypoint, bool active) override { waypoint.setWaypointActive(active); }
        void setSingleWaypointMode(bool on, ClientObject *selected, bool force) override { ClientWaypointObject::setSingleWaypointMode(on, selected, force); }
        void getWaypointVector(int which, std::vector<ClientWaypointObject *> &out) override
        {
            out.clear();
            if (which == 1)
                ClientWaypointObject::getActiveWaypoints(out);
            else if (which == 2)
                ClientWaypointObject::getRegularWaypoints(out);
            else if (which == 3)
            {
                std::vector<const ClientWaypointObject *> poi;
                ClientWaypointObject::getPoiWaypoints(poi);
                for (size_t i = 0; i < poi.size(); ++i)
                    out.push_back(const_cast<ClientWaypointObject *>(poi[i]));
            }
        }
        UIColor colorOfWaypoint(const ClientWaypointObject &waypoint) override
        {
            const VectorArgb color = waypoint.getColorArgb();
            const CuiUtils::VectorArgb converted = { color.a, color.r, color.g, color.b };
            return CuiUtils::convertColor(converted);
        }
        void destroyObject(const NetworkId &id, bool confirm) override { CuiInventoryManager::destroyObject(id, confirm); }
        // the default radial action of the SET_NAME entry of the waypoint (the second argument of the call is the menu type, not a length)
        void promptRenameWaypoint(ClientWaypointObject &waypoint, int menuType) override { CuiRadialMenuManager::performDefaultAction(waypoint, false, menuType); }

        // ---- preferences ---------------------------------------------------------------------------------------------------------------------------
        void setUseWaypointMonitor(bool on) override { CuiPreferences::setUseWaypointMonitor(on); }
        bool getShowGroupWaypointsTab() override { return CuiPreferences::getShowGroupWaypoints(); }
        bool getShowWaypointIndicators() override { return CuiPreferences::getShowWaypointArrowsOnscreen(); }
        void setShowWaypointIndicators(bool on) override { CuiPreferences::setShowWaypointArrowsOnscreen(on); }
        bool getSingleWaypointModeDefault() override { return CuiSettings::isNewPlayer(); }
        bool getLoadListSettings() override { return CuiPreferences::getAutoSortDataPadContents(); }
        void addPreferencesReceiver(PreferencesReceiver &receiver) override                                              // on the callback
        {
            if (m_adapters.find(&receiver) != m_adapters.end())
                return;
            PreferencesAdapter *const adapter = new PreferencesAdapter(receiver);
            m_adapters[&receiver] = adapter;
            CuiPreferences::getShowGroupWaypointsCallback().attachReceiver(*adapter);
        }
        void removePreferencesReceiver(PreferencesReceiver &receiver) override
        {
            std::map<PreferencesReceiver *, PreferencesAdapter *>::iterator i = m_adapters.find(&receiver);
            if (i == m_adapters.end())
                return;
            CuiPreferences::getShowGroupWaypointsCallback().detachReceiver(*i->second);
            delete i->second;
            m_adapters.erase(i);
        }
        void settingsSaveInteger(const std::string &owner, const char *name, int value) override { CuiSettings::saveInteger(owner, name, value); }
        bool settingsLoadInteger(const std::string &owner, const char *name, int &value) override { return CuiSettings::loadInteger(owner, name, value); }
        void settingsSaveBoolean(const std::string &owner, const char *name, bool value) override { CuiSettings::saveBoolean(owner, name, value); }
        bool settingsLoadBoolean(const std::string &owner, const char *name, bool &value) override { return CuiSettings::loadBoolean(owner, name, value); }
        void settingsSaveString(const std::string &owner, const char *name, const UIString &value) override { CuiSettings::saveString(owner, name, value); }
        bool settingsLoadString(const std::string &owner, const char *name, UIString &value) override { return CuiSettings::loadString(owner, name, value); }

        // ---- widgets ---------------------------------------------------------------------------------------------------------------------------------
        int volumeGetSelectedIndex(UIWidget &volume) override { UIVolumePage *const v = dynamic_cast<UIVolumePage *>(&volume); return v ? v->GetLastSelectedIndex() : -1; }
        void volumeSetSelectedIndex(UIWidget &volume, int index) override { if (UIVolumePage *const v = dynamic_cast<UIVolumePage *>(&volume)) v->SetSelectionIndex(index); }

        // ---- the container viewers of the datapad window -----------------------------------------------------------------------------------------------
        SwgCuiDatapadViewer *createViewer(UIPage &page, int type) override { return new ContainerViewer(page, type); }
        SwgCuiContainerProvider *createDraftProvider() override { return new SwgCuiContainerProviderDraft; }

        // ---- the info pane of the datapad window: the inventory info mediator, following the selection of each viewer --------------------------------
        CuiMediator *createContainerWindow(UIPage &page, int flags) override { return new SwgCuiInventoryInfo(page, flags != 0); }
        void addViewerToWindow(CuiMediator &window, SwgCuiDatapadViewer &viewer) override
        {
            SwgCuiInventoryInfo *const info = dynamic_cast<SwgCuiInventoryInfo *>(&window);
            SwgCuiInventoryContainer *const container = dynamic_cast<SwgCuiInventoryContainer *>(viewer.getMediator());
            if (info && container)
                info->connectToSelection(container->getTransceiverSelection());
        }
        void removeViewerFromWindow(CuiMediator &window, SwgCuiDatapadViewer &viewer) override
        {
            SwgCuiInventoryInfo *const info = dynamic_cast<SwgCuiInventoryInfo *>(&window);
            SwgCuiInventoryContainer *const container = dynamic_cast<SwgCuiInventoryContainer *>(viewer.getMediator());
            if (info && container)
                info->disconnectFromSelection(container->getTransceiverSelection());
        }

        // ---- the quest journal text --------------------------------------------------------------------------------------------------------------------
        Unicode::String formatTimeDuration(int seconds) override                                                         // seconds, days 0, hours 0, minutes 1, seconds 1, short 1
        {
            Unicode::String text;
            CuiUtils::FormatTimeDuration(text, static_cast<time_t>(seconds), false, false, true, true, true);
            return text;
        }

        // ---- the quest journal --------------------------------------------------------------------------------------------------------------
        void getQuestCategories(bool excludeCompleted, std::vector<Unicode::String> &out) override
        {
            out = QuestJournalManager::getCategories(excludeCompleted);
        }
        void getQuestsOfCategory(const Unicode::String &category, bool excludeCompleted, std::vector<SwgCuiDatapadQuestEntry> &out) override
        {
            out.clear();
            const std::vector<QuestJournalManager::QuestRecord *> records = QuestJournalManager::getQuestsOfCategory(category, excludeCompleted);
            for (size_t i = 0; i < records.size(); ++i)
                out.push_back(toEntry(*records[i]));
        }
        void getQuestTasks(const std::string &quest, bool excludeCompleted, std::vector<SwgCuiDatapadQuestEntry> &out) override
        {
            out.clear();
            const std::vector<QuestJournalManager::QuestRecord *> records = QuestJournalManager::getGroupQuests(quest, excludeCompleted);
            for (size_t i = 0; i < records.size(); ++i)
                out.push_back(toEntry(*records[i]));
        }
        Unicode::String getQuestDescription(const std::string &quest) override { return QuestJournalManager::getQuestDescription(quest); }
        bool questTaskIsComplete(uint32_t questCrc, int taskId) override
        {
            return DatapadExternals::hooks().questTaskIsComplete(questCrc, taskId);
        }

        // ---- the Locations dialog: locations.txt ---------------------------------------------------------------------------------------------------
        bool loadLocations() override                                                                                    // new CuiLocationManager("locations.txt")
        {
            delete m_locations;
            m_locations = new CuiLocationManager("locations.txt");
            return true;
        }
        void unloadLocations() override { delete m_locations; m_locations = nullptr; }
        int getPlanetCount() override { return m_locations ? m_locations->getNumberOfPlanets() : 0; }
        std::string getPlanetName(int planet) override { return m_locations ? m_locations->getPlanetDisplayName(planet) : std::string(); }
        std::string getPlanetTerrain(int planet) override { return m_locations ? m_locations->getPlanetName(planet) : std::string(); }
        int getLocationCount(int planet) override { return m_locations ? m_locations->getNumberOfLocations(planet) : 0; }
        std::string getLocationName(int planet, int location) override { return m_locations ? m_locations->getLocationName(planet, location) : std::string(); }
        bool getLocationPosition(int planet, int location, float &x, float &y, float &z) override
        {
            x = y = z = 0.0f;
            if (!m_locations)
                return false;
            const Vector &position = m_locations->getLocationPosition(planet, location);
            x = position.x;
            y = position.y;
            z = position.z;
            return true;
        }
        std::string getLocationTerrain(int planet, int location) override
        {
            return m_locations ? m_locations->getLocationCameraPathName(planet, location) : std::string();
        }

    private:
        CuiLocationManager *m_locations = nullptr;
        std::map<PreferencesReceiver *, PreferencesAdapter *> m_adapters;
    };

    ProductionDatapadHost s_datapadHost;
}

void ScreenHostsInternal::installDatapadHost() { SwgCuiDatapadHost::setHost(&s_datapadHost); }
void ScreenHostsInternal::removeDatapadHost() { SwgCuiDatapadHost::setHost(nullptr); }
bool ScreenHostsInternal::isDatapadHostInstalled() { return &SwgCuiDatapadHost::get() == &s_datapadHost; }

void ScreenHostsInternal::requestWaypoint(const Unicode::String &name, const std::string &planet, const Vector &position) { ClientWaypointObject::requestWaypoint(name, planet, position); }
