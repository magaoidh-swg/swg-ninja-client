// SwgCuiResourceSetup.h -- the factory registrations of the four harvester pages, the install of the two managers, and the bindings of the survey window to the seams of the HUD
// window manager (SwgCuiHudWindowManagerGround, package) and to the controller messages of the harvester.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_SWGCUIRESOURCESETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_SWGCUIRESOURCESETUP_H

#include "Unicode.h"

#include <string>

namespace MessageDispatch { class MessageBase; }
class ClientProceduralTerrainAppearance;
class CuiMediator;
class CuiWorkspace;
class SwgCuiSurvey;

namespace SwgCuiResourceSetup
{
    struct MediatorNames
    {
        static const char *const ResourceExtraction;             // "WS_ResourceExtraction"
        static const char *const Hopper;                         // "WS_ResourceExtraction_Hopper"
        static const char *const Quantity;                       // "WS_ResourceExtraction_Quantity"
        static const char *const SetResource;                    // "WS_ResourceExtraction_SetResource"
    };

    // Idempotent (a name that is already registered keeps its constructor).  Also chains the HUD hooks (installHudHooks).
    void installMediators();

    // CuiSurveyManager::install and CuiResourceManager::install: the client's manager install chain calls them once
    void installManagers();

    // toggles the survey window of `workspace` (creates it with SwgCuiSurvey::createInto when the workspace has none)
    SwgCuiSurvey *toggleSurveyWindow(CuiWorkspace &workspace);

    // the survey part: hands a ResourceListForSurveyMessage / SurveyMessage to the survey window of the game workspace.  True when `message` was one of the two (handled
    // whether or not the window exists).
    bool handleSurveyMessage(const MessageDispatch::MessageBase &message);

    // the survey part of SwgCuiHudWindowManagerGround::update: TerrainObject::getInstance and the dynamic_cast of its appearance to
    // ClientProceduralTerrainAppearance, then Game::getPlayer; with both, the survey window of `workspace` (findMediatorByType)
    // that is active (+0x1c & 0x800) and has a survey redraws its map.  The terrain comes from the source the application sets (setTerrainSource): the
    // real TerrainObject classes may only be linked into the executable.  Without a source nothing is redrawn and UNIMPLEMENTED is logged once.
    typedef ClientProceduralTerrainAppearance *(*TerrainSource)();
    void setTerrainSource(TerrainSource source);
    void updateSurveyWindow(CuiWorkspace *workspace);

    // the "getSample" case of the base HUD router: the id (the static, set to "getSample" by the initialiser and
    // registered by the constructor) runs CuiSurveyManager::doGetSample and the router answers true.  the router of the toolbar library (it cannot link
    // this package) left the id on "registered but its route is not reconstructed"; installHudHooks chains this route into SwgCuiToolbarHost::Services::routeAction, which the
    // router asks first.  True when `id` was "getSample".
    bool routeHudAction(const std::string &id);

    // Chains toggleSurveyWindow / handleSurveyMessage / routeHudAction in front of the SwgCuiToolbarHost hooks and binds SwgCuiToolbarHost::Services::updateSurveyWindow.  Idempotent.
    void installHudHooks();
    void resetHudHooksForTests();       // forgets that the hooks were chained (the caller reset SwgCuiToolbarHost::services())

    // the "harvester" case: the parameter is the harvester id (a decimal text); it becomes the current harvester (CuiResourceManager::setHarvester) and
    // "WS_ResourceExtraction" is toggled in the workspace; in a client that talks to a server its data page stays hidden until the synchronized ui arrives
    void openHarvester(const Unicode::String &params);
    // registers the CuiAction "harvester" (once; CuiActionManager through SwgCuiToolbarHost::addAction)
    void installHarvesterAction();
}

#endif
