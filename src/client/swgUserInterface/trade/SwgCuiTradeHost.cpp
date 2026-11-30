// SwgCuiTradeHost.cpp -- see SwgCuiTradeHost.h.
#include "SwgCuiTradeHost.h"

#include "CachedNetworkId.h"
#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "ClientSecureTradeManager.h"
#include "CuiManagersHost.h"
#include "CuiMessageBox.h"
#include "CuiSystemMessageManager.h"
#include "FactoryObject.h"
#include "NetworkIdManager.h"
#include "ResourceContainerObject.h"
#include "SwgCuiProviderHost.h"
#include "Vector.h"
#include "X87Precision.h"

#include <cmath>
#include <cstdio>
#include <set>

namespace
{
    SwgCuiTradeHost *s_host = nullptr;
}

void SwgCuiTradeHost::unimplemented(const char *what)
{
    static std::set<std::string> *const logged = new std::set<std::string>;
    const std::string text(what ? what : "");
    if (logged->insert(text).second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", text.c_str());
}

void SwgCuiTradeHost::setHost(SwgCuiTradeHost *host) { s_host = host; }

SwgCuiTradeHost &SwgCuiTradeHost::get()
{
    static SwgCuiTradeHost defaultHost;
    return s_host ? *s_host : defaultHost;
}

// the cash and bank balances of the player object (ClientObject's AutoDelta balances)
bool SwgCuiTradeHost::getPlayerMoney(int &cash, int &bank)
{
    const ClientObject *const player = SwgCuiProviderHost::get().getClientPlayer();
    if (player)
    {
        cash = player->getCashBalance();
        bank = player->getBankBalance();
        return true;
    }
    cash = 0;
    bank = 0;
    return false;
}

bool SwgCuiTradeHost::getPlayerName(Unicode::String &name)
{
    const ClientObject *const player = SwgCuiProviderHost::get().getClientPlayer();
    if (!player)
        return false;
    name = player->getLocalizedName();
    return true;
}

SwgCuiTradeHost::OtherFacts SwgCuiTradeHost::getOtherFacts()
{
    OtherFacts facts;
    const ClientObject *const other = dynamic_cast<const ClientObject *>(ClientSecureTradeManager::getOther().getObject());
    if (!other)
        return facts;
    facts.exists = true;
    facts.name = other->getLocalizedName();
    const ClientObject *const player = SwgCuiProviderHost::get().getClientPlayer();   // Game::getPlayer
    if (player)
    {
        facts.playerExists = true;
        const Vector otherPosition = other->findPosition_w();
        const Vector playerPosition = player->findPosition_w();
        // the differences, squares and sum are x87 register values (every operation rounded to the precision control: 24 bits in
        // the retail client), summed as (dz*dz + dy*dy) + dx*dx; the square root rounds to the precision control and the root is stored as a float
        const X87::Rounder q;
        const double dx = q(static_cast<double>(otherPosition.x) - static_cast<double>(playerPosition.x));
        const double dy = q(static_cast<double>(otherPosition.y) - static_cast<double>(playerPosition.y));
        const double dz = q(static_cast<double>(otherPosition.z) - static_cast<double>(playerPosition.z));
        const double sum = q(q(q(dz * dz) + q(dy * dy)) + q(dx * dx));
        facts.distance = static_cast<float>(q.pc24() ? X87::sqrt24(sum) : std::sqrt(sum));
        facts.appearanceRadius = other->getAppearanceSphereRadius();
    }
    return facts;
}

bool SwgCuiTradeHost::getRangeForMenuType(int, float &)
{
    // the check is NOT skipped: as in the original when the lookup fails, the range stays 0 and the first 2.4 s check closes the window whenever the partner
    // stands farther away than its appearance radius
    unimplemented("SwgCuiTradeHost::getRangeForMenuType (RadialMenuManager::getRangeForMenuType): no range, the trade range is 0 (the window closes at the first "
                  "2.4 s range check unless the partner is within its appearance radius)");
    return false;
}

void SwgCuiTradeHost::showInfoBox(const Unicode::String &text)
{
    CuiMessageBox::createInfoBox(text);
}

void SwgCuiTradeHost::sendSystemMessage(const Unicode::String &text)
{
    CuiSystemMessageManager::sendFakeSystemMessage(text, false);
}

void SwgCuiTradeHost::performAction(const std::string &action, const Unicode::String &params)
{
    CuiManagersHost::get().performAction(action, params);   // CuiActionManager::performAction
}

SwgCuiTradeContainerView *SwgCuiTradeHost::createContainerView(UIPage &)
{
    unimplemented("SwgCuiTradeHost::createContainerView (SwgCuiInventoryContainer): the trade panel has no object grid");
    return nullptr;
}

SwgCuiTradeInfoView *SwgCuiTradeHost::createInfoView(UIPage &)
{
    unimplemented("SwgCuiTradeHost::createInfoView (SwgCuiInventoryInfo): the trade panel has no object info");
    return nullptr;
}

SwgCuiTradeHost::SplitSource SwgCuiTradeHost::findSplitSource(const NetworkId &id)
{
    SplitSource source;
    Object *const object = NetworkIdManager::getObjectById(id);
    ResourceContainerObject *const resourceContainer = dynamic_cast<ResourceContainerObject *>(object);
    FactoryObject *const factory = dynamic_cast<FactoryObject *>(object);
    source.object = object;
    if (resourceContainer)
    {
        source.kind = SplitSource::K_resourceContainer;
        source.quantity = resourceContainer->getQuantity();
        source.resourceType = resourceContainer->getResourceType();
    }
    else if (factory)
    {
        source.kind = SplitSource::K_factoryCrate;
        source.quantity = factory->getCount();
        const ClientObject *const contained = factory->getContainedObject();
        source.hasContained = contained != nullptr;
        if (contained)
            source.containedName = contained->getLocalizedName();
        source.name = factory->getLocalizedName();
    }
    return source;
}

Unicode::String SwgCuiTradeHost::getResourceTypeLabel(const NetworkId &)
{
    unimplemented("SwgCuiTradeHost::getResourceTypeLabel (ResourceTypeManager::createTypeDisplayLabel): the splitter shows no resource name");
    return Unicode::String();
}

void SwgCuiTradeHost::enqueueSplitCommand(unsigned int commandHash, const NetworkId &target, const Unicode::String &params)
{
    ClientCommandQueue::enqueueCommand(commandHash, target, params);
}
