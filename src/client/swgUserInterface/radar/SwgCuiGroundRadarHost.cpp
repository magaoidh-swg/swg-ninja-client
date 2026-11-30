// SwgCuiGroundRadarHost.cpp -- see SwgCuiGroundRadarHost.h.
#include "SwgCuiGroundRadarHost.h"

#include "ClientWaypointObject.h"
#include "Colors.h"
#include "CuiMediatorHost.h"
#include "CuiSoundManager.h"
#include "StringId.h"
#include "UIEffector.h"
#include "UIPage.h"
#include "UIWidget.h"

#include <cstdio>

namespace
{
    std::set<std::string> &reports()
    {
        static std::set<std::string> s_reports;
        return s_reports;
    }
}

SwgCuiGroundRadarHost::Services &SwgCuiGroundRadarHost::services()
{
    static Services s_services;
    return s_services;
}

void SwgCuiGroundRadarHost::reset()
{
    services() = Services();
    clearUnimplementedReports();
}

void SwgCuiGroundRadarHost::reportUnimplemented(const char *what)
{
    if (reports().insert(what).second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
}

const std::set<std::string> &SwgCuiGroundRadarHost::unimplementedReports() { return reports(); }
void SwgCuiGroundRadarHost::clearUnimplementedReports() { reports().clear(); }

float SwgCuiGroundRadarHost::getElapsedTime()
{
    Services &s = services();
    if (s.getElapsedTime)
        return s.getElapsedTime();
    CuiMediatorHost::Services &mediator = CuiMediatorHost::services();
    if (mediator.getElapsedTime)
        return mediator.getElapsedTime();
    reportUnimplemented("SwgCuiGroundRadar: Game::getElapsedTime");
    return 0.0f;
}

ClientProceduralTerrainAppearance *SwgCuiGroundRadarHost::getTerrainAppearance()
{
    Services &s = services();
    if (s.getTerrainAppearance)
        return s.getTerrainAppearance();
    reportUnimplemented("SwgCuiGroundRadar: TerrainObject::getInstance->getAppearance: no radar texture without it");
    return nullptr;
}

// ClientUserInterface/groundRadarTerrainEnabled, showRadarNPCs, showGameObjectArrowsOnRadar default to true in CuiPreferences (config defaults)
bool SwgCuiGroundRadarHost::getGroundRadarTerrainEnabled() { Services &s = services(); return s.getGroundRadarTerrainEnabled ? s.getGroundRadarTerrainEnabled() : true; }
bool SwgCuiGroundRadarHost::getShowRadarNPCs() { Services &s = services(); return s.getShowRadarNPCs ? s.getShowRadarNPCs() : true; }
bool SwgCuiGroundRadarHost::getShowGameObjectArrowsOnRadar() { Services &s = services(); return s.getShowGameObjectArrowsOnRadar ? s.getShowGameObjectArrowsOnRadar() : true; }

void SwgCuiGroundRadarHost::settingsSaveInteger(const std::string &owner, const char *name, int value)
{
    Services &s = services();
    if (s.settingsSaveInteger)
        s.settingsSaveInteger(owner, name, value);
    else
        reportUnimplemented("SwgCuiGroundRadar: CuiSettings::saveInteger");
}

bool SwgCuiGroundRadarHost::settingsLoadInteger(const std::string &owner, const char *name, int &value)
{
    Services &s = services();
    if (s.settingsLoadInteger)
        return s.settingsLoadInteger(owner, name, value);
    reportUnimplemented("SwgCuiGroundRadar: CuiSettings::loadInteger");
    return false;
}

void SwgCuiGroundRadarHost::settingsSaveBoolean(const std::string &owner, const char *name, bool value)
{
    Services &s = services();
    if (s.settingsSaveBoolean)
        s.settingsSaveBoolean(owner, name, value);
    else if (CuiMediatorHost::services().settingsSaveBoolean)
        CuiMediatorHost::services().settingsSaveBoolean(owner, name, value);
    else
        reportUnimplemented("SwgCuiGroundRadar: CuiSettings::saveBoolean");
}

bool SwgCuiGroundRadarHost::settingsLoadBoolean(const std::string &owner, const char *name, bool &value)
{
    Services &s = services();
    if (s.settingsLoadBoolean)
        return s.settingsLoadBoolean(owner, name, value);
    reportUnimplemented("SwgCuiGroundRadar: CuiSettings::loadBoolean");
    return false;
}

void SwgCuiGroundRadarHost::addAction(const char *name, ActionHandler *action, bool ownedByManager)
{
    Services &s = services();
    if (s.addAction)
        s.addAction(name, action, ownedByManager);
    else
        reportUnimplemented("SwgCuiGroundRadar: CuiActionManager::addAction");
}

void SwgCuiGroundRadarHost::removeAction(ActionHandler *action)
{
    Services &s = services();
    if (s.removeAction)
        s.removeAction(action);
    else
        reportUnimplemented("SwgCuiGroundRadar: CuiActionManager::removeAction");
}

bool SwgCuiGroundRadarHost::performAction(const char *name, const UIString &params)
{
    Services &s = services();
    if (s.performAction)
        return s.performAction(name, params);
    reportUnimplemented("SwgCuiGroundRadar: CuiActionManager::performAction");
    return false;
}

void SwgCuiGroundRadarHost::playSound(const char *soundName)
{
    Services &s = services();
    if (s.playSound)
        s.playSound(soundName);
    else
        CuiSoundManager::play(soundName);
}

void SwgCuiGroundRadarHost::setTooltipCallback(UIPage &page, TooltipProvider *provider)
{
    Services &s = services();
    if (s.setTooltipCallback)
        s.setTooltipCallback(page, provider);
    else
        page.SetTooltipCallback(provider);                                 // the page's tooltip callback slot
}

void SwgCuiGroundRadarHost::executeEffector(UIWidget &widget, UIBaseObject &effector)
{
    Services &s = services();
    if (s.executeEffector)
        s.executeEffector(widget, effector);
    else if (effector.IsA(TUIEffector))
        widget.ExecuteEffector(static_cast<UIEffector &>(effector));      // UIWidget::ExecuteEffector
}

void SwgCuiGroundRadarHost::getActiveWaypoints(std::vector<const ClientWaypointObject *> &out)
{
    Services &s = services();
    if (s.getActiveWaypoints)
        s.getActiveWaypoints(out);
    else
        reportUnimplemented("SwgCuiGroundRadar: ClientWaypointObject::getActiveWaypoints (hook not installed)");
}

VectorArgb SwgCuiGroundRadarHost::getWaypointColor(const ClientWaypointObject &waypoint)
{
    Services &s = services();
    if (s.getWaypointColor)
        return s.getWaypointColor(waypoint);
    reportUnimplemented("SwgCuiGroundRadar: ClientWaypointObject::getColorArgb (the waypoint colour table); the table default solidBlue is used");
    return VectorArgb::solidBlue;
}

void SwgCuiGroundRadarHost::getLastCurrentRegion(StringId &out)
{
    Services &s = services();
    if (s.getLastCurrentRegion)
        s.getLastCurrentRegion(out);
    else
        out = StringId();
}

bool SwgCuiGroundRadarHost::formatObjectDescription(const NetworkId &id, UIString &header, UIString &description, UIString &attributes)
{
    Services &s = services();
    if (s.formatObjectDescription)
        return s.formatObjectDescription(id, header, description, attributes);
    reportUnimplemented("SwgCuiGroundRadar: ObjectAttributeManager::formatDescription: no radar tooltips");
    return false;
}

bool SwgCuiGroundRadarHost::getConColor(const CreatureObject &creature, UIColor &out)
{
    Services &s = services();
    if (s.getConColor)
        return s.getConColor(creature, out);
    reportUnimplemented("SwgCuiGroundRadar: the creature consider colour: the con-mode rings get no colour");
    return false;
}
