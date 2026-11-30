// SwgCuiImageDesignerHost.cpp -- see SwgCuiImageDesignerHost.h.
#include "SwgCuiImageDesignerHost.h"

#include "Appearance.h"
#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "Container.h"
#include "CreatureObject.h"
#include "CuiCharacterHairManager.h"
#include "CuiCombatManager.h"
#include "CuiMessageBox.h"
#include "CuiSystemMessageManager.h"
#include "ImageDesignerMessages.h"
#include "ObjControllerMessages.h"
#include "SkeletalAppearance2.h"
#include "SkillManager.h"
#include "SlottedContainer.h"
#include "SwgCuiAvatarCreationHelper.h"
#include "SwgCuiProviderHost.h"

#include <cstdio>
#include <ctime>
#include <set>
#include <vector>

namespace
{
    SwgCuiImageDesignerHost *s_host = nullptr;
    SwgCuiImageDesignerHost::SendSink s_sendSink;
}

void SwgCuiImageDesignerHost::unimplemented(const char *what)
{
    static std::set<std::string> *const logged = new std::set<std::string>;
    const std::string text(what ? what : "");
    if (logged->insert(text).second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", text.c_str());
}

void SwgCuiImageDesignerHost::setHost(SwgCuiImageDesignerHost *host) { s_host = host; }

SwgCuiImageDesignerHost &SwgCuiImageDesignerHost::get()
{
    static SwgCuiImageDesignerHost defaultHost;
    return s_host ? *s_host : defaultHost;
}

void SwgCuiImageDesignerHost::setSendSink(SendSink const &sink) { s_sendSink = sink; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// Game::getPlayer (the player object of the scene; the provider host binds the scene)
Object *SwgCuiImageDesignerHost::getPlayer()
{
    return SwgCuiProviderHost::get().getClientPlayer();
}

// Game::getPlayerCreature: the player object when it is a creature
CreatureObject *SwgCuiImageDesignerHost::getPlayerCreature()
{
    ClientObject *const player = SwgCuiProviderHost::get().getClientPlayer();
    return player ? player->asCreatureObject() : nullptr;
}

bool SwgCuiImageDesignerHost::getSinglePlayer()
{
    return ClientObjectExternals::hooks().getSinglePlayer ? ClientObjectExternals::hooks().getSinglePlayer() : false;
}

int SwgCuiImageDesignerHost::getRealSystemTime()
{
    return static_cast<int>(std::time(nullptr));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// SwgCuiAvatarCreationHelper and CuiCharacterHairManager are part of the build now; the helper reaches the creature factory through the SwgCuiCreationHost
// services the executable binds (CreationFlowBindings) and logs its own UNIMPLEMENTED for a missing one.
CreatureObject *SwgCuiImageDesignerHost::duplicateCreatureWithClothesAndCustomization(CreatureObject &source)
{
    return static_cast<CreatureObject *>(static_cast<Object *>(
        SwgCuiAvatarCreationHelper::duplicateCreatureWithClothesAndCustomization(static_cast<const Object *>(&source))));
}

void SwgCuiImageDesignerHost::replaceHair(CreatureObject &doll, TangibleObject *newHair, bool deleteOldHair)
{
    CuiCharacterHairManager::replaceHair(doll, newHair, deleteOldHair);
}

// The recipient's two dolls and the designer's paper doll: delete every object of the slotted container, then the doll.  The original deletes while it iterates the container; the objects
// are collected first here (deleting a contained object changes the container).
void SwgCuiImageDesignerHost::destroyDoll(CreatureObject *doll)
{
    if (!doll)
        return;
    SlottedContainer *const container = static_cast<SlottedContainer *>(doll->getSlottedContainerProperty());
    if (container)
    {
        std::vector<ClientObject *> items;
        for (ContainerIterator i = container->begin(); i != container->end(); ++i)
        {
            CachedNetworkId const &id = *i;
            if (ClientObject *const item = dynamic_cast<ClientObject *>(id.getObject()))   // RTTI Object -> ClientObject
                items.push_back(item);
        }
        for (size_t n = 0; n < items.size(); ++n)
            delete items[n];
    }
    delete doll;
}

// the library links the skeletal appearance now: Appearance::asSkeletalAppearance2 (vtable +0x78) and SkeletalAppearance2::setDetailLevel(0)
void SwgCuiImageDesignerHost::setDollMaximumDetail(CreatureObject &doll)
{
    Appearance *const appearance = doll.getAppearance();
    if (SkeletalAppearance2 *const skeletal = appearance ? static_cast<SkeletalAppearance2 *>(appearance->asSkeletalAppearance2()) : nullptr)
        skeletal->setDetailLevel(0);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// CuiCombatManager::getIntendedTargetAndCombat(creature, &target): the creature's primary defender is valid or the creature has the combat state; the target
// out parameter is not read by either window
bool SwgCuiImageDesignerHost::isInCombat(CreatureObject &creature)
{
    NetworkId intendedTarget;
    return CuiCombatManager::getIntendedTargetAndCombat(static_cast<const Object *>(&creature), intendedTarget);
}

void SwgCuiImageDesignerHost::showInfoBox(const Unicode::String &text)
{
    CuiMessageBox::createInfoBox(text);
}

void SwgCuiImageDesignerHost::sendSystemMessage(const Unicode::String &text, bool chatBoxOnly)
{
    CuiSystemMessageManager::sendFakeSystemMessage(text, chatBoxOnly);
}

// cash +0x250, bank +0x26c of the player object
bool SwgCuiImageDesignerHost::getPlayerMoney(int &cash, int &bank)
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

bool SwgCuiImageDesignerHost::hasNoviceImageDesignerSkill(CreatureObject &player)
{
    const SkillObject *const skill = SkillManager::getInstance().getSkill("social_imagedesigner_novice");
    return !skill || player.hasSkill(skill);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiImageDesignerHost::sendImageDesignMessage(Object &sender, int messageId, ImageDesignChangeFields const &fields)
{
    if (!s_sendSink)
    {
        unimplemented("SwgCuiImageDesignerHost::sendImageDesignMessage (Controller::appendMessage -> GameNetwork::send: no send sink installed)");
        return;
    }
    const ObjControllerMessage message(0x23u, sender.getNetworkId().getValue(), ImageDesignerMessages::makeWireData(fields, messageId));
    s_sendSink(message);
}
