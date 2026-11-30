// CuiManagersHost.cpp -- the logging defaults of CuiManagersHost; see CuiManagersHost.h.
#include "CuiManagersHost.h"
#include "GameNetwork.h"

#include "ClientObject.h"
#include "ContainerInterface.h"
#include "CuiChatHost.h"
#include "CuiChatTypes.h"
#include "CuiSoundManager.h"
#include "CuiSpatialChatManager.h"
#include "FactoryObject.h"
#include "NetworkIdManager.h"
#include "ResourceContainerObject.h"

#include <cstdio>
#include <set>

namespace
{
    CuiManagersHost *s_host = nullptr;
}

void CuiManagersHost::unimplemented(const char *what)
{
    static std::set<std::string> reported;
    if (reported.insert(what ? what : "").second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what ? what : "");
}

void CuiManagersHost::setHost(CuiManagersHost *host) { s_host = host; }

CuiManagersHost::Services::Services()
    : showEmptyMailConfirmation(nullptr), closeEmptyMailConfirmation(nullptr), checkPlayerDatapadForWaypoint(nullptr), getPlayerGroupMemberNames(nullptr), askConfirmDelete(nullptr),
      showConfirmDelete(nullptr), performAction(nullptr), finishWritingEmailsToDisk(nullptr)
{
}

CuiManagersHost::Services &CuiManagersHost::services()
{
    static Services s_services;
    return s_services;
}

CuiManagersHost &CuiManagersHost::get()
{
    static CuiManagersHost defaultHost;
    return s_host ? *s_host : defaultHost;
}

bool CuiManagersHost::hasPlayer() { unimplemented("CuiManagersHost::hasPlayer (Game::getPlayer)"); return false; }
NetworkId CuiManagersHost::getPlayerNetworkId() { return NetworkId::cms_invalid; }
bool CuiManagersHost::playerHasController() { return false; }
bool CuiManagersHost::isPlayer(const Object *) { return false; }
bool CuiManagersHost::hasPlayerCreature() { unimplemented("CuiManagersHost::hasPlayerCreature (Game::getPlayerCreature)"); return false; }
int CuiManagersHost::getPlayerSeatType() { return 0; }
bool CuiManagersHost::playerHasSkill(const SkillObject *) { return false; }
void CuiManagersHost::getPlayerSkills(std::vector<const SkillObject *> &) {}
bool CuiManagersHost::getPlayerExperience(const std::string &, int &) { return false; }
int CuiManagersHost::getPlayerJediState() { return 0; }
bool CuiManagersHost::isPlayerObject(const PlayerObject *) { return false; }
bool CuiManagersHost::isOfflineMode() { return false; }
float CuiManagersHost::getCurrentTimeMs() { return 0.0f; }

uint32_t CuiManagersHost::enqueueCommand(uint32_t, const NetworkId &, const Unicode::String &)
{
    unimplemented("CuiManagersHost::enqueueCommand(hash) (ClientCommandQueue::enqueueCommand)");
    return 0;
}
uint32_t CuiManagersHost::enqueueCommand(const std::string &, const NetworkId &, const Unicode::String &)
{
    unimplemented("CuiManagersHost::enqueueCommand(name) (ClientCommandQueue::enqueueCommand)");
    return 0;
}
void CuiManagersHost::sendNetworkMessage(const GameNetworkMessage &message, bool reliable)
{
    // GameNetwork::send (a warning when there is no connection server connection, as in the original)
    if (GameNetwork::isInstalled())
        GameNetwork::send(message, reliable);
    else
        unimplemented("CuiManagersHost::sendNetworkMessage (GameNetwork::send): GameNetwork is not installed, the message is not sent");
}

bool CuiManagersHost::loadBoolSetting(const std::string &, const std::string &, bool &)
{
    unimplemented("CuiManagersHost::loadBoolSetting (CuiSettings)");
    return false;
}
void CuiManagersHost::saveBoolSetting(const std::string &, const std::string &, bool) { unimplemented("CuiManagersHost::saveBoolSetting (CuiSettings)"); }

void CuiManagersHost::playQualifiedForSkillEffect() { unimplemented("CuiManagersHost::playQualifiedForSkillEffect (ClientEffectManager::playClientEffect)"); }
void CuiManagersHost::showDeleteSkillConfirmation(const std::string &) { unimplemented("CuiManagersHost::showDeleteSkillConfirmation"); }
void CuiManagersHost::surrenderSkillOffline(const SkillObject &) { unimplemented("CuiManagersHost::surrenderSkillOffline"); }
void CuiManagersHost::createInfoBox(const Unicode::String &) { unimplemented("CuiManagersHost::createInfoBox (CuiMessageBox::createInfoBox)"); }
void CuiManagersHost::testCommandIcon(const std::string &) { unimplemented("CuiManagersHost::testCommandIcon (CuiIconManager)"); }
void CuiManagersHost::formatDraftSchematicDescription(const DraftSchematicInfo &) { unimplemented("CuiManagersHost::formatDraftSchematicDescription (DraftSchematicInfo::formatDescription)"); }

void CuiManagersHost::processSpatialChat(const MessageQueueSpatialChat &chat, bool chatBoxOk, bool chatBubbleOk) { CuiSpatialChatManager::processMessage(chat, chatBoxOk, chatBubbleOk); }
void CuiManagersHost::clearChatBubblesFor(const NetworkId &) { unimplemented("CuiManagersHost::clearChatBubblesFor (CuiChatBubbleManager::clearBubblesFor)"); }
void CuiManagersHost::performAction(const std::string &actionId, const Unicode::String &params)
{
    if (services().performAction)
        services().performAction(actionId, params);
    else
        unimplemented("CuiManagersHost::performAction (CuiActionManager::performAction)");
}
void CuiManagersHost::addConversationActions() { unimplemented("CuiManagersHost::addConversationActions (CuiActionManager::addAction)"); }
void CuiManagersHost::removeConversationActions() { unimplemented("CuiManagersHost::removeConversationActions (CuiActionManager::removeAction)"); }

bool CuiManagersHost::isProfanityFiltered() { return CuiChatHost::get().isProfanityFiltered(); }
Unicode::String CuiManagersHost::filterText(const Unicode::String &text) { return CuiChatHost::get().filterText(text); }
void CuiManagersHost::playNewMailSound() { CuiSoundManager::play("incoming_mail"); }   // built by from "incoming_mail" = CuiSounds::incoming_mail
void CuiManagersHost::showEmptyMailConfirmation(const Unicode::String &text)
{
    if (services().showEmptyMailConfirmation)
        services().showEmptyMailConfirmation(text);
    else
        unimplemented("CuiManagersHost::showEmptyMailConfirmation (CuiMessageBox yes/no)");
}
void CuiManagersHost::closeEmptyMailConfirmation()
{
    if (services().closeEmptyMailConfirmation)
        services().closeEmptyMailConfirmation();
    else
        unimplemented("CuiManagersHost::closeEmptyMailConfirmation");
}
void CuiManagersHost::printConsole(const std::string &text) { std::fprintf(stderr, "%s\n", text.c_str()); }
int CuiManagersHost::checkPlayerDatapadForWaypoint(const WaypointDataBase &wd)
{
    if (services().checkPlayerDatapadForWaypoint)
        return services().checkPlayerDatapadForWaypoint(wd);
    unimplemented("CuiManagersHost::checkPlayerDatapadForWaypoint (datapad scan)");
    return 0;
}
void CuiManagersHost::finishWritingEmailsToDisk()
{
    if (services().finishWritingEmailsToDisk)
        services().finishWritingEmailsToDisk();
    else
        unimplemented("CuiManagersHost::finishWritingEmailsToDisk (mail export)");
}
void CuiManagersHost::getPlayerGroupMemberNames(std::vector<std::string> &names)
{
    if (services().getPlayerGroupMemberNames)
        services().getPlayerGroupMemberNames(names);
    else
        unimplemented("CuiManagersHost::getPlayerGroupMemberNames (group member scan)");
}

NetworkId CuiManagersHost::getObjectId(const ClientObject &obj) { return obj.getNetworkId(); }
Unicode::String CuiManagersHost::getObjectName(const ClientObject &obj) { return obj.getLocalizedName(); }
ClientObject *CuiManagersHost::findClientObject(const NetworkId &) { unimplemented("CuiManagersHost::findClientObject (NetworkIdManager::getObjectById)"); return nullptr; }
bool CuiManagersHost::alterOpenContainer(const NetworkId &) { unimplemented("CuiManagersHost::alterOpenContainer"); return false; }
const Object *CuiManagersHost::getContainedBy(const Object *) { unimplemented("CuiManagersHost::getContainedBy (ContainerInterface::getContainedByObject)"); return nullptr; }
const Object *CuiManagersHost::getPlayerCreatureObject() { unimplemented("CuiManagersHost::getPlayerCreatureObject (Game::getPlayerCreature)"); return nullptr; }
Object *CuiManagersHost::getPlayerCreatureMutable() { return const_cast<Object *>(getPlayerCreatureObject()); }
bool CuiManagersHost::getTerrainHeight(const Vector &, float &) { return false; }   // no terrain: the object is dropped at the creature's height
const Object *CuiManagersHost::getCreatureInventory(const Object *) { return nullptr; }
const Object *CuiManagersHost::getCreatureDatapad(const Object *) { return nullptr; }
const Object *CuiManagersHost::getCreatureAppearanceInventory(const Object *) { return nullptr; }
bool CuiManagersHost::askConfirmDelete() { return services().askConfirmDelete ? services().askConfirmDelete() : false; }
void CuiManagersHost::showConfirmDelete(const Unicode::String &text)
{
    if (services().showConfirmDelete)
        services().showConfirmDelete(text);
    else
        unimplemented("CuiManagersHost::showConfirmDelete (CuiMessageBox)");
}
void CuiManagersHost::destroyObjectLocally(const NetworkId &) { unimplemented("CuiManagersHost::destroyObjectLocally (object virtual slot 6)"); }
bool CuiManagersHost::isPlayerObjectId(const NetworkId &) { return false; }
// the lookups of CuiInventoryManager::splitContainer itself, with the reconstructed classes (the production host of the application never overrode this, so the
// radial "split" of a resource container -- command "split" -- ended here and the splitter never opened)
//   NetworkIdManager::getObjectById; __RTDynamicCast to ResourceContainerObject or FactoryObject; ContainerInterface::getContainedByObject
// must answer an object, whose id is the container the split part goes to
bool CuiManagersHost::getSplittableContainer(const NetworkId &id, NetworkId &containerId)
{
    Object *const object = NetworkIdManager::getObjectById(id);
    if (!dynamic_cast<ResourceContainerObject *>(object) && !dynamic_cast<FactoryObject *>(object))
        return false;
    Object *const containedBy = ContainerInterface::getContainedByObject(*object);
    if (!containedBy)
        return false;
    containerId = containedBy->getNetworkId();
    return true;
}
void CuiManagersHost::activatePage(const std::string &) { unimplemented("CuiManagersHost::activatePage (CuiManager)"); }
