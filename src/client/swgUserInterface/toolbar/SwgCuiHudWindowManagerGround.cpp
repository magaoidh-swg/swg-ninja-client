// SwgCuiHudWindowManagerGround.cpp -- see SwgCuiHudWindowManagerGround.h.
#include "SwgCuiHudWindowManagerGround.h"

#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiWorkspace.h"
#include "Fatal.h"
#include "Message.h"
#include "Object.h"
#include "ClientEffectMessages.h"
#include "MiscServerClientMessages.h"
#include "UnicodeUtils.h"
#include "SwgCuiAttributeModifiers.h"
#include "UIPage.h"
#include <cstdio>

namespace
{
    std::map<NetworkId, int> s_pendingLottery;
    const int cs_maxLotteryRequests = 0x100;

    UIPage &findPage(CuiMediator &hud, const char *name)
    {
        UIBaseObject *const object = hud.getCodeDataObject(hud.getCodeData(), TUIPage, name, true);
        if (!object || !object->IsA(TUIPage))
            Fatal("Unable to find CodeData object '%s' from '%s'", name, hud.getPage().GetFullPath().c_str());
        return *static_cast<UIPage *>(object);
    }

    CuiMediator *make(const char *kind, UIPage &page)
    {
        SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
        if (host.createHudMediator)
            return host.createHudMediator(kind, page, false);
        SwgCuiToolbarHost::reportUnimplemented((std::string("SwgCuiHudWindowManagerGround: the ") + kind + " mediator belongs to another library (createHudMediator hook not installed)").c_str());
        return nullptr;
    }

    void showWindow(CuiMediator *window, CuiWorkspace &workspace)
    {
        workspace.addMediator(*window);
        window->fetch();
        window->activate();
        window->setEnabled(true);
        workspace.focusMediator(*window, true);
    }
}

SwgCuiHudWindowManagerGround::SwgCuiHudWindowManagerGround(CuiMediator &hud, CuiWorkspace &workspace)
: SwgCuiHudWindowManager(hud, workspace),
  m_radar(nullptr),
  m_attribMod(nullptr)
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();

    UIPage &radarPage = findPage(hud, "RadarPage");

    radarPage.SetEnabled(true);
    radarPage.SetEnabled(false);
    m_radar = make("SwgCuiGroundRadar", radarPage);
    if (m_radar)
    {
        m_radar->setSettingsAutoSizeLocation(true, true);
        m_radar->setStickyVisible(true);
        m_radar->fetch();
        m_radar->activate();
        m_workspace->addMediator(*m_radar);
    }

    UIPage &allTargetsPage = findPage(hud, "AllTargets");

    allTargetsPage.SetEnabled(false);
    if (CuiMediator *const allTargets = make("SwgCuiAllTargetsGround", allTargetsPage))
    {
        allTargets->setStickyVisible(true);
        allTargets->activate();
        m_workspace->addMediator(*allTargets);
    }

    UIPage &attribPage = findPage(hud, "AttribMod");

    attribPage.SetEnabled(false);
    m_attribMod = new SwgCuiAttributeModifiers(attribPage);
    m_attribMod->setSettingsAutoSizeLocation(true, true);
    m_attribMod->setStickyVisible(true);
    m_attribMod->fetch();
    if (host.getShowModifiersWindow ? host.getShowModifiersWindow() : false)
        m_attribMod->activate();
    m_workspace->addMediator(*m_attribMod);

    UIPage &statusPage = findPage(hud, "MfdStatusPage");

    statusPage.SetEnabled(false);
    CuiMediator *const status = make("SwgCuiStatusGround", statusPage);        // downcast to the MFD status
    if (status)
    {
        status->setSettingsAutoSizeLocation(true, true);
        status->setStickyVisible(true);
        status->fetch();
        status->activate();
        m_workspace->addMediator(*status);
        if (host.setStatusPlayer)
            host.setStatusPlayer(*status);                                      // vtable +0x34 with the player tangible
    }
    setStatus(status);

    UIPage &groupPage = findPage(hud, "group");

    groupPage.SetEnabled(false);
    if (CuiMediator *const group = make("SwgCuiGroup", groupPage))
    {
        group->setSettingsAutoSizeLocation(true, true);
        group->setStickyVisible(true);
        group->activate();
        m_workspace->addMediator(*group);
    }

    // ResourceListForSurveyMessage is connected twice in the original (the receiver set makes the second call a no-op)
    connectToMessage("ResourceListForSurveyMessage");
    connectToMessage("SurveyMessage");
    connectToMessage("ResourceListForSurveyMessage");
    connectToMessage("Game::SCENE_CHANGED");
}

SwgCuiHudWindowManagerGround::~SwgCuiHudWindowManagerGround()
{
    if (m_radar)
    {
        m_workspace->removeMediator(*m_radar);
        m_radar->release();
        m_radar = nullptr;
    }
    if (m_attribMod)
    {
        m_workspace->removeMediator(*m_attribMod);
        m_attribMod->release();
        m_attribMod = nullptr;
    }
}

void SwgCuiHudWindowManagerGround::toggleSurveyWindow()
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    if (host.windowAction)
        host.windowAction("toggleSurveyWindow", nullptr, NetworkId(), NetworkId());
    else
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManagerGround::toggleSurveyWindow: the survey window (SwgCuiSurvey) belongs to another library");
}

void SwgCuiHudWindowManagerGround::spawnShipChoose(const NetworkId &terminal)
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    const bool space = host.isSpaceScene ? host.isSpaceScene() : false;
    if (space)
        return;
    if (host.windowAction)
    {
        CuiMediator *const window = CuiMediatorFactory::activateInWorkspace("WS_ShipChoose", false, true);
        if (window)
            host.windowAction("shipChoose", window, terminal, NetworkId());
    }
    else
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManagerGround::spawnShipChoose: the WS_ShipChoose window belongs to another library");
}

void SwgCuiHudWindowManagerGround::spawnShipView(const NetworkId &ship, const NetworkId &owner)
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    if (host.isSpaceScene && host.isSpaceScene())
        return;
    // the original opens the view only for a ShipObject (asClientObject +0x44, asShipObject +0x78); any other id leaves it closed
    if (!host.isShipObject)
    {
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManagerGround::spawnShipView: the ShipObject test (SwgCuiToolbarHost::isShipObject) is not bound");
        return;
    }
    if (!host.isShipObject(ship))
        return;
    if (host.windowAction)
    {
        CuiMediator *const window = CuiMediatorFactory::activateInWorkspace("WS_ShipView", false, true);
        if (window)
            host.windowAction("shipView", window, ship, owner);
    }
    else
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManagerGround::spawnShipView: the WS_ShipView window belongs to another library");
}

void SwgCuiHudWindowManagerGround::spawnDroidCommand(const NetworkId &droid)
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    if (!host.objectExists || !host.objectExists(droid))
        return;
    if (host.windowAction)
    {
        CuiMediator *const window = CuiMediatorFactory::activateInWorkspace("WS_DroidCommand", false, true);
        if (window)
            host.windowAction("droidCommand", window, droid, NetworkId());
    }
    else
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManagerGround::spawnDroidCommand: the WS_DroidCommand window belongs to another library");
}

void SwgCuiHudWindowManagerGround::spawnGroupLootLottery(const NetworkId &container)
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    if (host.objectExists && host.objectExists(container))
    {
        // known: forget the pending request and open the window in the workspace
        s_pendingLottery.erase(container);
        if (host.createWindow)
        {
            if (CuiMediator *const window = host.createWindow("GroupLootLottery", container, NetworkId()))
                showWindow(window, *m_workspace);
        }
        else
            SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManagerGround::spawnGroupLootLottery: the lottery window belongs to another library");
        return;
    }

    int count = 0;
    const std::map<NetworkId, int>::iterator it = s_pendingLottery.find(container);
    if (it != s_pendingLottery.end())
        count = it->second;
    if (count > cs_maxLotteryRequests)
    {
        s_pendingLottery.erase(container);
        return;
    }
    s_pendingLottery[container] = count + 1;
    if (host.requestObject)
        host.requestObject(container);                                      // controller message 0x43c, flags 0xb
    else
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManagerGround::spawnGroupLootLottery: requestObject hook not installed (controller message 0x43c)");
}

void SwgCuiHudWindowManagerGround::closeGroupLootLottery(const NetworkId &container)
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    if (host.objectExists && host.objectExists(container) && host.windowAction)
        host.windowAction("closeGroupLootLottery", nullptr, container, NetworkId());
}

int SwgCuiHudWindowManagerGround::getPendingLotteryRequests(const NetworkId &container)
{
    const std::map<NetworkId, int>::const_iterator it = s_pendingLottery.find(container);
    return it == s_pendingLottery.end() ? 0 : it->second;
}

void SwgCuiHudWindowManagerGround::clearPendingLotteryRequests()
{
    s_pendingLottery.clear();
}

void SwgCuiHudWindowManagerGround::receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message)
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    if (message.isType("ResourceListForSurveyMessage") || message.isType("SurveyMessage"))
    {
        if (message.isType("ResourceListForSurveyMessage"))
            toggleSurveyWindow();
        if (!(host.handleHudMessage && host.handleHudMessage(message)))
            SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManagerGround: survey data for the survey window (window of another library)");
    }
    else if (message.isType("NewbieTutorialEnableHudElement"))
    {
        typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
        if (const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message))
        {
            Archive::ReadIterator ri = payload->getValue().begin();
            const NewbieTutorialEnableHudElement m(ri);
            if ((m.getName() == "radar" || m.getName() == "all") && m_radar)
            {
                setElementFade(m_radar, m.getBlinkTime());
                enableElement(m_radar, m.getEnable(), true);
            }
        }
    }
    else if (message.isType("Game::SCENE_CHANGED") && m_radar && host.handleHudMessage)
        host.handleHudMessage(message);                                         // the radar re-reads the scene
    SwgCuiHudWindowManager::receiveMessage(source, message);
}

void SwgCuiHudWindowManagerGround::update()
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    if (host.updateSurveyWindow)
        host.updateSurveyWindow(m_workspace);                                   // terrain, player, survey window
    else
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudWindowManagerGround::update: the survey window refresh from the survey tool belongs to another library");
    SwgCuiHudWindowManager::update();
}
