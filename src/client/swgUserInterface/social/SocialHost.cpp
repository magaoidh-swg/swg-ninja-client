// SocialHost.cpp -- see SocialHost.h.  The default host calls the neighbouring classes where they exist and reports every other use as UNIMPLEMENTED once.
#include "SocialHost.h"

#include "CachedNetworkId.h"
#include "CreatureObject.h"
#include "CuiMediatorHost.h"
#include "CuiRadialMenuManager.h"
#include "Game.h"
#include "GroupObject.h"
#include "NetworkIdManager.h"
#include "SwgCuiStatusGround.h"
#include "UIMenuContext.h"
#include "UIPage.h"

namespace
{
    SocialHost *s_host = nullptr;

    SocialHost &defaultHost()
    {
        static SocialHost host;
        return host;
    }
}

void SocialHost::unimplemented(const char *what) { CuiMediatorHost::reportUnimplemented(what ? what : ""); }

void SocialHost::setHost(SocialHost *host) { s_host = host; }

SocialHost &SocialHost::get() { return s_host ? *s_host : defaultHost(); }

bool SocialHost::isSpaceInterface()                                                // partial: the scene id test of only
{
    return Game::isSpace();
}

GroupObject *SocialHost::getPlayerGroup()
{
    CreatureObject *const player = Game::getPlayerCreature();
    if (!player)
        return nullptr;
    return dynamic_cast<GroupObject *>(player->getGroup().getObject());                  // the group is +0x7b8
}

NetworkId SocialHost::getPlayerId()
{
    CreatureObject *const player = Game::getPlayerCreature();
    return player ? player->getNetworkId() : NetworkId::cms_invalid;
}

bool SocialHost::hasPlayerCreature() { return Game::getPlayerCreature() != nullptr; }

NetworkId SocialHost::getPlayerLookAtTarget()
{
    CreatureObject *const player = Game::getPlayerCreature();
    if (!player)
        return NetworkId::cms_invalid;
    const CachedNetworkId &target = player->getLookAtTarget();
    return target.getObject() ? target.getNetworkId() : NetworkId::cms_invalid;         // a target that is gone counts as none
}

void SocialHost::setPlayerLookAtTarget(const NetworkId &id)
{
    if (CreatureObject *const player = Game::getPlayerCreature())
        player->setLookAtTarget(CachedNetworkId(id));
}

bool SocialHost::isObjectInWorld(const NetworkId &id)
{
    return id.isValid() && NetworkIdManager::getObjectById(id) != nullptr;
}

bool SocialHost::openObjectMenu(const NetworkId &id, const UIPoint &point, bool usePopup)
{
    Object *const object = NetworkIdManager::getObjectById(id);
    if (!object)
        return false;
    return CuiRadialMenuManager::createMenu(*object, point, usePopup);
}

SwgCuiMfdStatus *SocialHost::createMemberStatus(bool space, UIPage &page)
{
    if (space)
    {
        unimplemented("SocialHost::createMemberStatus: SwgCuiStatusSpace is not reconstructed");
        return nullptr;
    }
    return new SwgCuiStatusGround(page);                                            // a 0xf8 byte object
}

UIWidget *SocialHost::createAttachmentWidget(const AttachmentData &, bool)
{
    unimplemented("SocialHost::createAttachmentWidget (AttachmentData icon: CuiDragInfo / CuiIconManager)");
    return nullptr;
}

void SocialHost::releaseAttachmentWidgets(UIPage &) {}

void SocialHost::createWaypointInDatapad(const WaypointDataBase &)
{
    unimplemented("SocialHost::createWaypointInDatapad");
}

bool SocialHost::makeAttachmentFromObject(Object &, AttachmentData &)
{
    unimplemented("SocialHost::makeAttachmentFromObject (AttachmentData::set(Object): the waypoint of a ClientWaypointObject)");
    return false;
}

SocialHost::LotteryViewer *SocialHost::createLotteryViewer(UIPage &)
{
    unimplemented("SocialHost::createLotteryViewer (SwgCuiInventoryContainer)");
    return nullptr;
}

void SocialHost::sendLotterySelection(const NetworkId &, const std::vector<NetworkId> &)
{
    unimplemented("SocialHost::sendLotterySelection (Controller::appendMessage, message 0x43f GroupLotteryWindowCloseResults)");
}
