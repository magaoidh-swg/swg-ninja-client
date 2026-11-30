// SwgCuiHudWindowManagerSpace.cpp -- see SwgCuiHudWindowManagerSpace.h.
#include "SwgCuiHudWindowManagerSpace.h"

#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiWorkspace.h"
#include "Fatal.h"
#include "Message.h"
#include "MiscServerClientMessages.h"
#include "SpaceHudHost.h"
#include "SwgCuiShipReticle.h"
#include "SwgCuiSpaceMissileCount.h"
#include "UIPage.h"

#include <string>

namespace
{
    SpaceHud::Host &h() { return SpaceHud::host(); }

    const char *const cs_radar = "radar";
    const char *const cs_all = "all";

    // the HUD's CodeData page `name`; Fatal "Unable to find CodeData object '%s' from '%s'" when it is missing or is not a page
    UIPage &findPage(CuiMediator &hud, const char *name)
    {
        UIBaseObject *const object = hud.getCodeDataObject(hud.getCodeData(), TUIPage, name, true);
        if (!object || !object->IsA(TUIPage))
            Fatal("Unable to find CodeData object '%s' from '%s'", name, hud.getPage().GetFullPath().c_str());
        return *static_cast<UIPage *>(object);
    }

    CuiMediator *createOther(const char *kind, UIPage &page)
    {
        CuiMediator *const mediator = h().createHudMediator(kind, page);
        if (!mediator)
            SpaceHud::unimplemented((std::string("SwgCuiHudWindowManagerSpace: the ") + kind + " mediator belongs to another library (SpaceHud::Host::createHudMediator answered null)").c_str());
        return mediator;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiHudWindowManagerSpace::SwgCuiHudWindowManagerSpace(CuiMediator &hud, CuiWorkspace &workspace)
: SwgCuiHudWindowManager(hud, workspace),
  m_radar(nullptr),
  m_flyOut(nullptr),
  m_shipReticle(nullptr),
  m_missileCount(nullptr),
  m_allTargets(nullptr),
  m_group(nullptr)
{
    // "RadarPage": SwgCuiSpaceRadar (operator new(0xd4)), auto size / location, sticky, fetched, active, in the workspace
    UIPage &radarPage = findPage(hud, "RadarPage");
    radarPage.SetEnabled(true);
    radarPage.SetEnabled(false);
    m_radar = createOther("SwgCuiSpaceRadar", radarPage);
    if (m_radar)
    {
        m_radar->setSettingsAutoSizeLocation(true, true);
        m_radar->setStickyVisible(true);
        m_radar->fetch();
        m_radar->activate();
        m_workspace->addMediator(*m_radar);
    }

    // "AllTargets": SwgCuiAllTargetsSpace (operator new(0x124)), sticky, active, in the workspace (not kept, not fetched)
    UIPage &allTargetsPage = findPage(hud, "AllTargets");
    allTargetsPage.SetEnabled(false);
    m_allTargets = createOther("SwgCuiAllTargetsSpace", allTargetsPage);
    if (m_allTargets)
    {
        m_allTargets->setStickyVisible(true);
        m_allTargets->activate();
        m_workspace->addMediator(*m_allTargets);
    }

    // "ShipReticle": SwgCuiShipReticle (operator new(0x9c))
    UIPage &reticlePage = findPage(hud, "ShipReticle");
    reticlePage.SetEnabled(true);
    m_shipReticle = new SwgCuiShipReticle(reticlePage);
    m_shipReticle->setStickyVisible(true);
    m_shipReticle->fetch();
    m_shipReticle->activate();
    m_workspace->addMediator(*m_shipReticle);

    // "FlyOut": SwgCuiSpaceFlyOutPage (operator new(0x98))
    UIPage &flyOutPage = findPage(hud, "FlyOut");
    flyOutPage.SetEnabled(false);
    flyOutPage.SetEnabled(true);
    m_flyOut = createOther("SwgCuiSpaceFlyOutPage", flyOutPage);
    if (m_flyOut)
    {
        m_flyOut->setStickyVisible(true);
        m_flyOut->fetch();
        m_flyOut->activate();
        m_workspace->addMediator(*m_flyOut);
    }

    // "GroupStatus": SwgCuiSpaceGroup (operator new(0xa4)), auto size / location, sticky, active, in the workspace (not kept, not fetched)
    UIPage &groupPage = findPage(hud, "GroupStatus");
    groupPage.SetEnabled(false);
    groupPage.SetEnabled(true);
    m_group = createOther("SwgCuiSpaceGroup", groupPage);
    if (m_group)
    {
        m_group->setSettingsAutoSizeLocation(true, true);
        m_group->setStickyVisible(true);
        m_group->activate();
        m_workspace->addMediator(*m_group);
    }

    // "MissileCount": SwgCuiSpaceMissileCount (operator new(0x9c))
    UIPage &missilePage = findPage(hud, "MissileCount");
    missilePage.SetEnabled(false);
    missilePage.SetEnabled(true);
    m_missileCount = new SwgCuiSpaceMissileCount(missilePage);
    m_missileCount->setStickyVisible(true);
    m_missileCount->fetch();
    m_missileCount->activate();
    m_workspace->addMediator(*m_missileCount);

    // the two debug windows (CuiPreferences::getUseSpaceDebugWindows)
    if (h().getUseSpaceDebugWindows())
    {
        CuiMediatorFactory::activateInWorkspace("WS_ShipSelfInfo", false, true);
        CuiMediatorFactory::activateInWorkspace("WS_ShipTargetInfo", false, true);
    }
}

SwgCuiHudWindowManagerSpace::~SwgCuiHudWindowManagerSpace()
{
    // radar, fly out, missile count, reticle: out of the workspace, released
    CuiMediator *const kept[4] = { m_radar, m_flyOut, m_missileCount, m_shipReticle };
    for (int i = 0; i < 4; ++i)
    {
        if (!kept[i])
            continue;
        m_workspace->removeMediator(*kept[i]);
        kept[i]->release();
    }
    m_radar = nullptr;
    m_flyOut = nullptr;
    m_missileCount = nullptr;
    m_shipReticle = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiHudWindowManagerSpace::receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message)
{
    if (message.isType("NewbieTutorialEnableHudElement"))                       // crc compare with the message type
    {
        typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
        if (const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message))
        {
            Archive::ReadIterator ri = payload->getValue().begin();
            const NewbieTutorialEnableHudElement element(ri);
            if (element.getName() == cs_radar || element.getName() == cs_all)
            {
                if (m_radar)
                {
                    setElementFade(m_radar, element.getBlinkTime());            // this, +0x68, blink time
                    if (!element.getEnable())
                    {
                        if (m_radar->isActive())                                // +0x1c & 0x800
                            m_radar->deactivate();
                    }
                    else if (!m_radar->isActive())
                        m_radar->activate();
                }
            }
        }
    }
    SwgCuiHudWindowManager::receiveMessage(source, message);
}

void SwgCuiHudWindowManagerSpace::spawnShipComponentDetail(const NetworkId &ship)
{
    SpaceHud::ObjectHandle const object = ship.isValid() ? h().findObject(ship) : nullptr;   // NetworkIdManager::getObjectById
    SpaceHud::ObjectHandle const shipObject = object ? h().asShip(object) : nullptr;         // +0x44 -> +0x78
    if (!shipObject)
        return;
    if (!CuiMediatorFactory::findConstructor("WS_ShipComponentDetail"))
        SpaceHud::unimplemented("SwgCuiHudWindowManagerSpace::spawnShipComponentDetail: the WS_ShipComponentDetail window is not registered");
    CuiMediator *const window = CuiMediatorFactory::toggleInWorkspace("WS_ShipComponentDetail");
    if (window)
        h().setShipComponentDetail(*window, shipObject);
}

void SwgCuiHudWindowManagerSpace::spawnHyperspaceMap()
{
    if (!CuiMediatorFactory::findConstructor("WS_HyperspaceMap"))
        SpaceHud::unimplemented("SwgCuiHudWindowManagerSpace::spawnHyperspaceMap: the WS_HyperspaceMap window is not registered");
    CuiMediatorFactory::toggleInWorkspace("WS_HyperspaceMap");
}

void SwgCuiHudWindowManagerSpace::setReticleVisible(bool visible)
{
    if (m_shipReticle)
        m_shipReticle->setReticleVisible(visible);
}
