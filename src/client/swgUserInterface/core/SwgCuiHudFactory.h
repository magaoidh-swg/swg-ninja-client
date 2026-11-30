// SwgCuiHudFactory.h -- creates, releases, activates and deactivates the heads-up display of the scene kind in use: HudGround for the ground interface, HudSpace for
// the space interface.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CORE_SWGCUIHUDFACTORY_H
#define SWG_CLIENT_SWGUSERINTERFACE_CORE_SWGCUIHUDFACTORY_H

#include <string>

class CuiMediator;

namespace SwgCuiHudFactory
{
    // the scene kind (0 ground, 1 space) as the factory numbers it; every other value has no HUD
    enum SceneKind { SK_ground = 0, SK_space = 1 };

    const char *getHudName(int sceneKind);                 // "HudGround" / "HudSpace" / null
    const char *getTemplatePageName(int sceneKind);        // "templateGroundHUD" / "templateHudSpace" / null
    const char *getPageName(int sceneKind);                // "GroundHUD" / "HudSpace" / null

    void install();                                        // both HUD pages are renamed to their template names
    // activates (create = false) or deactivates the HUD of the scene kind in use; is deactivateHud
    void setHudActive(bool active);
    void deactivateHud();
    CuiMediator *getHud();                                 // the HUD of the scene kind in use, not created (null when it does not exist)
    // true when there is no HUD yet or its settings path differs from the player's (a different character logged in)
    bool needsNewHud();
    // "<login id>/<cluster name>/<network id>" of the player (Game::getPlayerPath; the strings stay empty / "0" without a player)
    std::string getSettingsPath();
    // sets the settings prefix of the scene kind, loads the settings and preferences, releases the old HUD and makes a fresh page from the template when
    // the character changed, binds the scene's input scheme, activates the HUD and sets cursor, shadows and the IME indicator
    void createHud();

    // the page "/pageName" below the UI root becomes the template "/templateName" (it is renamed) when its parent is a page
    void renamePageToTemplate(const std::string &pageName, const std::string &templateName);
    // the old page "/pageName" is removed from the root and a copy of the template, named pageName and linked, takes its place
    void createPageFromTemplate(const std::string &pageName, const std::string &templateName);
}

#endif
