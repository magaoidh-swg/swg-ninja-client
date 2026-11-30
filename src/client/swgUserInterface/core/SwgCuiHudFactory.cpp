// SwgCuiHudFactory.cpp -- see SwgCuiHudFactory.h.
#include "SwgCuiHudFactory.h"

#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "Fatal.h"
#include "NetworkId.h"
#include "SwgCuiCoreHost.h"
#include "SwgCuiHud.h"
#include "SwgCuiHudGround.h"
#include "SwgCuiLoginHost.h"
#include "UIBaseObject.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UIRenderState.h"

namespace
{
    const char *const kHudGround = "HudGround";
    const char *const kHudSpace = "HudSpace";
    const char *const kPageSpace = "HudSpace";                  // the page; builds it
    const char *const kTemplateSpace = "templateHudSpace";
    const char *const kImeIndicator = "WS_IMEIndicator";
    const char *const kImeIndicatorSpace = "WS_IMEIndicatorSpace";

    // "/" + name: the UI root relative path the page helpers look the pages up with (UIManager::GetObjectFromPath, type 0x19)
    UIPage *findRootPage(const std::string &name)
    {
        const std::string path = "/" + name;
        return dynamic_cast<UIPage *>(UIManager::gUIManager().GetObjectFromPath(path.c_str(), TUIPage));
    }
}

const char *SwgCuiHudFactory::getHudName(int sceneKind)
{
    if (sceneKind == SK_ground)
        return kHudGround;
    if (sceneKind == SK_space)
        return kHudSpace;
    return nullptr;
}

const char *SwgCuiHudFactory::getPageName(int sceneKind)
{
    if (sceneKind == SK_ground)
        return SwgCuiHudGround::getPageName();                              // "GroundHUD"
    if (sceneKind == SK_space)
        return kPageSpace;
    return nullptr;
}

const char *SwgCuiHudFactory::getTemplatePageName(int sceneKind)
{
    if (sceneKind == SK_ground)
        return SwgCuiHudGround::getTemplateName();                          // "templateGroundHUD"
    if (sceneKind == SK_space)
        return kTemplateSpace;
    return nullptr;
}

void SwgCuiHudFactory::install()
{
    renamePageToTemplate(getPageName(SK_ground), getTemplatePageName(SK_ground));
    renamePageToTemplate(getPageName(SK_space), getTemplatePageName(SK_space));
}

void SwgCuiHudFactory::setHudActive(bool active)
{
    const char *const name = getHudName(SwgCuiCoreHost::isSpaceInterface() ? SK_space : SK_ground);
    if (!name)
        return;
    if (active)
        CuiMediatorFactory::activate(name, nullptr, false);
    else
        CuiMediatorFactory::deactivate(name, false);
}

void SwgCuiHudFactory::deactivateHud() { setHudActive(false); }

CuiMediator *SwgCuiHudFactory::getHud()
{
    const char *const name = getHudName(SwgCuiCoreHost::isSpaceInterface() ? SK_space : SK_ground);
    return name ? CuiMediatorFactory::get(name, false) : nullptr;
}

std::string SwgCuiHudFactory::getSettingsPath()
{
    std::string account;
    std::string cluster;
    int64_t networkId = 0;
    const SwgCuiLoginHost::Services &login = SwgCuiLoginHost::services();
    if (login.getPlayerLoginInfo)
        login.getPlayerLoginInfo(account, cluster, networkId);              // its result is not used
    else
        SwgCuiLoginHost::reportUnimplemented("SwgCuiHudFactory::getSettingsPath: Game::getPlayerPath (SwgCuiLoginHost::getPlayerLoginInfo not installed)");
    return account + "/" + cluster + "/" + NetworkId(networkId).getValueString();        // concatenations, NetworkId::getValueString
}

bool SwgCuiHudFactory::needsNewHud()
{
    SwgCuiHud *const hud = dynamic_cast<SwgCuiHud *>(getHud());
    if (!hud)
        return true;
    return getSettingsPath() != hud->getSettingsPath();
}

void SwgCuiHudFactory::renamePageToTemplate(const std::string &pageName, const std::string &templateName)
{
    UIPage *const page = findRootPage(pageName);
    findRootPage(templateName);                                             // the original looks the template up as well and drops the result
    if (!page)
        return;
    // dynamic_cast<UIPage *>(page->GetParent) (with the type descriptors): only a page that sits in a page is renamed
    if (dynamic_cast<UIPage *>(page->GetParent()))
        page->SetName(templateName);
}

void SwgCuiHudFactory::createPageFromTemplate(const std::string &pageName, const std::string &templateName)
{
    UIPage *const oldPage = findRootPage(pageName);
    UIPage *const templatePage = findRootPage(templateName);
    if (!templatePage)
        return;
    UIPage *const root = UIManager::gUIManager().GetRootPage();
    if (!root)
        return;
    root->Pack();                                                           // vtable +0xec
    templatePage->ForcePackChildren();
    if (oldPage)
        root->RemoveChild(oldPage);                                         // vtable +0x44
    UIBaseObject *const copy = templatePage->DuplicateObject();             // vtable +0x6c
    copy->SetName(pageName);
    root->InsertChildBefore(copy, templatePage);                            // vtable +0xe4
    copy->Link();                                                           // vtable +0x68
}

void SwgCuiHudFactory::createHud()
{
    const bool space = SwgCuiCoreHost::isSpaceInterface();                  // the scene kind: 0 ground, 1 space
    const int sceneKind = space ? SK_space : SK_ground;
    const bool newHud = needsNewHud();
    SwgCuiCoreHost::Services &services = SwgCuiCoreHost::services();

    // the settings of the scene kind: "" for the ground, "space_" for the space interface
    if (services.setCuiSettingsPrefix)
        services.setCuiSettingsPrefix(space ? "space_" : "");
    else
        SwgCuiCoreHost::reportUnimplemented("SwgCuiHudFactory::createHud: CuiSettings prefix (hook not installed)");
    SwgCuiCoreHost::call(services.loadCuiSettings, "SwgCuiHudFactory::createHud: CuiSettings load (hook not installed)");
    SwgCuiCoreHost::call(services.loadCuiPreferences, "SwgCuiHudFactory::createHud: CuiPreferences load (hook not installed)");

    if (newHud)
    {
        const char *const name = getHudName(sceneKind);
        if (CuiMediatorFactory::get(name, false))
        {
            if (!CuiMediatorFactory::attemptRelease(name))
                Warning(space ? "SwgCuiHudFactory unable to release HudSpace" : "SwgCuiHudFactory unable to release HudGround");
            else
                CuiMediator::garbageCollect(true);
        }
        createPageFromTemplate(getPageName(sceneKind), getTemplatePageName(sceneKind));
    }

    SwgCuiCoreHost::call(services.resetGroundInputScheme, "SwgCuiHudFactory::createHud: GroundScene input scheme (hook not installed)");

    if (const char *const name = getHudName(sceneKind))
        CuiMediatorFactory::activate(name, nullptr, true);
    if (services.updateHudCursor)
        services.updateHudCursor(space);
    else
        SwgCuiCoreHost::reportUnimplemented("SwgCuiHudFactory::createHud: UIManager cursor set (hook not installed)");
    UIRenderState::SetBrightTextShadows(!space);                            // 1 - (scene kind == space)
    if (services.setImeIndicator)
        services.setImeIndicator(space ? kImeIndicatorSpace : kImeIndicator, true);
    else
        SwgCuiCoreHost::reportUnimplemented("SwgCuiHudFactory::createHud: IME indicator (hook not installed)");
}
