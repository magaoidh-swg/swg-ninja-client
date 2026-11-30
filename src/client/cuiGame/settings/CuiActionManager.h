// CuiActionManager.h -- the registry of the named user interface actions ("CuiAction"s) the hot keys, the toolbar, the radial menu and the command parsers perform by id.
//
//
// Model: std::map<int sceneType, std::map<std::string id, {CuiAction *action, bool owned}>>.  The scene types are the CuiActionManager scene types the SwgCuiManager scene
// change selects (0 ground, 1 space, -1 none).  addAction files an action under the CURRENT scene type; performAction looks the id up under the current scene type first and
// under scene type -1 second, so an action registered while no scene type was selected is available in every scene.  addAction does not replace an existing id (std::map insert).
#ifndef SWG_CLIENT_CUIGAME_SETTINGS_CUIACTIONMANAGER_H
#define SWG_CLIENT_CUIGAME_SETTINGS_CUIACTIONMANAGER_H

#include "Unicode.h"

#include <string>
#include <vector>

// clientUserInterface/CuiAction.h: vtable slot 0 the (deleting) destructor, slot 1 performAction
class CuiAction
{
public:
    virtual ~CuiAction() {}
    virtual bool performAction(const std::string &id, const Unicode::String &params) const = 0;     // vtable slot 1
};

class CuiActionManager
{
public:
    static void install();                                  // CuiManagerManager::install step
    static void remove();                                   // CuiManagerManager::remove step
    static bool isInstalled();

    static void setSceneType(int sceneType);
    static void clearSceneType();
    static int getSceneType();

    // false when the id already exists under the current scene type (nothing is stored then; the action stays the caller's)
    static bool addAction(const std::string &id, CuiAction *action, bool ownedByManager);
    static int removeAction(CuiAction *action);             // every entry that holds `action`, in every scene type; the number removed (the actions are not deleted)
    static CuiAction *removeAction(const std::string &id);  // the entry of the current scene type; its action, or null
    static bool performAction(const std::string &id, const Unicode::String &params);
    static bool hasAction(const std::string &id);           // under the current scene type, then under -1

    // test / diagnostic access
    static int getActionCount(int sceneType);               // entries filed under `sceneType` (0 when there is no such map)
    static std::vector<std::string> getActionIds(int sceneType);
};

#endif
