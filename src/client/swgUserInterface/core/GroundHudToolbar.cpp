// GroundHudToolbar.cpp -- the SwgCuiToolbarHost binding of GroundHudBindings: the services of the toolbar, the button bar, the buff window and the HUD window managers.
#include "GroundHudBindings.h"
#include "GroundHudInternal.h"

#include "ClientObject.h"
#include "ClientSecureTradeManager.h"
#include "ConfigFile.h"
#include "Controller.h"
#include "ControllerPayloads.h"
#include "ControllerWirePayload.h"
#include "CreatureObject.h"
#include "CuiActionManager.h"
#include "CuiCombatManager.h"
#include "CuiDragInfo.h"
#include "CuiInventoryManager.h"
#include "CuiKeymap.h"
#include "CuiMediator.h"
#include "CuiMessageQueueManager.h"
#include "CuiIoWin.h"
#include "CuiPersistentMessageManager.h"
#include "SwgCuiHudServices.h"
#include "CuiPreferences.h"
#include "CuiRadialMenuManager.h"
#include "CuiSettings.h"
#include "CuiSystemMessageManager.h"
#include "CuiWorkspace.h"
#include "Game.h"
#include "Graphics.h"
#include "GroundScene.h"
#include "InputScheme.h"
#include "Message.h"
#include "NetworkIdManager.h"
#include "PlayerObject.h"
#include "SwgCuiAllTargets.h"
#include "SwgCuiAvatarLocation2.h"
#include "SwgCuiHudFactory.h"
#include "CuiMediatorFactory.h"
#include "SwgCuiButtonBar.h"
#include "SwgCuiCharacterSheet.h"
#include "SwgCuiCombatQueue.h"
#include "SwgCuiCommunity.h"
#include "SwgCuiCommunitySetup.h"
#include "SwgCuiContainerInterface.h"
#include "SwgCuiGroundRadar.h"
#include "SwgCuiGroup.h"
#include "SwgCuiHudWindowManager.h"
#include "SwgCuiIncap.h"
#include "SwgCuiInventory.h"
#include "SwgCuiMfdStatus.h"
#include "SwgCuiPersistentMessageComposer.h"
#include "SwgCuiStatusGround.h"
#include "SwgCuiStatMigration.h"
#include "SwgCuiCharacterMessages.h"
#include "NetworkId.h"
#include "UIWidget.h"
#include <typeinfo>
#include "SwgCuiSystemMessage.h"
#include "SwgCuiTargets.h"
#ifdef SWG_GROUND_HUD_CHAT_WINDOW
#include "SwgCuiChatMessages.h"
#include "SwgCuiChatWindowMediator.h"
#endif
#include "SwgCuiToolbarHost.h"
#include "SpaceLaunchBindings.h"
#include "Transceiver.h"
#include "UIPage.h"
#include "UnicodeUtils.h"
#include "VolumeContainer.h"

#include <cstdio>
#include <cstring>
#include <typeinfo>

namespace
{
    typedef CuiInventoryManager CIM;

    int s_inventoryOverloadMargin = 2;      // [ClientGame] disableMovementInventoryOverload
    bool s_debugPrint = false;              // [ClientGame] debugPrint

    Object *objectOf(const NetworkId &id)
    {
        return id != NetworkId::cms_invalid ? NetworkIdManager::getObjectById(id) : nullptr;
    }

    InputMap *groundInputMap()
    {
        return Game::getGameInputMap();     // the one accessor instead of an inlined copy of its body
    }

#ifdef SWG_GROUND_HUD_CHAT_WINDOW
    // the root chat window's receiver of CuiMessageQueueManager's CommandParserRequest -- the one receiver of the request in the original (which never
    // connects the strategy's onCommand): the line goes to the window's console helper when its scene type is the current one; the
    // receiver does not touch `second`
    class CommandRequestSink
    {
    public:
        explicit CommandRequestSink(SwgCuiChatWindowMediator &window) : m_window(window)
        {
            m_callback.connect<CuiMessageQueueManager::Messages::CommandParserRequest::Payload, CommandRequestSink, CuiMessageQueueManager::Messages::CommandParserRequest>(
                *this, &CommandRequestSink::onRequest, static_cast<CuiMessageQueueManager::Messages::CommandParserRequest *>(nullptr));
        }
        void onRequest(CuiMessageQueueManager::Messages::CommandParserRequest::Payload payload)
        {
            m_window.onCommandParserRequest(payload.first);
        }
    private:
        SwgCuiChatWindowMediator &m_window;
        MessageDispatch::Callback m_callback;
    };

    // two of the message callbacks of the chat window constructor, both global (listen for any) connections of the window's +0xc8 Callback:
    //   OwnedTransceiver<pair<Unicode::String, int> const &, ..., CuiCombatManager::Messages::CombatSpam> -> onCombatSpamReceived
    //   OwnedTransceiver<CuiSystemMessageManagerData const &, ..., CuiSystemMessageManager::Messages::Received> -> onSystemMessageReceived,
    //             which reads the flags byte (+0) and the translated text (+0x1c) of the data
    class ChatMessageSink
    {
    public:
        explicit ChatMessageSink(SwgCuiChatWindow &core) : m_core(core)
        {
            m_callback.connect<const CuiCombatManager::Messages::CombatSpam::Payload &, ChatMessageSink, CuiCombatManager::Messages::CombatSpam>(
                *this, &ChatMessageSink::onCombatSpam, static_cast<CuiCombatManager::Messages::CombatSpam *>(nullptr));
            m_callback.connect<const CuiSystemMessageManager::Messages::Received::Payload &, ChatMessageSink, CuiSystemMessageManager::Messages::Received>(
                *this, &ChatMessageSink::onSystemMessage, static_cast<CuiSystemMessageManager::Messages::Received *>(nullptr));
        }
        void onCombatSpam(const CuiCombatManager::Messages::CombatSpam::Payload &payload) { m_core.onCombatSpamReceived(payload); }
        void onSystemMessage(const CuiSystemMessageManager::Messages::Received::Payload &data)
        {
            SwgCuiChatWindow::SystemMessage message;
            message.flags = static_cast<uint8_t>(data.flags & 0xff);
            message.text = data.translated;
            m_core.onSystemMessageReceived(message);
        }
    private:
        SwgCuiChatWindow &m_core;
        MessageDispatch::Callback m_callback;
    };
#endif

    // SwgCuiHudWindowManager connects nine transceiver callbacks.  The six whose senders are reconstructed (CuiInventoryManager's ItemOpenRequest,
    // ItemOpenRequestNewWindow and ItemCloseAllInstances -- the sink turns the object pointer into the id the window manager queues --, the trade manager's
    // BeginTrade / Requested and CuiPersistentMessageManager's StartComposing) are connected here.
    class ContainerSink
    {
    public:
        explicit ContainerSink(SwgCuiHudWindowManager &manager) : m_manager(manager) {}
        void onOpen(const CIM::Messages::ItemOpenRequest::Payload &payload)
        {
            if (payload.first)
                m_manager.queueOpenContainer(payload.first->getNetworkId(), payload.second, false);
        }
        void onOpenNewWindow(const CIM::Messages::ItemOpenRequestNewWindow::Payload &payload)
        {
            if (payload.first)
                m_manager.queueOpenContainer(payload.first->getNetworkId(), payload.second, true);
        }
        void onCloseAll(const CIM::Messages::ItemCloseAllInstances::Payload &payload)
        {
            if (payload.first)
                m_manager.queueCloseContainer(payload.first->getNetworkId(), payload.second);
        }
        // the first two transceiver callbacks of the window manager's constructor -- ClientSecureTradeManager::Messages::BeginTrade -> setTradePending (the payload is ignored) and
        // ClientSecureTradeManager::Messages::Requested -> setInspectPending(id); the window manager's update works them off
        void onBeginTrade(const ClientSecureTradeManager::Messages::BeginTrade::Payload &)
        {
            m_manager.setTradePending();
        }
        void onTradeRequested(const ClientSecureTradeManager::Messages::Requested::Payload &id)
        {
            m_manager.setInspectPending(id);
        }
        // the ninth transceiver callback -- CuiPersistentMessageManager::Messages::StartComposing (emitted by startComposingNewMessage: the mail window's
        // New / Reply / Forward and the bounced mail of a failed send).  It stores the recipients (the sender name member), the subject (+0x38), the body (+0x2c) and the
        // out-of-band (+0x44) as the composer's defaults and performs the action "persistentMessageComposer", which opens a new composer window that reads them.
        // Without this connection the emitted message has no receiver: the New and Forward buttons do nothing.
        void onStartComposing(const CuiPersistentMessageManager::Messages::StartComposing::Payload &data)
        {
            SwgCuiPersistentMessageComposer::setDefaults(data.senderName, data.subject, data.body, data.outOfBand);
            CuiActionManager::performAction("persistentMessageComposer", Unicode::String());
        }
        // the eighth callback -- PlayerCreatureController::Messages::StartingLocationsReceived (emitted by the controller message 0x1fc):
        // CuiMediatorFactory::activate("AvatarLocation2", 0, 1), SwgCuiHudFactory::setHudActive(false), SwgCuiAvatarLocation2::setLocations.  (The original
        // calls setLocations without testing the page; a missing mediator factory entry would crash it, here the call is skipped.)
        void onStartingLocations(const SwgCuiAvatarLocation2::Messages::StartingLocationsReceived::Payload &locations)
        {
            SwgCuiAvatarLocation2 *const page = dynamic_cast<SwgCuiAvatarLocation2 *>(CuiMediatorFactory::activate("AvatarLocation2", nullptr, true));
            SwgCuiHudFactory::setHudActive(false);
            if (page)
                page->setLocations(locations);
        }
        // the fifth callback -- SwgCuiCharacterSheet::Messages::ShowStatMigration (the character sheet's stat migration button).  An invalid id means the
        // player (Game::getPlayerCreature); the object must be a CreatureObject (dynamic_cast), else nothing happens.  The window of the
        // workspace ("WS_StatMigration") is told the creature (SwgCuiStatMigration::setCreature); the newbie tutorial is answered with "openStatMigration"
        // while the window is active (flag +0x56) or "closeStatMigration" (flag +0x57) once.
        void onShowStatMigration(const NetworkId &id)
        {
            NetworkId target = id;
            if (target == NetworkId::cms_invalid)
            {
                const CreatureObject *const player = Game::getPlayerCreature();
                target = player ? player->getNetworkId() : NetworkId::cms_invalid;
            }
            CreatureObject *const creature = dynamic_cast<CreatureObject *>(NetworkIdManager::getObjectById(target));
            if (!creature)
                return;
            CuiMediator *const window = CuiMediatorFactory::activateInWorkspace(SwgCuiStatMigration::MediatorName, false, true);
            if (!window)
                return;
            if (SwgCuiStatMigration *const stat = dynamic_cast<SwgCuiStatMigration *>(window))
                stat->setCreature(creature);
            const SwgCuiHudWindowManager::TutorialFlag flag = window->isActive() ? SwgCuiHudWindowManager::TF_openStatMigration : SwgCuiHudWindowManager::TF_closeStatMigration;
            if (!m_manager.getTutorialFlag(flag))
                return;
            m_manager.setTutorialFlag(flag, false);
            if (SwgCuiToolbarHost::services().sendNewbieTutorialResponse)
                SwgCuiToolbarHost::services().sendNewbieTutorialResponse(window->isActive() ? "openStatMigration" : "closeStatMigration");     // NewbieTutorialResponse
        }
        // the sixth callback -- CreatureObject::Messages::DamageTaken.  For the player's creature: in the first person view the damage of the frame (
        // health, action, mind) shows as a number beside the status window (SwgCuiAllTargets::addDamageText; right of the window when its centre is in the
        // left half of the workspace, else left of it), then the status page flashes in again (disabled, opacity 0, enabled).
        void onDamageTaken(CreatureObject &creature)
        {
            if (static_cast<Object *>(&creature) != Game::getPlayer())
                return;
            CuiMediator *const status = m_manager.getStatus();                        // +0x10
            if (Game::isViewFirstPerson())
            {
                const int health = creature.getDamageTakenOfFrame(0);
                const int action = creature.getDamageTakenOfFrame(1);
                const int mind = creature.getDamageTakenOfFrame(2);
                if (status)
                {
                    const UIWidget &statusPage = status->getPage();
                    UIPoint point = statusPage.GetWorldLocation();
                    bool anchorLeft = false;
                    if (point.x + statusPage.GetSize().x / 2 < m_manager.getWorkspace().getPage().GetSize().x / 2)
                    {
                        point.x += statusPage.GetSize().x;
                        anchorLeft = true;
                    }
                    if (SwgCuiAllTargets *const targets = dynamic_cast<SwgCuiAllTargets *>(m_manager.getWorkspace().findMediatorByType(typeid(SwgCuiAllTargets))))
                        targets->addDamageText(point, anchorLeft, health, action, mind);
                }
            }
            if (status)
            {
                UIPage &page = status->getPage();
                page.SetEnabled(false);
                page.SetOpacity(0.0f);                                               // +0x1c
                page.SetEnabled(true);
            }
        }
    private:
        SwgCuiHudWindowManager &m_manager;
    };

    std::shared_ptr<void> connectWindowCallbacks(MessageDispatch::Callback &callback, SwgCuiHudWindowManager &manager)
    {
        std::shared_ptr<ContainerSink> sink(new ContainerSink(manager));
        callback.connect<const CIM::Messages::ItemOpenRequest::Payload &, ContainerSink, CIM::Messages::ItemOpenRequest>(*sink, &ContainerSink::onOpen, static_cast<CIM::Messages::ItemOpenRequest *>(nullptr));
        callback.connect<const CIM::Messages::ItemOpenRequestNewWindow::Payload &, ContainerSink, CIM::Messages::ItemOpenRequestNewWindow>(*sink, &ContainerSink::onOpenNewWindow, static_cast<CIM::Messages::ItemOpenRequestNewWindow *>(nullptr));
        callback.connect<const CIM::Messages::ItemCloseAllInstances::Payload &, ContainerSink, CIM::Messages::ItemCloseAllInstances>(*sink, &ContainerSink::onCloseAll, static_cast<CIM::Messages::ItemCloseAllInstances *>(nullptr));
        callback.connect<const ClientSecureTradeManager::Messages::BeginTrade::Payload &, ContainerSink, ClientSecureTradeManager::Messages::BeginTrade>(*sink, &ContainerSink::onBeginTrade, static_cast<ClientSecureTradeManager::Messages::BeginTrade *>(nullptr));
        callback.connect<const ClientSecureTradeManager::Messages::Requested::Payload &, ContainerSink, ClientSecureTradeManager::Messages::Requested>(*sink, &ContainerSink::onTradeRequested, static_cast<ClientSecureTradeManager::Messages::Requested *>(nullptr));
        callback.connect<const CuiPersistentMessageManager::Messages::StartComposing::Payload &, ContainerSink, CuiPersistentMessageManager::Messages::StartComposing>(*sink, &ContainerSink::onStartComposing, static_cast<CuiPersistentMessageManager::Messages::StartComposing *>(nullptr));
        callback.connect<const SwgCuiAvatarLocation2::Messages::StartingLocationsReceived::Payload &, ContainerSink, SwgCuiAvatarLocation2::Messages::StartingLocationsReceived>(*sink, &ContainerSink::onStartingLocations, static_cast<SwgCuiAvatarLocation2::Messages::StartingLocationsReceived *>(nullptr));
        callback.connect<const NetworkId &, ContainerSink, SwgCuiCharacterMessages::ShowStatMigration>(*sink, &ContainerSink::onShowStatMigration, static_cast<SwgCuiCharacterMessages::ShowStatMigration *>(nullptr));
        callback.connect<CreatureObject &, ContainerSink, CreatureObject::Messages::DamageTaken>(*sink, &ContainerSink::onDamageTaken, static_cast<CreatureObject::Messages::DamageTaken *>(nullptr));
        return sink;
    }

    // SwgCuiHudWindowManager(Ground) create these mediators directly in the original; their classes live in other libraries
    CuiMediator *createHudMediator(const char *kind, UIPage &page, bool flag)
    {
        if (!std::strcmp(kind, "SwgCuiSystemMessage"))
            return new SwgCuiSystemMessage(page, flag ? SwgCuiSystemMessage::M_newbieHall : SwgCuiSystemMessage::M_normal);
        if (!std::strcmp(kind, "SwgCuiTargets"))
            return new SwgCuiTargets(page);
        if (!std::strcmp(kind, "SwgCuiCombatQueue"))
            return new SwgCuiCombatQueue(page);
        if (!std::strcmp(kind, "SwgCuiIncap"))
            return new SwgCuiIncap(page);
#ifdef SWG_GROUND_HUD_CHAT_WINDOW
        if (!std::strcmp(kind, "SwgCuiChatWindow"))
            return new SwgCuiChatWindowMediator(page, flag ? 1 : 0, true, 0);
#endif   // without it (not merged: AbstractFile is defined three times) the chat window is not built and the window manager logs UNIMPLEMENTED
        if (!std::strcmp(kind, "SwgCuiGroundRadar"))
            return new SwgCuiGroundRadar(page);                                                                                     // the window manager does the rest: createForHud would repeat its steps
        if (!std::strcmp(kind, "SwgCuiAllTargetsGround"))
            return new SwgCuiAllTargetsGround(page);
        if (!std::strcmp(kind, "SwgCuiStatusGround"))
            return new SwgCuiStatusGround(page);
        if (!std::strcmp(kind, "SwgCuiGroup"))
            return new SwgCuiGroup(page);
        return nullptr;
    }
}

void GroundHudBindings::bindToolbarHost(const ConfigFile &config)
{
    s_inventoryOverloadMargin = config.getKeyInt("ClientGame", "disableMovementInventoryOverload", 0, 2);
    s_debugPrint = config.getKeyBool("ClientGame", "debugPrint", 0, false);

    SwgCuiToolbarHost::Services &t = SwgCuiToolbarHost::services();

    // ---- the player / game state ---------------------------------------------------------------------------------------------------------------
    t.getInventoryVolume = [](int &current, int &total) -> bool {                                                // Game::getPlayerCreature -> getInventoryObject -> getVolumeContainer
        const CreatureObject *const creature = Game::getPlayerCreature();
        const ClientObject *const inventory = creature ? creature->getInventory() : nullptr;
        const VolumeContainer *const volume = inventory ? SwgCuiContainerInterface::getVolumeContainer(*inventory) : nullptr;
        if (!volume)
            return false;
        current = volume->getCurrentVolume();                                                                      // +0x20
        total = volume->getTotalVolume();                                                                          // +0x24
        return true;
    };
    t.getInventoryOverloadMargin = []() { return s_inventoryOverloadMargin; };
    t.hasNewMail = []() { return CuiPersistentMessageManager::hasNewMail(); };
    t.getQuestCount = []() -> int {                                                                              // PlayerObject: the set bits of the active quest bits + the quest map size
        const PlayerObject *const player = Game::getPlayerObject();
        if (!player)
            return 0;
        return player->questCount();
    };
    t.isHudSceneTypeSpace = []() { return Game::isSpaceInterface(); };
    t.isSpaceScene = []() { return Game::isSpaceInterface(); };
    t.showSystemStatusString = [](const Unicode::String &text) { CuiSystemMessageManager::sendFakeSystemMessage(text); };
    t.sendFakeSystemMessage = [](const Unicode::String &text) { CuiSystemMessageManager::sendFakeSystemMessage(text); };

    // ---- CuiPreferences / CuiSettings ----------------------------------------------------------------------------------------------------------
    t.getShowModifiersWindow = []() { return CuiPreferences::getShowModifiersWindow(); };
    t.setShowModifiersWindow = [](bool b) { CuiPreferences::setShowModifiersWindow(b); };
    t.getPreferencesCallback = []() -> Callback * { return &CuiPreferences::getModifiersWindowCallback(); };
    t.getKeybindingCallbackPreferences = []() -> Callback * { return &CuiPreferences::getKeybindingsChangedCallback(); };
    t.getKeybindingCallbackInputMap = []() -> Callback * { return InputScheme::getCallback(); };
    t.settingsSaveInteger = [](const std::string &owner, const std::string &name, int value) { CuiSettings::saveInteger(owner, name, value); };
    t.settingsSaveData = [](const std::string &owner, const std::string &name, const std::string &value) { CuiSettings::saveData(owner, name, value); };
    t.settingsLoadInteger = [](const std::string &owner, const std::string &name, int &value) { return CuiSettings::loadInteger(owner, name, value); };
    t.settingsLoadData = [](const std::string &owner, const std::string &name, std::string &value) { return CuiSettings::loadData(owner, name, value); };

    // ---- CuiActionManager ----------------------------------------------------------------------------------------------------------------------
    t.addAction = [](const std::string &id, SwgCuiToolbarHost::Action *action, bool) {
        addAdapterAction(id, action, [action](const std::string &actionId, const Unicode::String &params) { return action->performAction(actionId, params); });
    };
    t.removeAction = [](SwgCuiToolbarHost::Action *action) { removeAdapterAction(action); };
    t.performAction = [](const std::string &id, const Unicode::String &params) { CuiActionManager::performAction(id, params); };

    // ---- commands, input map -------------------------------------------------------------------------------------------------------------------
    t.performDragInfo = [](const CuiDragInfo &item) -> bool {
        if (item.type == CuiDragInfoTypes::CDIT_object)
        {
            ClientObject *const object = item.getClientObject();
            if (!object)
                return false;                                                                                   // Warning "no object found for the dragging object handle action whatever."
            CuiRadialMenuManager::performDefaultAction(*object, false, 0);
            return true;
        }
        if (item.type != CuiDragInfoTypes::CDIT_command && item.type != CuiDragInfoTypes::CDIT_macro)
            return false;                                                                                       // Warning "bad type"
        if (!item.cmd.empty())
            return CuiMessageQueueManager::executeCommandByName(item.cmd);
        if (!item.str.empty())
            return CuiMessageQueueManager::executeCommandByString(item.str, true);
        return false;                                                                                           // Warning "Invalid"
    };
    t.getInputMapCommandText = [](const std::string &commandName, std::string &text) { return CuiMessageQueueManager::findInputMapCommandText(commandName, text, false); };
    t.getKeyBindingString = [](const std::string &command, Unicode::String &binding) -> bool {                  // on Game::getGameInputMap
        InputMap *const map = groundInputMap();
        return map && CuiKeymap::getInputMapKeyBinding(*map, command, binding);
    };
    t.hasGameInputMap = []() { return groundInputMap() != nullptr; };
    t.playerHasCommand = [](const std::string &commandName) -> bool {                                            // CreatureObject::getCommands + std::find
        const CreatureObject *const player = Game::getPlayerCreature();
        return player && player->hasCommand(commandName);                                                        // the same scan as CreatureObject::hasCommand
    };

    // ---- the HUD window managers ---------------------------------------------------------------------------------------------------------------
    t.getShowNetStatus = []() { return CuiPreferences::getNetStatusEnabled(); };
    t.getShowExpMonitor = []() { return CuiPreferences::getUseExpMonitor(); };
    t.getShowWaypointMonitor = []() { return CuiPreferences::getUseWaypointMonitor(); };
    t.isDebugInfoPageEnabled = []() { return s_debugPrint; };
    t.getHudOpacity = []() { return CuiPreferences::getHudOpacity(); };
    t.createHudMediator = &createHudMediator;
    t.setStatusPlayer = [](CuiMediator &status) {                                                                // the status mediator's vtable +0x34 with Game::getPlayer
        if (SwgCuiMfdStatus *const mfd = dynamic_cast<SwgCuiMfdStatus *>(&status))
            if (const Object *const player = Game::getPlayer())
                mfd->setTargetId(player->getNetworkId());
    };
    t.objectExists = [](const NetworkId &id) { return dynamic_cast<ClientObject *>(objectOf(id)) != nullptr; };  // NetworkIdManager::getObjectById -> asClientObject
    t.isShipObject = [](const NetworkId &id) {                                                                  // asClientObject (+0x44) -> asShipObject (+0x78)
        ClientObject *const clientObject = dynamic_cast<ClientObject *>(objectOf(id));
        return clientObject && clientObject->asShipObject() != nullptr;
    };
    t.requestObject = [](const NetworkId &id) {                                                                  // controller message 0x43c (MessageQueueGenericValueType<NetworkId>), flags 0xb, of the player creature
        Object *const player = Game::getPlayer();
        Controller *const controller = player ? player->getController() : nullptr;
        if (!controller)
            return;
        std::shared_ptr<NetworkIdData> data(new NetworkIdData);
        data->networkId = id.getValue();
        controller->appendMessage(0x43c, 0.0f, new MessageQueueWirePayload(0x43c, data), 0xb);
    };

    // update(float), the container windows
    t.getFrameNumber = []() { return Graphics::getFrameNumber(); };
    t.updateCombatQueueTarget = [](CuiMediator &queue) {                                                         // SwgCuiCombatQueue::updateTargetName
        if (SwgCuiCombatQueue *const combatQueue = dynamic_cast<SwgCuiCombatQueue *>(&queue))
            combatQueue->updateTargetName();
    };
    t.isNestedInventory = [](const NetworkId &id) -> bool {
        ClientObject *const object = dynamic_cast<ClientObject *>(objectOf(id));
        return object && CuiInventoryManager::isNestedInventory(*object, nullptr);
    };
    t.findSelectedInventory = []() -> CuiMediator * { return SwgCuiInventory::findSelectedInventoryPage(); };
    t.findInventoryByContainer = [](const NetworkId &id, const std::string &slot) -> CuiMediator * { return SwgCuiInventory::findInventoryPageByContainer(id, slot); };
    t.findInventoriesByContainer = [](const NetworkId &id, const std::string &slot, std::vector<CuiMediator *> &out) {
        SwgCuiInventory::InventoryVector pages;
        SwgCuiInventory::findInventoryPagesByContainer(id, slot, pages);
        for (size_t i = 0; i < pages.size(); ++i)
            out.push_back(pages[i]);
    };
    t.createInventoryWindow = [](CuiWorkspace &workspace, const NetworkId &id, const std::string &slot, bool usePaperDoll) -> CuiMediator * {
        ClientObject *const object = dynamic_cast<ClientObject *>(objectOf(id));
        return SwgCuiInventory::createInto(workspace.getPage(), object, slot, usePaperDoll, usePaperDoll);
    };
    t.setInventoryContainer = [](CuiMediator &inventory, const NetworkId &id, const std::string &slot) {
        if (SwgCuiInventory *const page = dynamic_cast<SwgCuiInventory *>(&inventory))
            page->setContainerObject(dynamic_cast<ClientObject *>(objectOf(id)), slot);
    };
    t.setInventorySendClose = [](CuiMediator &inventory, bool sendClose) {
        if (SwgCuiInventory *const page = dynamic_cast<SwgCuiInventory *>(&inventory))
            page->setSendClose(sendClose);
    };
    t.connectWindowCallbacks = &connectWindowCallbacks;
#ifdef SWG_GROUND_HUD_CHAT_WINDOW
    t.focusChatInput = [](CuiMediator &chatWindow, bool force) {
        if (SwgCuiChatWindowMediator *const chat = dynamic_cast<SwgCuiChatWindowMediator *>(&chatWindow))
            chat->updateInput(true, force, false);
    };
    t.startChatText = [](CuiMediator &chatWindow, const Unicode::String &text) {                                  // every window's
        (void)chatWindow;       // Game::Messages::ChatStartInput reaches the receiver of every chat window, not only the HUD's
        SwgCuiChatMessages::emitChatStartInput(text);
    };
#endif
    t.routeAction = &GroundHudBindings::routeAction;                                                             // routes (GroundHudRoutes.cpp)
    // the "shipChoose" action of (the ship terminal of a starport): the terminal search and the request 0x41c (SpaceLaunchBindings.cpp)
    SpaceLaunchBindings::install();
    t.toggleHudWindow = [](const char *window, SwgCuiHudWindowManager &manager) -> bool {
        if (!std::strcmp(window, "community"))
        {
            SwgCuiCommunitySetup::toggleWindow(manager, manager.getWorkspace());
            return true;
        }
        if (!std::strcmp(window, "characterSheet"))
        {
            // the character sheet of the workspace is toggled, else created below the workspace page, added, activated, focused and enabled; the newbie tutorial is
            // answered with "openCharacterSheet" (the sheet is open now) or "closeCharacterSheet" once
            CuiWorkspace &workspace = manager.getWorkspace();
            CuiMediator *sheet = workspace.findMediatorByType(typeid(SwgCuiCharacterSheet));
            if (!sheet)
            {
                sheet = SwgCuiCharacterSheet::createInto(workspace.getPage());
                sheet->setSettingsAutoSizeLocation(true, true);
                workspace.addMediator(*sheet);
                sheet->activate();
                workspace.focusMediator(*sheet, true);
                sheet->setEnabled(true);
            }
            else
                manager.toggleWorkspaceWindow(*sheet);
            const SwgCuiHudWindowManager::TutorialFlag flag = sheet->isActive() ? SwgCuiHudWindowManager::TF_openCharacterSheet : SwgCuiHudWindowManager::TF_closeCharacterSheet;
            if (manager.getTutorialFlag(flag))
            {
                manager.setTutorialFlag(flag, false);
                if (SwgCuiToolbarHost::services().sendNewbieTutorialResponse)
                    SwgCuiToolbarHost::services().sendNewbieTutorialResponse(sheet->isActive() ? "openCharacterSheet" : "closeCharacterSheet");      // NewbieTutorialResponse
            }
            return true;
        }
        return false;
    };
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// typing and Enter in the world.  The chat preference (CuiPreferences) for the HUD, the CuiIoWin and the chat window; the CuiIoWin's other preference queries
// (modeless interface, SWG mouse map, pointer mode camera, mouse mode default; the away-from-keyboard touch stays unbound: its Host is not); the chat
// window's action registration over the CuiActionManager.
void GroundHudBindings::bindChatInput()
{
    SwgCuiHudServices::services().getModalChat = []() { return CuiPreferences::getModalChat(); };
    CuiIoWin::Services &io = CuiIoWin::services();
    if (!io.getModalChat)
        io.getModalChat = []() { return CuiPreferences::getModalChat(); };
    if (!io.getUseModelessInterface)
        io.getUseModelessInterface = []() { return CuiPreferences::getUseModelessInterface(); };
    if (!io.getUseSwgMouseMap)
        io.getUseSwgMouseMap = []() { return CuiPreferences::getUseSwgMouseMap(); };
    if (!io.getPointerModeMouseCameraEnabled)
        io.getPointerModeMouseCameraEnabled = []() { return CuiPreferences::getPointerModeMouseCameraEnabled(); };
    if (!io.getMouseModeDefault)
        io.getMouseModeDefault = []() { return CuiPreferences::getMouseModeDefault(); };
#ifdef SWG_GROUND_HUD_CHAT_WINDOW
    SwgCuiChatWindowMediator::Hooks &chat = SwgCuiChatWindowMediator::hooks();
    if (!chat.getModalChat)
        chat.getModalChat = []() { return CuiPreferences::getModalChat(); };
    chat.addAction = [](const std::string &id, ActionHandler *action) {
        addAdapterAction(id, action, [action](const std::string &actionId, const Unicode::String &params) { return action->performAction(actionId, params); });
    };
    chat.removeAction = [](ActionHandler *action) { removeAdapterAction(action); };
    chat.connectCommandRequest = [](SwgCuiChatWindowMediator &window) -> std::shared_ptr<void> {
        std::shared_ptr<CommandRequestSink> sink(new CommandRequestSink(window));
        return sink;
    };
    chat.connectMessageCallbacks = [](SwgCuiChatWindow &core) -> std::shared_ptr<void> {
        std::shared_ptr<ChatMessageSink> sink(new ChatMessageSink(core));
        return sink;
    };
#endif
}
