// ControllerMessageBindings.cpp -- see ControllerMessageBindings.h.
#include "ControllerMessageBindings.h"

#include "ClientController.h"
#include "ControllerWirePayload.h"
#include "CreatureBuildingExternals.h"
#include "CuiRadialMenuManager.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectAttributeManager.h"
#include "WeaponObject.h"

namespace
{
    typedef void (*ControllerMessageHandler)(ClientController &controller, int message, const MessageQueue::Data *data);

    bool s_installed = false;      // install() ran and remove() did not
    bool s_inChain = false;        // the handler is linked into the hook chain (remove() cannot unlink it while another consumer was chained in front of it)
    ControllerMessageHandler s_previous = 0;

    void handleControllerMessage(ClientController &controller, int message, const MessageQueue::Data *data)
    {
        if (s_installed)
        {
            switch (message)
            {
            case 0x140:
                // `if (data != NULL)` of the original; a payload this build did not unpack as the wire value is dropped
                if (const WeaponRangesData *const ranges = MessageQueueWirePayload::payloadOf<WeaponRangesData>(data))
                    ControllerMessageBindings::applyWeaponRanges(*ranges);
                return;
            case 0x22b:
                // the owner's network id
                if (const Object *const owner = controller.getOwner())
                    CuiRadialMenuManager::setObjectMenuDirty(owner->getNetworkId());
                return;
            case 0x22c:
                // the owner's network id
                if (const Object *const owner = controller.getOwner())
                    ObjectAttributeManager::setObjectAttributesDirty(owner->getNetworkId());
                return;
            default:
                break;
            }
        }
        if (s_previous)
            s_previous(controller, message, data);
    }
}

bool ControllerMessageBindings::applyWeaponRanges(const WeaponRangesData &ranges)
{
    const NetworkId id(ranges.weapon);
    if (!id.isValid())                                          // the id is not NetworkId::cms_invalid
        return false;
    Object *const object = NetworkIdManager::getObjectById(id);
    WeaponObject *const weapon = dynamic_cast<WeaponObject *>(object);
    if (!weapon)
        return false;
    // the five range values of the weapon are the words at data + 0x10 .. + 0x20
    weapon->setRangeTable(ranges.idealRange, ranges.maxRange, ranges.pointBlankAccuracy, ranges.idealAccuracy, ranges.maxRangeAccuracy);
    return true;
}

void ControllerMessageBindings::install()
{
    if (s_installed)
        return;
    s_installed = true;
    CreatureBuildingExternals::Hooks &hooks = CreatureBuildingExternals::hooks();
    if (s_inChain || hooks.clientControllerMessage == &handleControllerMessage)
        return;                                              // still linked from an earlier install: only the cases are active again
    s_previous = hooks.clientControllerMessage;
    hooks.clientControllerMessage = &handleControllerMessage;
    s_inChain = true;
}

void ControllerMessageBindings::resetForTests()
{
    s_installed = false;
    s_inChain = false;
    s_previous = 0;
}

void ControllerMessageBindings::remove()
{
    s_installed = false;                                     // the handler passes every id on from now on
    CreatureBuildingExternals::Hooks &hooks = CreatureBuildingExternals::hooks();
    if (hooks.clientControllerMessage == &handleControllerMessage)
    {
        hooks.clientControllerMessage = s_previous;          // the head of the chain: unlinked
        s_previous = 0;
        s_inChain = false;
    }
}

bool ControllerMessageBindings::isInstalled() { return s_installed; }
