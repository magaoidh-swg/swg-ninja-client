// ClientGameHosts.cpp -- see ClientGameHosts.h.
#include "ClientGameHosts.h"

#include "ClientCommandQueue.h"
#include "ClientEffectManager.h"
#include "ClientObject.h"
#include "ClientSecureTradeManager.h"
#include "ContainedByProperty.h"
#include "Controller.h"
#include "ControllerPayloads.h"
#include "ControllerWirePayload.h"
#include "CrcStrings.h"
#include "CreatureObject.h"
#include "CuiActionManager.h"
#include "CuiChatBubbleManager.h"
#include "CuiChatSystemHost.h"
#include "CuiConversationManager.h"
#include "CuiDeleteSkillConfirmation.h"
#include "CuiInventoryManager.h"
#include "CuiManagersHost.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "CuiPersistentMessageManager.h"
#include "CuiPreferences.h"
#include "CuiSettings.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "DraftSchematicText.h"
#include "FactoryObject.h"
#include "Game.h"
#include "GameNetwork.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "PlayerObject.h"
#include "ResourceContainerObject.h"
#include "TerrainObject.h"
#include "UnicodeUtils.h"
#include "Vector.h"

#include <memory>
#include <set>

namespace
{
    // ---- the callbacks and actions of the ManagersHost members below ------------------------------------------------------------------------------------------
    // CuiActionManager actions "conversationResponse0" .. "conversationResponse5" (CuiConversationManager::install adds them, remove takes them
    // out); performing one answers the current conversation partner (CuiConversationManager::performAction)
    class ConversationAction : public CuiAction
    {
    public:
        virtual bool performAction(const std::string &id, const Unicode::String &) const { return CuiConversationManager::performAction(id); }
    };
    ConversationAction s_conversationAction;

    // the answer of the "destroy this object?" box (Yes 4 / Ok 1)
    void onConfirmDeleteBoxClosed(const CuiMessageBox &box) { CuiInventoryManager::onConfirmDeleteAnswered(box.completedAffirmative()); }

    // the answer of the "empty the mailbox?" box.  Only the box that is still the current one answers: Yes / Ok empties
    // the mailbox; the box is then forgotten (CuiMessageBox deletes it afterwards)
    CuiMessageBox *s_emptyMailBox = nullptr;
    void onEmptyMailBoxClosed(const CuiMessageBox &box)
    {
        if (&box != s_emptyMailBox)
            return;
        s_emptyMailBox = nullptr;
        CuiPersistentMessageManager::onEmptyMailBoxClosed(box.completedAffirmative());
    }

    const CreatureObject *asCreature(const Object *object)
    {
        const ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
        return clientObject ? clientObject->asCreatureObject() : nullptr;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------
    class ManagersHost : public CuiManagersHost
    {
    public:
        // ---- Game ---------------------------------------------------------------------------------------------------------------------------------------------
        bool hasPlayer() override { return Game::getPlayer() != nullptr; }
        NetworkId getPlayerNetworkId() override
        {
            const Object *const player = Game::getPlayer();
            return player ? player->getNetworkId() : NetworkId::cms_invalid;
        }
        bool playerHasController() override
        {
            Object *const player = Game::getPlayer();
            return player && player->getController() != nullptr;                                                   // Object +0x2C
        }
        bool isPlayer(const Object *object) override { return object && object == Game::getPlayer(); }
        bool hasPlayerCreature() override { return Game::getPlayerCreature() != nullptr; }
        int getPlayerSeatType() override
        {
            const CreatureObject *const creature = Game::getPlayerCreature();
            return creature ? creature->getSeatType() : 0;
        }
        bool playerHasSkill(const SkillObject *skill) override
        {
            const CreatureObject *const creature = Game::getPlayerCreature();
            return creature && creature->hasSkill(skill);
        }
        void getPlayerSkills(std::vector<const SkillObject *> &out) override
        {
            const CreatureObject *const creature = Game::getPlayerCreature();                                     // the skill set (+0x5F8 / +0x604 tree), in order
            if (!creature)
                return;
            for (auto it = creature->getSkills().begin(); it != creature->getSkills().end(); ++it)
                out.push_back(*it);
        }
        bool getPlayerExperience(const std::string &name, int &value) override
        {
            const PlayerObject *const ghost = Game::getPlayerObject();
            if (!ghost)
                return false;
            return ghost->getExperience(name, value);                                                             // the experience map
        }
        int getPlayerJediState() override
        {
            const PlayerObject *const ghost = Game::getPlayerObject();
            return ghost ? ghost->getJediState() : 0;
        }
        bool isPlayerObject(const PlayerObject *ghost) override { return ghost && ghost == Game::getPlayerObject(); }
        bool isOfflineMode() override { return Game::getSinglePlayer(); }
        float getCurrentTimeMs() override { return Game::getElapsedTime(); }                                      // the global the readers name; see CuiManagersHost.h

        // ---- command queue ------------------------------------------------------------------------------------------------------------------------------------
        uint32_t enqueueCommand(uint32_t commandHash, const NetworkId &target, const Unicode::String &params) override
        {
            return ClientCommandQueue::enqueueCommand(commandHash, target, params);
        }
        uint32_t enqueueCommand(const std::string &commandName, const NetworkId &target, const Unicode::String &params) override
        {
            return ClientCommandQueue::enqueueCommand(commandName, target, params);
        }

        // ---- settings -----------------------------------------------------------------------------------------------------------------------------------------
        bool loadBoolSetting(const std::string &section, const std::string &name, bool &value) override
        {
            return CuiSettings::loadBoolean(section, name, value);
        }
        void saveBoolSetting(const std::string &section, const std::string &name, bool value) override
        {
            CuiSettings::saveBoolean(section, name, value);
        }

        // ---- message boxes ------------------------------------------------------------------------------------------------------------------------------------
        void createInfoBox(const Unicode::String &text) override { CuiMessageBox::createInfoBox(UIString(text.begin(), text.end())); }

        // ---- objects ------------------------------------------------------------------------------------------------------------------------------------------
        ClientObject *findClientObject(const NetworkId &id) override
        {
            Object *const object = NetworkIdManager::getObjectById(id);
            return object ? object->asClientObject() : nullptr;
        }
        const Object *getContainedBy(const Object *object) override
        {
            const ContainedByProperty *const property = object ? object->getContainedByProperty() : nullptr;      // ContainerInterface::getContainedByObject
            return property ? property->getContainedBy() : nullptr;
        }
        const Object *getPlayerCreatureObject() override { return Game::getPlayerCreature(); }
        Object *getPlayerCreatureMutable() override { return Game::getPlayerCreature(); }
        bool getTerrainHeight(const Vector &position, float &height) override
        {
            const TerrainObject *const terrain = TerrainObject::getConstInstance();
            return terrain && terrain->getHeight(position, height);
        }
        const Object *getCreatureInventory(const Object *creature) override
        {
            const CreatureObject *const c = asCreature(creature);
            return c ? c->getInventory() : nullptr;
        }
        const Object *getCreatureDatapad(const Object *creature) override
        {
            const CreatureObject *const c = asCreature(creature);
            return c ? c->getDatapad() : nullptr;
        }
        bool isPlayerObjectId(const NetworkId &id) override
        {
            const Object *const player = Game::getPlayer();
            return player && player->getNetworkId() == id;
        }
        void activatePage(const std::string &pageName) override
        {
            CuiMediatorFactory::activateInWorkspace(pageName.c_str(), false, true);
        }

        // ---- further members that replace CuiManagersHost's logging defaults ------------------------------------------------------------------------------------
        void playQualifiedForSkillEffect() override                                                                // called from CuiSkillManager::updateExperience
        {
            static const ConstCharCrcLowerString effect("clienteffect/qualify_for_skill.cef");
            if (Object *const player = Game::getPlayerCreature())
                ClientEffectManager::playClientEffect(effect, player, CrcLowerString::getEmpty());               // hardpoint
        }
        void showDeleteSkillConfirmation(const std::string &skillName) override
        {
            CuiMediator *const mediator = CuiMediatorFactory::activate("DeleteSkillConfirmation", nullptr, true);
            if (CuiDeleteSkillConfirmation *const confirmation = dynamic_cast<CuiDeleteSkillConfirmation *>(mediator))
                confirmation->setSkill(skillName);
        }
        void clearChatBubblesFor(const NetworkId &id) override { CuiChatBubbleManager::clearBubblesFor(id.getValue()); }
        void performAction(const std::string &actionId, const Unicode::String &params) override { CuiActionManager::performAction(actionId, params); }
        void addConversationActions() override
        {
            for (int i = 0; i < 6; ++i)
                CuiActionManager::addAction(CuiConversationManager::cs_actionNames[i], &s_conversationAction, false);
        }
        void removeConversationActions() override { CuiActionManager::removeAction(&s_conversationAction); }
        void showEmptyMailConfirmation(const Unicode::String &text) override                                     // CuiMessageBox::createYesNoBox
        {
            s_emptyMailBox = CuiMessageBox::createYesNoBox(UIString(text.begin(), text.end()), &onEmptyMailBoxClosed);
        }
        void closeEmptyMailConfirmation() override                                                                 // on the box that is still open
        {
            // the close runs the box's callback while the box is still the current one (it is not answered: nothing is emptied) and forgets it there; the
            // new box replaces it right after (stores the new box in unconditionally)
            if (CuiMessageBox *const box = s_emptyMailBox)
                box->closeMessageBox();
            s_emptyMailBox = nullptr;
        }
        void printConsole(const std::string &text) override { CuiChatSystemHost::get().printToChat(Unicode::narrowToWide(text)); }
        void getPlayerGroupMemberNames(std::vector<std::string> &names) override
        {
            const CreatureObject *const player = Game::getPlayerCreature();
            if (!player)
                return;
            std::set<CreatureObject *> members;
            CreatureObject::getGroupMembers(*player, members);                                                    // the player alone without a group
            for (std::set<CreatureObject *>::const_iterator i = members.begin(); i != members.end(); ++i)
            {
                if (!(*i)->isPlayerOrAttackerFlagged())                                                           // a player character
                    continue;
                // the object name member (+0x1a8; not the localized name), narrowed; its first token (Unicode::getFirstToken
                // with " \n\r\t": leading separators are skipped); a name without a token pushes the empty string like the original
                const std::string name = Unicode::wideToNarrow((*i)->getObjectName());
                size_t end = 0;
                std::string first;
                Unicode::getFirstToken(name, 0, end, first, " \n\r\t");
                names.push_back(first);
            }
        }
        const Object *getCreatureBank(const Object *creature) override                                            // the "bank" slot
        {
            const CreatureObject *const c = asCreature(creature);
            return c ? c->getBank() : nullptr;
        }
        bool alterOpenContainer(const NetworkId &id) override                                                      // calls the object's scheduleForAlter (vtable slot 15)
        {
            Object *const object = NetworkIdManager::getObjectById(id);
            if (!object)
                return false;
            object->scheduleForAlter();
            return true;
        }
        bool askConfirmDelete() override { return CuiPreferences::getConfirmObjDelete(); }
        void showConfirmDelete(const Unicode::String &text) override
        {
            CuiMessageBox::createYesNoBox(UIString(text.begin(), text.end()), &onConfirmDeleteBoxClosed);
        }
        bool getSplittableContainer(const NetworkId &id, NetworkId &containerId) override                         // a ResourceContainerObject or a FactoryObject inside something
        {
            Object *const object = NetworkIdManager::getObjectById(id);
            if (!object || (!dynamic_cast<ResourceContainerObject *>(object) && !dynamic_cast<FactoryObject *>(object)))
                return false;
            const ContainedByProperty *const property = object->getContainedByProperty();                       // ContainerInterface::getContainedByObject
            const Object *const container = property ? property->getContainedBy() : nullptr;
            if (!container)
                return false;
            containerId = container->getNetworkId();
            return true;
        }

        // ---- draft schematics ---------------------------------------------------------------------------------------------------------------------------------
        // CuiSkillManager's schematic group test: DraftSchematicInfo::formatDescription(info, header, desc, attribs, minimal = 0,
        // considerResource = 0) into three function statics that are cleared first; the result is not read
        void formatDraftSchematicDescription(const DraftSchematicInfo &info) override
        {
            static Unicode::String header;
            static Unicode::String desc;
            static Unicode::String attribs;
            header.clear();
            desc.clear();
            attribs.clear();
            (void)DraftSchematicText::formatDescription(info, header, desc, attribs, false, nullptr);
        }
    };

    ManagersHost s_managersHost;
    bool s_managersHostInstalled = false;

    // ---------------------------------------------------------------------------------------------------------------------------------------------------------
    class SecureTradeHost : public ClientSecureTradeManager::Host
    {
    public:
        ClientSecureTradeManager::ObjectInfo getObjectInfo(const NetworkId &id) override
        {
            ClientSecureTradeManager::ObjectInfo info;
            Object *const object = NetworkIdManager::getObjectById(id);
            if (!object)
                return info;
            info.exists = true;
            const ClientObject *const clientObject = object->asClientObject();
            if (clientObject)
            {
                info.isCreature = clientObject->asCreatureObject() != nullptr;                                     // slot 0x5C
                info.isShip = clientObject->asShipObject() != nullptr;                                             // slot 0x74
                info.localizedName = clientObject->getLocalizedName();
            }
            return info;
        }

        // Game::getPlayer()->getController()->appendMessage(0x115, 0.0f, new MessageQueueSecureTrade(id, initiator, recipient), 0x23)
        // (NetworkController::conclude sends the wire form of MessageQueueSecureTrade through ControllerWireBridge)
        void appendSecureTradeMessage(ClientSecureTradeManager::TradeMessageId id, const NetworkId &initiator, const NetworkId &recipient) override
        {
            Object *const player = Game::getPlayer();
            Controller *const controller = player ? player->getController() : nullptr;
            if (!controller)
                return;
            std::shared_ptr<SecureTradeData> data(new SecureTradeData);
            data->tradeMessage = static_cast<uint32_t>(id);
            data->initiator = initiator.getValue();
            data->recipient = recipient.getValue();
            controller->appendMessage(0x115, 0.0f, new MessageQueueWirePayload(0x115, data), 0x23);
        }

        void sendNetworkMessage(const GameNetworkMessage &message, bool reliable) override { CuiManagersHost::get().sendNetworkMessage(message, reliable); }

        Unicode::String process(const StringId &id, const Unicode::String &oob, const Unicode::String &actor, const Unicode::String &target) override
        {
            Unicode::String result;
            CuiStringVariablesManager::process(id, oob, actor, target, result);
            return result;
        }

        void sendSystemMessage(const Unicode::String &text) override { CuiSystemMessageManager::sendFakeSystemMessage(text, false); }
    };

    SecureTradeHost s_secureTradeHost;
}

void ClientGameHosts::installManagersHost()
{
    if (s_managersHostInstalled)
        return;
    CuiManagersHost::setHost(&s_managersHost);
    s_managersHostInstalled = true;
}

void ClientGameHosts::removeManagersHost()
{
    if (!s_managersHostInstalled)
        return;
    CuiManagersHost::setHost(nullptr);
    s_managersHostInstalled = false;
}

void ClientGameHosts::installSecureTradeManager()
{
    if (ClientSecureTradeManager::isInstalled())
        return;
    ClientSecureTradeManager::setHost(&s_secureTradeHost);
    ClientSecureTradeManager::install();
}
