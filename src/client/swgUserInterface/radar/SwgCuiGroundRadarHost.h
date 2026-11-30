// SwgCuiGroundRadarHost.h -- the seams between the ground radar mediator (SwgCuiGroundRadar, BlipPane, WaypointPane) and the classes of other libraries it calls.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RADAR_SWGCUIGROUNDRADARHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_RADAR_SWGCUIGROUNDRADARHOST_H

#include "UIString.h"
#include "UITypes.h"
#include "UIWidget.h"

#include <functional>
#include <set>
#include <string>
#include <vector>

class ClientObject;
class ClientProceduralTerrainAppearance;
class ClientWaypointObject;
class CreatureObject;
class NetworkId;
class StringId;
class UIBaseObject;
class UIPage;
class VectorArgb;

namespace SwgCuiGroundRadarHost
{
    // CuiAction (vtable: [0] deleting destructor, [1] performAction)
    class ActionHandler
    {
    public:
        virtual ~ActionHandler() {}
        virtual bool performAction(const std::string &id, const UIString &params) const = 0;
    };

    // UIWidget::TooltipCallback (the object at SwgCuiGroundRadar +0x88; slot 0 = getTooltip).  The widget has the callback slot (+0xfc), so this is that type.
    typedef UIWidget::TooltipCallback TooltipProvider;

    struct Services
    {
        // ---- Game / TerrainObject --------------------------------------------------------------------------------------------------------------------
        std::function<float()> getElapsedTime;                              // Game::getElapsedTime; default CuiMediatorHost::services.getElapsedTime
        std::function<ClientProceduralTerrainAppearance *()> getTerrainAppearance;     // TerrainObject::getInstance -> dynamic_cast of its appearance
        // ---- CuiPreferences --------------------------------------------------------------------------------------------------------------------------
        std::function<bool()> getGroundRadarTerrainEnabled;                 // ClientUserInterface/groundRadarTerrainEnabled, default true
        std::function<bool()> getShowRadarNPCs;
        std::function<bool()> getShowGameObjectArrowsOnRadar;
        // ---- CuiSettings -----------------------------------------------------------------------------------------------------------------------------
        std::function<void(const std::string &owner, const char *name, int value)> settingsSaveInteger;
        std::function<bool(const std::string &owner, const char *name, int &value)> settingsLoadInteger;
        std::function<void(const std::string &owner, const char *name, bool value)> settingsSaveBoolean;
        std::function<bool(const std::string &owner, const char *name, bool &value)> settingsLoadBoolean;        // no default: CuiMediatorHost's hook cannot say whether the setting exists
        // ---- CuiActionManager ------------------------------------------------------------------------------------------------------------------------
        std::function<void(const char *name, ActionHandler *action, bool ownedByManager)> addAction;
        std::function<void(ActionHandler *action)> removeAction;
        std::function<bool(const char *name, const UIString &params)> performAction;
        // ---- sound / UI ------------------------------------------------------------------------------------------------------------------------------
        std::function<void(const char *soundName)> playSound;               // CuiSoundManager::play (default CuiSoundManager)
        std::function<void(UIPage &page, TooltipProvider *provider)> setTooltipCallback;                          // the page's tooltip callback
        std::function<void(UIWidget &widget, UIBaseObject &effector)> executeEffector;                            // UIWidget::ExecuteEffector
        // ---- world -----------------------------------------------------------------------------------------------------------------------------------
        std::function<void(std::vector<const ClientWaypointObject *> &out)> getActiveWaypoints;                    // the vector of ClientWaypointObject::getActiveWaypoints
        std::function<VectorArgb(const ClientWaypointObject &waypoint)> getWaypointColor;                          // ClientWaypointObject::getColorArgb
        std::function<void(StringId &out)> getLastCurrentRegion;                                                   // ClientRegionManager::getLastCurrentRegion
        // ObjectAttributeManager::formatDescription: the tooltip header / description / attributes of an object; false when nothing is known
        std::function<bool(const NetworkId &id, UIString &header, UIString &description, UIString &attributes)> formatObjectDescription;
        // the consider colour of a creature (the ring colour in con mode); false when there is none
        std::function<bool(const CreatureObject &creature, UIColor &out)> getConColor;
    };

    Services &services();                                // process-wide
    void reset();                                        // all hooks off, the UNIMPLEMENTED log cleared

    // The resolved services (a set hook, else the default described above, else the documented absent behaviour)
    float getElapsedTime();
    ClientProceduralTerrainAppearance *getTerrainAppearance();
    bool getGroundRadarTerrainEnabled();
    bool getShowRadarNPCs();
    bool getShowGameObjectArrowsOnRadar();
    void settingsSaveInteger(const std::string &owner, const char *name, int value);
    bool settingsLoadInteger(const std::string &owner, const char *name, int &value);
    void settingsSaveBoolean(const std::string &owner, const char *name, bool value);
    bool settingsLoadBoolean(const std::string &owner, const char *name, bool &value);
    void addAction(const char *name, ActionHandler *action, bool ownedByManager);
    void removeAction(ActionHandler *action);
    bool performAction(const char *name, const UIString &params);
    void playSound(const char *soundName);
    void setTooltipCallback(UIPage &page, TooltipProvider *provider);
    void executeEffector(UIWidget &widget, UIBaseObject &effector);
    void getActiveWaypoints(std::vector<const ClientWaypointObject *> &out);
    VectorArgb getWaypointColor(const ClientWaypointObject &waypoint);
    void getLastCurrentRegion(StringId &out);
    bool formatObjectDescription(const NetworkId &id, UIString &header, UIString &description, UIString &attributes);
    bool getConColor(const CreatureObject &creature, UIColor &out);

    // "UNIMPLEMENTED: <what>" once per distinct text (stderr), kept for the tests
    void reportUnimplemented(const char *what);
    const std::set<std::string> &unimplementedReports();
    void clearUnimplementedReports();
}

#endif
