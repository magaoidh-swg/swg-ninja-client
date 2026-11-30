// SocialSetup.cpp -- see SocialSetup.h.
#include "SocialSetup.h"

#include "ClientObject.h"
#include "CuiMediatorFactory.h"
#include "CuiWorkspace.h"
#include "NetworkIdManager.h"
#include "SwgCuiGroupLootLottery.h"
#include "SwgCuiPersistentMessageBrowser.h"
#include "SwgCuiPersistentMessageComposer.h"
#include "SwgCuiToolbarHost.h"
#include "UIPage.h"

#include <cstring>
#include <functional>

const char *const SocialSetup::MediatorNames::PersistentMessageBrowser = "WS_PersistentMessageBrowser";
const char *const SocialSetup::MediatorNames::PersistentMessageComposer = "WS_PersistentMessageComposer";

namespace
{
    bool s_hudHooksInstalled = false;

    ClientObject *clientObjectOf(const NetworkId &id)
    {
        Object *const object = NetworkIdManager::getObjectById(id);
        return object ? object->asClientObject() : nullptr;                // vtable +0x44
    }

    template <typename T> void add(const char *name, const char *path, bool duplicateOnly)
    {
        if (CuiMediatorFactory::findConstructor(name))
            return;
        CuiMediatorFactory::addConstructor(name, new CuiMediatorFactory::Constructor<T>(path, duplicateOnly));
    }
}

void SocialSetup::installMediators()
{
    add<SwgCuiPersistentMessageBrowser>(MediatorNames::PersistentMessageBrowser, "/pda.pmBrowser", true);
    add<SwgCuiPersistentMessageComposer>(MediatorNames::PersistentMessageComposer, "/pda.pmComposer", true);
    installHudHooks();
}

void SocialSetup::installHudHooks()
{
    if (s_hudHooksInstalled)
        return;
    s_hudHooksInstalled = true;

    SwgCuiToolbarHost::Services &services = SwgCuiToolbarHost::services();
    const std::function<CuiMediator *(const char *, const NetworkId &, const NetworkId &)> previousCreate = services.createWindow;
    services.createWindow = [previousCreate](const char *kind, const NetworkId &a, const NetworkId &b) -> CuiMediator *
    {
        if (kind && std::strcmp(kind, "GroupLootLottery") == 0)
        {
            // SwgCuiGroupLootLottery::create(the workspace's page, the loot container as a ClientObject); the window manager adds it to its workspace
            ClientObject *const container = clientObjectOf(a);
            CuiWorkspace *const workspace = CuiWorkspace::getGameWorkspace();
            if (!container || !workspace)
                return nullptr;
            return SwgCuiGroupLootLottery::create(workspace->getPage(), container);
        }
        return previousCreate ? previousCreate(kind, a, b) : nullptr;
    };
    const std::function<void(const char *, CuiMediator *, const NetworkId &, const NetworkId &)> previousAction = services.windowAction;
    services.windowAction = [previousAction](const char *what, CuiMediator *mediator, const NetworkId &a, const NetworkId &b)
    {
        if (what && std::strcmp(what, "closeGroupLootLottery") == 0)
        {
            // the container exists -> SwgCuiGroupLootLottery::closeFor (the selection is sent with the scheme 1 and the window closes)
            if (const ClientObject *const container = clientObjectOf(a))
                SwgCuiGroupLootLottery::closeFor(container);
            return;
        }
        if (previousAction)
            previousAction(what, mediator, a, b);
    };
}

void SocialSetup::resetHudHooksForTests() { s_hudHooksInstalled = false; }
