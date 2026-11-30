// CuiIconHost.h -- what CuiIconManager needs from neighbours that are reconstructed by other packages or not at all yet.
//
// The icon manager talks to Game, the preferences, the socials and combat managers, the object attribute / draft schematic description formatters, the default cursor
// lookup and the 3D object list widget.  Those are reached through this single interface (as the other cuiGame packages do with their Host classes).  Every method
// has a default that logs UNIMPLEMENTED once and returns a neutral value; the executable (or a test) installs a host with CuiIconHost::setHost.  The original function
// behind every method is named.
#ifndef SWG_CLIENT_CUIGAME_ICONS_CUIICONHOST_H
#define SWG_CLIENT_CUIGAME_ICONS_CUIICONHOST_H

#include "NetworkId.h"
#include "Unicode.h"

#include <cstdint>
#include <string>

class ClientObject;
class CuiIconViewer;
class Object;
class UICursor;

class CuiIconHost
{
public:
    virtual ~CuiIconHost() {}

    virtual const Object *getPlayerCreature();                                       // Game::getPlayerCreature
    virtual bool getRotateInventoryObjects();                                        // CuiPreferences::getRotateInventoryObjects
    virtual uint32_t getSocialIdForCommandName(const std::string &commandName);      // CuiSocialsManager::getSocialIdForCommandName; 0 = not a social
    // the lookups of the icon path: the defaults call the reconstructed SocialsManager / MoodManager / MoodManagerClient / CommandTable / ClientMacroManager
    virtual bool getSocialNameByType(uint32_t type, std::string &name);              // SocialsManager::getSocialNameByType
    virtual const Unicode::String &getMoodCommand();                                 // MoodManagerClient::getMoodCommand
    virtual uint32_t getMoodByName(const Unicode::String &localizedName);            // MoodManagerClient::getMoodByName; 0 = unknown
    virtual bool getMoodCanonicalName(uint32_t moodId, std::string &name);           // MoodManager::getCanonicalName
    // CommandTable::getCommand of the crc of the normalized name: false for the null command, else its display group
    virtual bool getCommandDisplayGroup(const std::string &commandName, uint32_t &displayGroup);
    virtual bool findMacroIcon(const std::string &macroName, std::string &iconName); // ClientMacroManager::findMacroData->icon; false when there is no such macro
    virtual bool isCombatCommand(const std::string &commandName);                    // CuiCombatManager::isCombatCommand
    virtual UICursor *findDefaultCursor(const ClientObject &obj);                    // Cui::MenuInfoTypes::findDefaultCursor
    // ObjectAttributeManager::formatDescriptionIfNewer: true when the description is newer than lastUpdate and was written to the three strings
    virtual bool formatDescriptionIfNewer(const NetworkId &id, Unicode::String &header, Unicode::String &description, Unicode::String &attributes, bool minimal, int &lastUpdate);
    // DraftSchematicManager::formatDescriptionIfNewer for client side objects that are not in the world (draft schematics)
    virtual bool formatDraftSchematicDescriptionIfNewer(ClientObject &obj, Unicode::String &header, Unicode::String &description, Unicode::String &attributes, bool minimal, int &lastUpdate);
    // dynamic_cast<const SpriteAppearance *>(object.getAppearance) (with the type descriptor): sprite appearances get a white ambient light
    virtual bool hasSpriteAppearance(const Object &object);
    // new CuiWidget3dObjectListViewer; NULL when the 3D widget package is not installed
    virtual CuiIconViewer *createObjectListViewer();

    static void unimplemented(const char *what);   // logs "UNIMPLEMENTED: <what>" once per distinct text
    static void setHost(CuiIconHost *host);
    static CuiIconHost &get();                     // the installed host, else the logging default
};

#endif
