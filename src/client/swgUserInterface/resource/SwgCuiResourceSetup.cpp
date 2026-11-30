// SwgCuiResourceSetup.cpp -- see SwgCuiResourceSetup.h.
#include "SwgCuiResourceSetup.h"

#include "CuiMediatorFactory.h"
#include "CuiResourceManager.h"
#include "CuiSurveyManager.h"
#include "CuiWorkspace.h"
#include "Game.h"
#include "Message.h"
#include "SurveyConsentMessages.h"
#include "SwgCuiResourceExtraction.h"
#include "SwgCuiResourceExtraction_Hopper.h"
#include "SwgCuiResourceExtraction_Quantity.h"
#include "SwgCuiResourceExtraction_SetResource.h"
#include "SwgCuiResourceHost.h"
#include "SwgCuiSurvey.h"
#include "SwgCuiToolbarHost.h"
#include "UIPage.h"
#include "UIString.h"

#include <functional>
#include <typeinfo>

const char *const SwgCuiResourceSetup::MediatorNames::ResourceExtraction = "WS_ResourceExtraction";
const char *const SwgCuiResourceSetup::MediatorNames::Hopper = "WS_ResourceExtraction_Hopper";
const char *const SwgCuiResourceSetup::MediatorNames::Quantity = "WS_ResourceExtraction_Quantity";
const char *const SwgCuiResourceSetup::MediatorNames::SetResource = "WS_ResourceExtraction_SetResource";

namespace
{
    template <typename T> void add(const char *name, const char *path, bool duplicateOnly)
    {
        if (CuiMediatorFactory::findConstructor(name))
            return;
        CuiMediatorFactory::addConstructor(name, new CuiMediatorFactory::Constructor<T>(path, duplicateOnly));
    }

    bool s_hudHooksInstalled = false;
    bool s_harvesterActionInstalled = false;
    SwgCuiResourceSetup::TerrainSource s_terrainSource = nullptr;

    // the CuiAction behind the window manager's "harvester" follow-up (the "harvester" case)
    class HarvesterAction : public SwgCuiToolbarHost::Action
    {
    public:
        virtual bool performAction(const std::string &, const Unicode::String &params) const
        {
            SwgCuiResourceSetup::openHarvester(params);
            return true;
        }
    };
}

void SwgCuiResourceSetup::installMediators()
{
    add<SwgCuiResourceExtraction_SetResource>(MediatorNames::SetResource, "/res.SetResourcePage", true);
    add<SwgCuiResourceExtraction_Quantity>(MediatorNames::Quantity, "/res.QuantityPage", true);
    add<SwgCuiResourceExtraction_Hopper>(MediatorNames::Hopper, "/res.HopperPage", true);
    add<SwgCuiResourceExtraction>(MediatorNames::ResourceExtraction, "/res.HarvesterPage", true);
    installHudHooks();
    installHarvesterAction();
}

void SwgCuiResourceSetup::installManagers()
{
    CuiSurveyManager::install();
    CuiResourceManager::install();
}

// toggles the existing survey window as toggleWorkspaceWindow does, or creates it
SwgCuiSurvey *SwgCuiResourceSetup::toggleSurveyWindow(CuiWorkspace &workspace)
{
    CuiMediator *const existing = workspace.findMediatorByType(typeid(SwgCuiSurvey));
    if (existing)
    {
        if (!existing->isActive())
        {
            existing->activate();
            workspace.focusMediator(*existing, true);
            existing->setEnabled(true);
        }
        else if (existing->isIconified())
            workspace.restoreFromIcon(nullptr, *existing);
        else
            workspace.close(*existing);
        return dynamic_cast<SwgCuiSurvey *>(existing);
    }

    SwgCuiSurvey *const survey = SwgCuiSurvey::createInto(workspace.getPage());
    if (!survey)
        return nullptr;
    survey->setSettingsAutoSizeLocation(true, true);
    workspace.addMediator(*survey);
    survey->activate();
    workspace.focusMediator(*survey, true);
    survey->setEnabled(true);
    return survey;
}

bool SwgCuiResourceSetup::handleSurveyMessage(const MessageDispatch::MessageBase &message)
{
    const bool resourceList = message.isType("ResourceListForSurveyMessage");
    const bool survey = !resourceList && message.isType("SurveyMessage");
    if (!resourceList && !survey)
        return false;

    typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
    const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message);
    CuiWorkspace *const workspace = CuiWorkspace::getGameWorkspace();
    if (!payload || !workspace)
        return true;

    SwgCuiSurvey *const window = dynamic_cast<SwgCuiSurvey *>(workspace->findMediatorByType(typeid(SwgCuiSurvey)));
    Archive::ReadIterator ri = payload->getValue().begin();
    if (resourceList)
    {
        const ResourceListForSurveyMessage unpacked(ri);
        if (window)
            window->setResourceData(unpacked);
    }
    else
    {
        const SurveyMessage unpacked(ri);
        if (window)
            window->setSurveyData(unpacked);
    }
    return true;
}

void SwgCuiResourceSetup::setTerrainSource(TerrainSource source) { s_terrainSource = source; }

// the part before the base class update
void SwgCuiResourceSetup::updateSurveyWindow(CuiWorkspace *workspace)
{
    if (!s_terrainSource)
    {
        SwgCuiResourceHost::unimplemented("SwgCuiResourceSetup::updateSurveyWindow: no terrain source (TerrainObject::getInstance -> ClientProceduralTerrainAppearance); the survey map is not redrawn");
        return;
    }
    ClientProceduralTerrainAppearance *const terrain = s_terrainSource();
    if (!terrain || !Game::getPlayer() || !workspace)                                 // the original reads the workspace +0x28 without a test
        return;
    CuiMediator *const mediator = workspace->findMediatorByType(typeid(SwgCuiSurvey));
    if (!mediator || !mediator->isActive())                                           // +0x1c & 0x800
        return;
    SwgCuiSurvey *const survey = dynamic_cast<SwgCuiSurvey *>(mediator);              // found by its type
    if (survey && survey->hasSurvey())
        survey->updateMap(terrain);
}

void SwgCuiResourceSetup::installHudHooks()
{
    if (s_hudHooksInstalled)
        return;
    s_hudHooksInstalled = true;

    SwgCuiToolbarHost::Services &services = SwgCuiToolbarHost::services();
    services.updateSurveyWindow = &updateSurveyWindow;                                // SwgCuiHudWindowManagerGround::update

    const std::function<bool(const MessageDispatch::MessageBase &)> previousMessage = services.handleHudMessage;
    services.handleHudMessage = [previousMessage](const MessageDispatch::MessageBase &message)
    {
        if (handleSurveyMessage(message))
            return true;
        return previousMessage ? previousMessage(message) : false;
    };

    // the "getSample" route of the base HUD router, asked before the router's own routes
    const std::function<bool(const std::string &, const Unicode::String &, SwgCuiHud *, SwgCuiHudWindowManager *)> previousRoute = services.routeAction;
    services.routeAction = [previousRoute](const std::string &id, const Unicode::String &params, SwgCuiHud *hud, SwgCuiHudWindowManager *windowManager)
    {
        if (routeHudAction(id))
            return true;
        return previousRoute ? previousRoute(id, params, hud, windowManager) : false;
    };

    const std::function<void(const char *, CuiMediator *, const NetworkId &, const NetworkId &)> previousAction = services.windowAction;
    services.windowAction = [previousAction](const char *what, CuiMediator *mediator, const NetworkId &a, const NetworkId &b)
    {
        if (std::string(what ? what : "") == "toggleSurveyWindow")
        {
            if (CuiWorkspace *const workspace = CuiWorkspace::getGameWorkspace())
                toggleSurveyWindow(*workspace);
            return;
        }
        if (previousAction)
            previousAction(what, mediator, a, b);
    };
}

void SwgCuiResourceSetup::resetHudHooksForTests() { s_hudHooksInstalled = false; }

// the "getSample" branch: the length of the id is compared with the static's, then the bytes (repe cmpsb); equal ->, answer true (mov al, 1)
bool SwgCuiResourceSetup::routeHudAction(const std::string &id)
{
    if (id != "getSample")
        return false;
    CuiSurveyManager::doGetSample();
    return true;
}

// the "harvester" case: NetworkId(wideToNarrow(params)) -> CuiResourceManager::setHarvester, "WS_ResourceExtraction" toggled in the workspace and
// in a client that talks to a server, its data page hidden until the synchronized ui arrives
void SwgCuiResourceSetup::openHarvester(const Unicode::String &params)
{
    const NetworkId harvesterId(UIUnicode::wideToNarrow(params));
    CuiResourceManager::setHarvester(harvesterId);
    CuiMediator *const mediator = CuiMediatorFactory::toggleInWorkspace(MediatorNames::ResourceExtraction);
    if (!Game::getSinglePlayer())
    {
        if (SwgCuiResourceExtraction *const page = dynamic_cast<SwgCuiResourceExtraction *>(mediator))
            page->toggleShowData(false);
    }
}

void SwgCuiResourceSetup::installHarvesterAction()
{
    if (s_harvesterActionInstalled)
        return;
    s_harvesterActionInstalled = true;
    static HarvesterAction s_action;
    SwgCuiToolbarHost::addAction("harvester", &s_action);
}
