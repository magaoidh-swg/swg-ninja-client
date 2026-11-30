// SwgCuiDroidCommandSetup.cpp -- see SwgCuiDroidCommandSetup.h.
#include "SwgCuiDroidCommandSetup.h"

#include "ClientObject.h"
#include "CuiMediatorFactory.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "SwgCuiDroidCommand.h"
#include "SwgCuiToolbarHost.h"

#include <functional>
#include <string>

const char *const SwgCuiDroidCommandSetup::MediatorNames::DroidCommand = "WS_DroidCommand";

namespace
{
    bool s_hudHooksInstalled = false;
}

void SwgCuiDroidCommandSetup::installMediators()
{
    if (!CuiMediatorFactory::findConstructor(MediatorNames::DroidCommand))
        CuiMediatorFactory::addConstructor(MediatorNames::DroidCommand,
                                           new CuiMediatorFactory::Constructor<SwgCuiDroidCommand>(SwgCuiDroidCommand::PagePath, true));
    installHudHooks();
}

void SwgCuiDroidCommandSetup::installHudHooks()
{
    if (s_hudHooksInstalled)
        return;
    s_hudHooksInstalled = true;

    SwgCuiToolbarHost::Services &services = SwgCuiToolbarHost::services();
    const std::function<void(const char *, CuiMediator *, const NetworkId &, const NetworkId &)> previousAction = services.windowAction;
    services.windowAction = [previousAction](const char *what, CuiMediator *mediator, const NetworkId &a, const NetworkId &b)
    {
        if (std::string(what ? what : "") == "droidCommand")
        {
            // the object of the id (NetworkIdManager::getObjectById) as a ClientObject (vtable +0x44) is handed to the window
            Object *const object = NetworkIdManager::getObjectById(a);
            ClientObject *const droid = object ? object->asClientObject() : nullptr;
            if (SwgCuiDroidCommand *const window = dynamic_cast<SwgCuiDroidCommand *>(mediator))
            {
                if (droid)
                    window->setDroidControlDevice(droid);
            }
            return;
        }
        if (previousAction)
            previousAction(what, mediator, a, b);
    };
}

void SwgCuiDroidCommandSetup::resetHudHooksForTests() { s_hudHooksInstalled = false; }
