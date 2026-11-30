// SwgCuiHudWindowManager.cpp -- see SwgCuiHudWindowManager.h.
#include "SwgCuiHudWindowManager.h"

#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiWorkspace.h"
#include "Fatal.h"
#include "Message.h"
#include "Object.h"
#include "ClientEffectMessages.h"
#include "NetworkId.h"
#include "MiscServerClientMessages.h"
#include "UnicodeUtils.h"
#include "SwgCuiButtonBar.h"
#include "SwgCuiToolbar.h"
#include "ToolbarWidgets.h"
#include "Transceiver.h"
#include "UIPage.h"
#include "UIString.h"

#include <cstring>
#include <cstdio>

namespace
{
    // the names of the server messages the window manager listens to
    const char *const cs_messages[] = {
        "Game::SCENE_CHANGED",                                    // the symbol EGame::SCENE_CHANGED + 1
        "ResourceHarvesterActivatePageMessage::MESSAGE_TYPE",
        "ConnectionServerConnectionClosed",
        "PermissionListCreateMessage",
        "EnterStructurePlacementModeMessage",
        "EnterTicketPurchaseModeMessage",
        "NewbieTutorialRequest",
        "NewbieTutorialEnableHudElement",
        "ConsentRequestMessage",
        "OpenHolocronToPageMessage",
        "CloseHolocronMessage",
        "EditAppearanceMessage",
        "EditStatsMessage"
    };

    // the tutorial's element / answer names (statics)
    const char *const cs_flagNames[SwgCuiHudWindowManager::TF_count] = {
        "openCharacterSheet", "closeCharacterSheet", "openStatMigration", "closeStatMigration", "openInventory", "closeInventory", "openHolocron", "closeHolocron" };

    UIPage &findHudPage(CuiMediator &hud, const char *name)           // the typed CodeData lookup (TUIPage) with the Fatal of the original
    {
        UIBaseObject *const object = hud.getCodeDataObject(hud.getCodeData(), TUIPage, name, true);
        if (!object || !object->IsA(TUIPage))
            Fatal("Unable to find CodeData object '%s' from '%s'", name, hud.getPage().GetFullPath().c_str());
        return *static_cast<UIPage *>(object);
    }

    CuiMediator *createForeign(const char *kind, UIPage &page, bool flag)
    {
        SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
        if (host.createHudMediator)
            return host.createHudMediator(kind, page, flag);
        SwgCuiToolbarHost::reportUnimplemented((std::string("SwgCuiHudWindowManager: the ") + kind + " mediator is created by another library (createHudMediator hook not installed)").c_str());
        return nullptr;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiHudWindowManager::SwgCuiHudWindowManager(CuiMediator &hud, CuiWorkspace &workspace)
: MessageDispatch::Receiver(),
  m_workspace(&workspace),
  m_chatWindow(nullptr),
  m_status(nullptr),
  m_targets(nullptr),
  m_toolbar(nullptr),
  m_combatQueue(nullptr),
  m_inventory(nullptr),
  m_buttonBar(nullptr),
  m_connected(false),
  m_callback(new MessageDispatch::Callback),
  m_opacity(-1.0f),
  m_fadingElement(nullptr),
  m_fadeTime(0.0f),
  m_frameStamp(0),
  m_tradePending(false),
  m_inspectPending(false),
  m_inspectTarget()
{
    for (int i = 0; i < TF_count; ++i)
        m_tutorialFlags[i] = false;

    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    // the opacity effectors of the workspace's windows
    UIBaseObject *const enable = SwgCuiToolbarWidgets::findEffector(hud, "effectorEnable", false);
    UIBaseObject *const disable = SwgCuiToolbarWidgets::findEffector(hud, "effectorDisable", false);
    m_workspace->setEffectors(enable, disable);

    // the two system message windows (the second is the newbie one)
    for (int noob = 0; noob < 2; ++noob)
    {
        UIPage &page = findHudPage(hud, noob ? "SystemMessageNoob" : "SystemMessage");
        page.SetEnabled(false);
        if (CuiMediator *const mediator = createForeign("SwgCuiSystemMessage", page, noob != 0))
        {
            mediator->setStickyVisible(true);
            mediator->activate();
            m_workspace->addMediator(*mediator);
        }
    }

    // targets
    {
        UIPage &page = findHudPage(hud, "TargetsPage");
        page.SetEnabled(false);
        m_targets = createForeign("SwgCuiTargets", page, false);
        if (m_targets)
        {
            m_targets->setSettingsAutoSizeLocation(true, true);
            m_targets->setStickyVisible(true);
            m_targets->fetch();
            m_targets->activate();
            m_workspace->addMediator(*m_targets);
        }
    }

    const bool spaceScene = host.isSpaceScene ? host.isSpaceScene() : false;
    const bool hudSpace = host.isHudSceneTypeSpace ? host.isHudSceneTypeSpace() : false;

    // toolbar
    {
        UIPage &page = findHudPage(hud, "Toolbar");
        m_toolbar = new SwgCuiToolbar(page, spaceScene);
        m_toolbar->setSettingsAutoSizeLocation(true, true);
        m_toolbar->setStickyVisible(!hudSpace);
        m_toolbar->setShowFocusedGlowRect(false);                                        // byte +0x80
        m_toolbar->fetch();
        m_toolbar->activate();
        m_workspace->addMediator(*m_toolbar);
    }

    // button bar
    {
        UIPage &page = findHudPage(hud, "ButtonBar");
        m_buttonBar = new SwgCuiButtonBar(page);
        m_buttonBar->setSettingsAutoSizeLocation(true, true);
        m_buttonBar->setStickyVisible(!hudSpace);
        m_buttonBar->setShowFocusedGlowRect(false);
        m_buttonBar->fetch();
        m_buttonBar->activate();
        m_workspace->addMediator(*m_buttonBar);
    }

    // combat queue
    {
        UIPage &page = findHudPage(hud, "CombatQueue");
        page.SetEnabled(false);
        m_combatQueue = createForeign("SwgCuiCombatQueue", page, false);
        if (m_combatQueue)
        {
            m_combatQueue->setSettingsAutoSizeLocation(true, true);
            m_combatQueue->setStickyVisible(true);
            m_combatQueue->fetch();
            m_combatQueue->activate();
            m_workspace->addMediator(*m_combatQueue);
        }
    }

    // incapacitation (not kept; neither fetched nor activated here)
    {
        UIPage &page = findHudPage(hud, "incap");
        page.SetEnabled(false);
        if (CuiMediator *const incap = createForeign("SwgCuiIncap", page, false))
        {
            incap->setSettingsAutoSizeLocation(true, true);
            incap->setStickyVisible(true);
            m_workspace->addMediator(*incap);
        }
    }

    // chat window
    {
        UIPage &page = findHudPage(hud, "ChatWindow");
        page.SetEnabled(true);
        page.SetEnabled(false);
        m_chatWindow = createForeign("SwgCuiChatWindow", page, spaceScene);
        if (m_chatWindow)
        {
            m_chatWindow->setSettingsAutoSizeLocation(true, true);
            m_chatWindow->setStickyVisible(true);
            m_chatWindow->fetch();
            m_workspace->addMediator(*m_chatWindow);
            m_chatWindow->activate();
        }
    }

    // the optional monitor windows, then the input method indicator
    if (host.getShowNetStatus && host.getShowNetStatus())
        CuiMediatorFactory::activateInWorkspace("WS_NetStatus", false, true);
    if (host.getShowExpMonitor && host.getShowExpMonitor())
        CuiMediatorFactory::activateInWorkspace("WS_ExpMonitorBox", false, true);
    if (host.getShowWaypointMonitor && host.getShowWaypointMonitor())
        CuiMediatorFactory::activateInWorkspace("WS_WaypointMonitorBox", false, true);
    if (host.activateImeIndicator)
        host.activateImeIndicator(hudSpace ? "WS_IMEIndicatorSpace" : "WS_IMEIndicator");  // vtable +0x44
    else
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManager: the input method indicator (hook not installed)");
}

SwgCuiHudWindowManager::~SwgCuiHudWindowManager()
{
    delete m_callback;
    m_callback = nullptr;
    m_callbackOwner.reset();
    if (m_workspace)
    {
        m_workspace->setEffectors(nullptr, nullptr);
        CuiMediator *const elements[] = { m_chatWindow, m_status, m_targets, m_toolbar, m_combatQueue, m_buttonBar };
        for (size_t i = 0; i < sizeof(elements) / sizeof(elements[0]); ++i)
            if (elements[i])
                m_workspace->removeMediator(*elements[i]);
        if (m_inventory && m_inventory->getContainingWorkspace() == m_workspace)
            m_workspace->removeMediator(*m_inventory);
    }
    // releases the inventory (+0x20) first, then +0xc .. +0x1c and +0x24
    if (m_inventory)
        m_inventory->release();
    CuiMediator *const owned[] = { m_chatWindow, m_status, m_targets, m_toolbar, m_combatQueue, m_buttonBar };
    for (size_t i = 0; i < sizeof(owned) / sizeof(owned[0]); ++i)
        if (owned[i])
            owned[i]->release();
    m_chatWindow = m_status = m_targets = m_combatQueue = m_inventory = nullptr;
    m_toolbar = nullptr;
    m_buttonBar = nullptr;
    m_workspace = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiHudWindowManager::activate()
{
    if (m_connected)
        return;
    for (size_t i = 0; i < sizeof(cs_messages) / sizeof(cs_messages[0]); ++i)
        connectToMessage(cs_messages[i]);
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    // the nine transceiver callbacks (trade, inspect, container queues, stat migration, damage taken, starting locations, mail composer): the host connects them
    if (host.connectWindowCallbacks)
        m_callbackOwner = host.connectWindowCallbacks(*m_callback, *this);
    else
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManager::activate: the transceiver callbacks (connectWindowCallbacks hook not installed)");
    m_connected = true;
    m_workspace->setEnabled(true);
    if (host.isDebugInfoPageEnabled && host.isDebugInfoPageEnabled())
        CuiMediatorFactory::activate("DebugInfoPage", nullptr, true);
    updateOpacity();
    if (m_status && host.setStatusPlayer)
        host.setStatusPlayer(*m_status);                                                 // vtable +0x34 with Game::getPlayer
}

void SwgCuiHudWindowManager::deactivate()
{
    if (!m_connected)
        return;
    for (size_t i = 0; i < sizeof(cs_messages) / sizeof(cs_messages[0]); ++i)
        disconnectFromMessage(cs_messages[i]);
    // the nine transceiver callbacks are disconnected
    delete m_callback;
    m_callback = new MessageDispatch::Callback;
    m_callbackOwner.reset();
    m_connected = false;
    m_workspace->setEnabled(false);
}

void SwgCuiHudWindowManager::updateOpacity()
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    const float opacity = host.getHudOpacity ? host.getHudOpacity() : 1.0f;
    m_opacity = opacity;
    m_workspace->updateOpacities(opacity, opacity * 0.5f);
}

// the opacity follows the preference
void SwgCuiHudWindowManager::update()
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    // the combat queue shows the name of the target: with a frame number (Graphics::getFrameNumber) beyond the stamp at +0x2c plus one and the queue active
    // (states & 0x800) the queue refreshes it (SwgCuiCombatQueue::updateTargetName)
    if (host.getFrameNumber && m_frameStamp + 1 < host.getFrameNumber() && m_combatQueue && m_combatQueue->isActive())
    {
        if (host.updateCombatQueueTarget)
            host.updateCombatQueueTarget(*m_combatQueue);
        else
            SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManager::update: SwgCuiCombatQueue::updateTargetName (updateCombatQueueTarget hook not installed)");
    }
    const float opacity = host.getHudOpacity ? host.getHudOpacity() : 1.0f;
    if (opacity != m_opacity)
        updateOpacity();
}

void SwgCuiHudWindowManager::setElementFade(CuiMediator *element, float duration)
{
    if (duration > 0.0f)
    {
        m_fadingElement = element;
        m_fadeTime = duration;
    }
}

// an inactive window opens in the workspace and takes the focus; an active iconifiable one is iconified, otherwise closed
void SwgCuiHudWindowManager::toggleWorkspaceWindow(CuiMediator &window)
{
    if (!window.isActive())
    {
        window.activate();
        m_workspace->focusMediator(window, true);
        window.setEnabled(true);
        return;
    }
    if (window.isIconified())
        m_workspace->restore(window);
    else
        m_workspace->close(window);
}

void SwgCuiHudWindowManager::enableElement(CuiMediator *element, bool enable, bool testActive)
{
    if (!element)
        return;
    if (!enable)
    {
        if (!testActive || element->isActive())
            element->deactivate();
    }
    else if (!testActive || !element->isActive())
        element->activate();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the container window queues, update(float) and the inventory window
void SwgCuiHudWindowManager::queueOpenContainer(const NetworkId &container, const std::string &slotName, bool newWindow)
{
    if (container == NetworkId::cms_invalid)                                             // the callbacks ignore a null object (*param_1 == 0)
        return;
    PendingContainer entry;
    entry.id = container;
    entry.slotName = slotName;
    entry.newWindow = newWindow;
    m_openQueue.push_back(entry);
}

void SwgCuiHudWindowManager::queueCloseContainer(const NetworkId &container, const std::string &slotName)
{
    if (container == NetworkId::cms_invalid)
        return;
    PendingContainer entry;
    entry.id = container;
    entry.slotName = slotName;
    entry.newWindow = false;
    m_closeQueue.push_back(entry);
}

void SwgCuiHudWindowManager::setInspectPending(const NetworkId &target)
{
    m_inspectPending = true;
    m_inspectTarget = target;
}

namespace
{
    // the window below the workspace page (SwgCuiInventory::createInto), centred, then added to the workspace
    CuiMediator *createContainerWindow(CuiWorkspace &workspace, const NetworkId &container, const std::string &slotName, bool usePaperDoll)
    {
        SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
        if (!host.createInventoryWindow)
        {
            SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManager: the inventory window (SwgCuiInventory::createInto; createInventoryWindow hook not installed)");
            return nullptr;
        }
        CuiMediator *const window = host.createInventoryWindow(workspace, container, slotName, usePaperDoll);
        if (window)
        {
            window->getPage().Center();
            workspace.addMediator(*window);
        }
        return window;
    }

    // the tail every opened window gets: activated, enabled and focused in the workspace
    void showContainerWindow(CuiMediator &window, CuiWorkspace &workspace)
    {
        window.activate();
        window.setEnabled(true);
        workspace.focusMediator(window, true);
    }
}

void SwgCuiHudWindowManager::toggleInventory(const NetworkId &object)
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    if (!m_inventory)
    {
        m_inventory = createContainerWindow(*m_workspace, object, std::string(), true);
        if (!m_inventory)
            return;
        m_inventory->fetch();
    }
    if (m_inventory->isActive())
    {
        m_inventory->deactivate();
        return;
    }
    showContainerWindow(*m_inventory, *m_workspace);
    if (m_tutorialFlags[TF_closeInventory])
    {
        m_tutorialFlags[TF_closeInventory] = false;
        if (host.setInventorySendClose)
            host.setInventorySendClose(*m_inventory, true);
        else
            SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManager::toggleInventory: SwgCuiInventory::setSendClose (hook not installed)");
    }
    if (object != NetworkId::cms_invalid)
    {
        if (host.setInventoryContainer)
            host.setInventoryContainer(*m_inventory, object, std::string());
        else
            SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManager::toggleInventory: SwgCuiInventory::setContainer (hook not installed)");
    }
    m_workspace->focusMediator(*m_inventory, true);
    if (m_tutorialFlags[TF_openInventory])
    {
        m_tutorialFlags[TF_openInventory] = false;
        if (host.sendNewbieTutorialResponse)
            host.sendNewbieTutorialResponse(cs_flagNames[TF_openInventory]);             // NewbieTutorialResponse through GameNetwork::send
        else
            SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManager::toggleInventory: NewbieTutorialResponse (hook not installed)");
    }
}

void SwgCuiHudWindowManager::startChat(bool force)
{
    if (!m_chatWindow || !m_workspace)
        return;
    m_workspace->focusMediator(*m_chatWindow, true);
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    if (host.focusChatInput)
        host.focusChatInput(*m_chatWindow, force);
    else
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManager::startChat: the chat window's updateInput (focusChatInput hook not installed)");
}

void SwgCuiHudWindowManager::update(float deltaTimeSecs)
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    if (m_fadingElement)
    {
        // the tutorial blink (started it): the element is on while the fraction of the remaining time is at most one half
        // x87: fld [+0x60]; fsub dt; fcom 0.0f; fst [+0x60] -- the member is rounded to float, but the test against 0, the __ftol (on a copy of
        // st0) and the fraction test against 0.5f all use the unrounded difference (53-bit precision control), not the stored float
        const double remaining = static_cast<double>(m_fadeTime) - static_cast<double>(deltaTimeSecs);
        m_fadeTime = static_cast<float>(remaining);
        if (remaining <= 0.0)
        {
            if (!m_fadingElement->isActive())
                m_fadingElement->activate();
            m_fadingElement = nullptr;
            return;
        }
        const int whole = static_cast<int>(remaining);                                   // __ftol (truncation)
        const bool on = remaining - static_cast<double>(whole) <= 0.5;                   // fild; fsubr st(1); fcomp 0.5f
        if (on)
        {
            if (!m_fadingElement->isActive())
                m_fadingElement->activate();
        }
        else if (m_fadingElement->isActive())
            m_fadingElement->deactivate();
        return;
    }

    if (!m_tradePending)
    {
        if (m_inspectPending)
        {
            if (host.showInspectTarget)
                host.showInspectTarget();
            else
                SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManager::update(float): the inspection line (showInspectTarget hook not installed)");
            m_inspectPending = false;
            m_inspectTarget = NetworkId::cms_invalid;
        }
    }
    else
    {
        CuiMediatorFactory::activateInWorkspace("WS_Trade", false, true);
        m_tradePending = false;
    }

    // the windows to open
    if (!m_openQueue.empty())
    {
        for (size_t i = 0; i < m_openQueue.size(); ++i)
        {
            const PendingContainer &entry = m_openQueue[i];
            if (!host.objectExists || !host.objectExists(entry.id))                      // CachedNetworkId::getObject
                continue;
            CuiMediator *page = nullptr;
            bool findOrCreate = entry.newWindow;
            if (!entry.newWindow)
            {
                CuiMediator *const selected = host.findSelectedInventory ? host.findSelectedInventory() : nullptr;
                const bool nested = host.isNestedInventory && host.isNestedInventory(entry.id);
                if (!selected)
                {
                    if (!nested)
                        findOrCreate = true;
                    else if (!m_inventory || !m_inventory->isActive())
                        toggleInventory(entry.id);
                    else if (host.setInventoryContainer)
                        host.setInventoryContainer(*m_inventory, entry.id, std::string());
                }
                else if (selected == m_inventory && !nested)
                    findOrCreate = true;
                else if (host.setInventoryContainer)
                    host.setInventoryContainer(*selected, entry.id, std::string());
            }
            if (findOrCreate)
            {
                page = host.findInventoryByContainer ? host.findInventoryByContainer(entry.id, entry.slotName) : nullptr;
                if (!page)
                    page = createContainerWindow(*m_workspace, entry.id, entry.slotName, false);       // this, object, slot, 0
                if (page)
                    showContainerWindow(*page, *m_workspace);
            }
        }
        m_openQueue.clear();
    }

    // the windows to close
    if (!m_closeQueue.empty())
    {
        for (size_t i = 0; i < m_closeQueue.size(); ++i)
        {
            const PendingContainer &entry = m_closeQueue[i];
            if (!host.objectExists || !host.objectExists(entry.id))
                continue;
            std::vector<CuiMediator *> pages;
            if (host.findInventoriesByContainer)
                host.findInventoriesByContainer(entry.id, entry.slotName, pages);
            for (size_t p = 0; p < pages.size(); ++p)
            {
                pages[p]->deactivate();
                m_workspace->removeMediator(*pages[p]);
            }
        }
        m_closeQueue.clear();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiHudWindowManager::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
    const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message);

    if (message.isType("Game::SCENE_CHANGED"))
    {
        if (m_status && host.setStatusPlayer)
            host.setStatusPlayer(*m_status);
        const bool hudSpace = host.isHudSceneTypeSpace ? host.isHudSceneTypeSpace() : false;
        if (host.activateImeIndicator)
            host.activateImeIndicator(hudSpace ? "WS_IMEIndicatorSpace" : "WS_IMEIndicator");
        return;
    }
    if (message.isType("ResourceHarvesterActivatePageMessage::MESSAGE_TYPE"))
    {
        if (payload)
        {
            Archive::ReadIterator ri = payload->getValue().begin();
            const ResourceHarvesterActivatePageMessage m(ri);
            SwgCuiToolbarHost::performAction("harvester", Unicode::narrowToWide(NetworkId(m.getHarvesterId()).getValueString()));
        }
        return;
    }
    if (message.isType("OpenHolocronToPageMessage"))
    {
        if (payload)
        {
            Archive::ReadIterator ri = payload->getValue().begin();
            const OpenHolocronToPageMessage m(ri);
            SwgCuiToolbarHost::performAction("holocron", Unicode::narrowToWide(m.getPage()));
        }
        return;
    }
    if (message.isType("CloseHolocronMessage"))
    {
        CuiMediatorFactory::deactivateInWorkspace("WS_Holocron");
        return;
    }
    if (message.isType("EnterStructurePlacementModeMessage") || message.isType("EnterTicketPurchaseModeMessage"))
    {
        // the window is activated in the workspace; the follow-up call (the deed + template, or the planet + travel point) goes to the window of the other library
        // structure placement: CuiMediatorFactory::activate (not in a workspace), then the follow-up call -- the window is deactivated when
        // that fails; ticket purchase: activateInWorkspace, then the follow-up call
        const bool structure = message.isType("EnterStructurePlacementModeMessage");
        if (structure)
            CuiMediatorFactory::activate("StructurePlacement", nullptr, true);
        else
            CuiMediatorFactory::activateInWorkspace("WS_TicketPurchase", false, true);
        if (!(host.handleHudMessage && host.handleHudMessage(message)))
            SwgCuiToolbarHost::reportUnimplemented(structure ? "SwgCuiHudWindowManager: EnterStructurePlacementModeMessage follow-up (window of another library)"
                                                              : "SwgCuiHudWindowManager: EnterTicketPurchaseModeMessage follow-up (window of another library)");
        return;
    }
    if (message.isType("PermissionListCreateMessage") || message.isType("ConsentRequestMessage") || message.isType("EditStatsMessage"))
    {
        // the permission list, the consent and the stat migration: windows of other libraries.  The permission list works on this window manager's
        // workspace (+0x28), so the message is offered with m_workspace first
        if (m_workspace && host.handleWorkspaceMessage && host.handleWorkspaceMessage(message, *m_workspace))
            return;
        if (!(host.handleHudMessage && host.handleHudMessage(message)))
            SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManager: a server message for a window of another library (permission list, consent, edit stats; hook not installed)");
        return;
    }
    // EditAppearanceMessage: only constructs and destroys the message in this build (no window call); ConnectionServerConnectionClosed is connected
    // in activate but has no branch in -- both are no-ops here as in the original
    if (message.isType("NewbieTutorialEnableHudElement"))
    {
        if (!payload)
            return;
        Archive::ReadIterator ri = payload->getValue().begin();
        const NewbieTutorialEnableHudElement m(ri);
        const std::string &name = m.getName();
        const bool all = name == "all";
        if (all || name == "chatbox")
        {
            setElementFade(m_chatWindow, m.getBlinkTime());
            if (m_chatWindow)
                enableElement(m_chatWindow, m.getEnable(), true);
        }
        if (all || name == "hambar")
        {
            if (m_status)
            {
                setElementFade(m_status, m.getBlinkTime());
                enableElement(m_status, m.getEnable(), false);
            }
        }
        if (all || name == "toolbar")
        {
            setElementFade(m_toolbar, m.getBlinkTime());
            enableElement(m_toolbar, m.getEnable(), false);
        }
        if (all || name == "buttonbar")
        {
            setElementFade(m_buttonBar, m.getBlinkTime());
            if (m.getEnable())
                m_buttonBar->activate();
            else
                m_buttonBar->deactivate();
        }
        return;
    }
    if (message.isType("NewbieTutorialRequest"))
    {
        if (!payload)
            return;
        Archive::ReadIterator ri = payload->getValue().begin();
        const NewbieTutorialRequest m(ri);
        for (int i = 0; i < TF_count; ++i)
            if (m.getRequest() == cs_flagNames[i])
            {
                m_tutorialFlags[i] = true;
                break;
            }
        return;
    }
}
