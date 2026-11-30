// InventoryHost.cpp -- see InventoryHost.h.
#include "InventoryHost.h"

#include "CuiMediatorHost.h"
#include "CuiIconHost.h"

#include <cstdio>
#include <set>

namespace
{
    InventoryHost *s_host = nullptr;

    std::set<std::string> &reports()
    {
        static std::set<std::string> *const logged = new std::set<std::string>;
        return *logged;
    }

    std::set<std::string> &warnings()
    {
        static std::set<std::string> *const logged = new std::set<std::string>;
        return *logged;
    }
}

void InventoryHost::unimplemented(const char *what)
{
    const std::string text(what ? what : "");
    if (reports().insert(text).second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", text.c_str());
}

void InventoryHost::warning(const char *text)
{
    const std::string s(text ? text : "");
    if (warnings().insert(s).second)
        std::fprintf(stderr, "WARNING: %s\n", s.c_str());
}

bool InventoryHost::wasWarned(const char *text) { return warnings().count(std::string(text ? text : "")) != 0; }

void InventoryHost::resetUnimplementedReports() { reports().clear(); warnings().clear(); }
bool InventoryHost::wasReported(const char *what) { return reports().count(std::string(what ? what : "")) != 0; }

void InventoryHost::setHost(InventoryHost *host) { s_host = host; }

InventoryHost &InventoryHost::get()
{
    static InventoryHost defaultHost;
    return s_host ? *s_host : defaultHost;
}

Object *InventoryHost::getPlayer()
{
    unimplemented("InventoryHost::getPlayer (Game::getPlayer)");
    return nullptr;
}

Object *InventoryHost::getPlayerCreature()
{
    unimplemented("InventoryHost::getPlayerCreature (Game::getPlayerCreature)");
    return nullptr;
}

bool InventoryHost::isSinglePlayer()
{
    return false;   // Game::getSinglePlayer is false in a client that talks to a server
}

bool InventoryHost::isContainerRangeCheckDisabled()
{
    return false;   // ConfigFile "ClientGame/0fd345d9" default 0
}

const Object *InventoryHost::getFirstParentInWorld(const Object &)
{
    unimplemented("InventoryHost::getFirstParentInWorld (ContainerInterface::getFirstParentInWorld)");
    return nullptr;
}

bool InventoryHost::getRangeForMenuType(int, float &)
{
    unimplemented("InventoryHost::getRangeForMenuType (RadialMenuManager)");
    return false;
}

Unicode::String InventoryHost::getObjectTypeLocalizedName(const ClientObject &)
{
    unimplemented("InventoryHost::getObjectTypeLocalizedName (ClientObject::getGameObjectTypeLocalizedName)");
    return Unicode::String();
}

Unicode::String InventoryHost::getTypeLocalizedName(int)
{
    unimplemented("InventoryHost::getTypeLocalizedName (GameObjectTypes::getLocalizedName)");
    return Unicode::String();
}

float InventoryHost::getObjectIconSize()
{
    unimplemented("InventoryHost::getObjectIconSize (CuiPreferences)");
    return 1.0f;
}

void InventoryHost::setObjectIconSize(float)
{
    unimplemented("InventoryHost::setObjectIconSize (CuiPreferences)");
}

bool InventoryHost::getShowIconNames()
{
    unimplemented("InventoryHost::getShowIconNames (CuiPreferences)");
    return false;
}

bool InventoryHost::getRotateInventoryObjects()
{
    return CuiIconHost::get().getRotateInventoryObjects();   // CuiPreferences through the icon host
}

bool InventoryHost::getAutoSortInventoryContents()
{
    unimplemented("InventoryHost::getAutoSortInventoryContents (CuiPreferences)");
    return false;
}

Callback *InventoryHost::getObjectIconCallback()
{
    unimplemented("InventoryHost::getObjectIconCallback (CuiPreferences)");
    return nullptr;
}

void InventoryHost::saveBoolSetting(const std::string &owner, const char *name, bool value)
{
    CuiMediatorHost::Services &services = CuiMediatorHost::services();
    if (services.settingsSaveBoolean)
        services.settingsSaveBoolean(owner, name, value);
    else
        unimplemented("InventoryHost::saveBoolSetting (CuiSettings::saveBoolean)");
}

bool InventoryHost::loadBoolSetting(const std::string &owner, const char *name, bool &value)
{
    CuiMediatorHost::Services &services = CuiMediatorHost::services();
    if (!services.settingsLoadBoolean)
    {
        unimplemented("InventoryHost::loadBoolSetting (CuiSettings::loadBoolean)");
        return false;
    }
    services.settingsLoadBoolean(owner, name, value);
    return true;
}

void InventoryHost::saveIntSetting(const std::string &, const std::string &, int)
{
    unimplemented("InventoryHost::saveIntSetting (CuiSettings::saveInteger)");
}

bool InventoryHost::loadIntSetting(const std::string &, const std::string &, int &)
{
    unimplemented("InventoryHost::loadIntSetting (CuiSettings::loadInteger)");
    return false;
}

bool InventoryHost::dragManagerHandleDrop(const CuiDragInfo &, ClientObject &, const std::string &)
{
    unimplemented("InventoryHost::dragManagerHandleDrop (CuiDragManager::handleDrop)");
    return false;
}

bool InventoryHost::dragManagerIsDropOk(const CuiDragInfo &, ClientObject &, const std::string &)
{
    unimplemented("InventoryHost::dragManagerIsDropOk (CuiDragManager::isDropOk)");
    return false;
}

CuiMediator *InventoryHost::createEquipmentMediator(UIPage &)
{
    unimplemented("InventoryHost::createEquipmentMediator (SwgCuiInventoryEquipment)");
    return nullptr;
}

void InventoryHost::equipmentSetupCharacterViewer(CuiMediator &, ClientObject *)
{
    unimplemented("InventoryHost::equipmentSetupCharacterViewer (SwgCuiInventoryEquipment)");
}

CuiMediator *InventoryHost::createInfoMediator(UIPage &)
{
    unimplemented("InventoryHost::createInfoMediator (SwgCuiInventoryInfo)");
    return nullptr;
}

void InventoryHost::infoSetObject(CuiMediator &, ClientObject *, bool)
{
    unimplemented("InventoryHost::infoSetObject (SwgCuiInventoryInfo)");
}

CuiMediator *InventoryHost::createMoneyMediator(UIPage &)
{
    unimplemented("InventoryHost::createMoneyMediator (CuiMoney)");
    return nullptr;
}

void InventoryHost::moneySetObjectId(CuiMediator &, const NetworkId &)
{
    unimplemented("InventoryHost::moneySetObjectId (CuiMoney)");
}

void InventoryHost::createSinglePlayerInventory(ClientObject &, const char *, const char *const *, int, const char *)
{
    unimplemented("InventoryHost::createSinglePlayerInventory (SwgCuiInventory::setupPlayerInventory: ObjectTemplate::createObject + container transfers)");
}
