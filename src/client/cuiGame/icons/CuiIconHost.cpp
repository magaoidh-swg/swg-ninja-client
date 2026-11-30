// CuiIconHost.cpp -- see CuiIconHost.h.
#include "CuiIconHost.h"

#include "ClientMacroManager.h"
#include "Command.h"
#include "CommandTable.h"
#include "Crc.h"
#include "MoodManager.h"
#include "MoodManagerClient.h"
#include "SocialsManager.h"

#include <cstdio>
#include <set>

namespace
{
    CuiIconHost *s_host = nullptr;
}

void CuiIconHost::unimplemented(const char *what)
{
    static std::set<std::string> *const logged = new std::set<std::string>;
    const std::string text(what ? what : "");
    if (logged->insert(text).second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", text.c_str());
}

void CuiIconHost::setHost(CuiIconHost *host) { s_host = host; }

CuiIconHost &CuiIconHost::get()
{
    static CuiIconHost defaultHost;
    return s_host ? *s_host : defaultHost;
}

const Object *CuiIconHost::getPlayerCreature()
{
    unimplemented("CuiIconHost::getPlayerCreature (Game::getPlayerCreature)");
    return nullptr;
}

bool CuiIconHost::getRotateInventoryObjects()
{
    unimplemented("CuiIconHost::getRotateInventoryObjects (CuiPreferences)");
    return false;
}

uint32_t CuiIconHost::getSocialIdForCommandName(const std::string &)
{
    unimplemented("CuiIconHost::getSocialIdForCommandName (CuiSocialsManager)");
    return 0;
}

bool CuiIconHost::getSocialNameByType(uint32_t type, std::string &name)
{
    return SocialsManager::getSocialNameByType(type, name);
}

const Unicode::String &CuiIconHost::getMoodCommand()
{
    return MoodManagerClient::getMoodCommand();
}

uint32_t CuiIconHost::getMoodByName(const Unicode::String &localizedName)
{
    return MoodManagerClient::getMoodByName(localizedName);
}

bool CuiIconHost::getMoodCanonicalName(uint32_t moodId, std::string &name)
{
    return MoodManager::getCanonicalName(moodId, name);
}

bool CuiIconHost::getCommandDisplayGroup(const std::string &commandName, uint32_t &displayGroup)
{
    const Command &command = CommandTable::getCommand(Crc::normalizeAndCalculate(commandName.c_str()));
    if (command.isNull())
        return false;
    displayGroup = command.m_displayGroup;
    return true;
}

bool CuiIconHost::findMacroIcon(const std::string &macroName, std::string &iconName)
{
    const ClientMacroManager::Data *const data = ClientMacroManager::findMacroData(macroName);
    if (!data)
        return false;
    iconName = data->icon;
    return true;
}

bool CuiIconHost::isCombatCommand(const std::string &)
{
    unimplemented("CuiIconHost::isCombatCommand (CuiCombatManager)");
    return false;
}

UICursor *CuiIconHost::findDefaultCursor(const ClientObject &)
{
    unimplemented("CuiIconHost::findDefaultCursor (Cui::MenuInfoTypes::findDefaultCursor)");
    return nullptr;
}

bool CuiIconHost::formatDescriptionIfNewer(const NetworkId &, Unicode::String &, Unicode::String &, Unicode::String &, bool, int &)
{
    unimplemented("CuiIconHost::formatDescriptionIfNewer (ObjectAttributeManager)");
    return false;
}

bool CuiIconHost::formatDraftSchematicDescriptionIfNewer(ClientObject &, Unicode::String &, Unicode::String &, Unicode::String &, bool, int &)
{
    unimplemented("CuiIconHost::formatDraftSchematicDescriptionIfNewer (DraftSchematicManager)");
    return false;
}

bool CuiIconHost::hasSpriteAppearance(const Object &)
{
    unimplemented("CuiIconHost::hasSpriteAppearance (dynamic_cast to SpriteAppearance, the class is not reconstructed)");
    return false;
}

CuiIconViewer *CuiIconHost::createObjectListViewer()
{
    unimplemented("CuiIconHost::createObjectListViewer (CuiWidget3dObjectListViewer)");
    return nullptr;
}
