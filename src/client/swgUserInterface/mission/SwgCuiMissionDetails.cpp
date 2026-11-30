// SwgCuiMissionDetails.cpp -- see SwgCuiMissionDetails.h for the layout.
#include "SwgCuiMissionDetails.h"

#include "ClientMissionObject.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "CuiMissionHost.h"
#include "CuiMissionManager.h"
#include "CuiStringIdsMission.h"
#include "CuiStringIdsOverlays.h"
#include "Fatal.h"
#include "MissionMessages.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UILowerString.h"
#include "UIPage.h"
#include "UITypeID.h"
#include "UIText.h"
#include "UIUtils.h"
#include "UnicodeUtils.h"

#include <string.h>
#include <vector>

#define SWG_STRICMP _stricmp

const char *const SwgCuiMissionDetails::MediatorName = "MissionDetails";
const char *const SwgCuiMissionDetails::PagePath = "/Mission.Details";
const char *const SwgCuiMissionDetails::CreateIntoPath = "/Mission.details";

namespace
{
    int s_detailsType = 1;                                                           // 0 == DT_ClientMissionObject, 1 == DT_None

    // the mission type CRCs (static initialisers, globals; the names are CrcLowerString::calculateCrc inputs)
    struct MissionTypes
    {
        MissionTypes()
        : destroy(ClientMissionObject::getTypeCrc("destroy")), recon(ClientMissionObject::getTypeCrc("recon")), deliver(ClientMissionObject::getTypeCrc("deliver")),
          escorttocreator(ClientMissionObject::getTypeCrc("escorttocreator")), escort(ClientMissionObject::getTypeCrc("escort")), bounty(ClientMissionObject::getTypeCrc("bounty")),
          survey(ClientMissionObject::getTypeCrc("survey")), crafting(ClientMissionObject::getTypeCrc("crafting")), musician(ClientMissionObject::getTypeCrc("musician")),
          dancer(ClientMissionObject::getTypeCrc("dancer")), hunting(ClientMissionObject::getTypeCrc("hunting")), assassin(ClientMissionObject::getTypeCrc("assassin"))
        {
        }
        unsigned int destroy, recon, deliver, escorttocreator, escort, bounty, survey, crafting, musician, dancer, hunting, assassin;
    };

    const MissionTypes &missionTypes()
    {
        static const MissionTypes types;
        return types;
    }

    // "true" (static std::string initialiser) / "false"
    const Unicode::String &strTrue()
    {
        static const Unicode::String s = Unicode::narrowToWide(std::string("true"));
        return s;
    }

    // the page property names (UILowerString ..)
    const UILowerString &propCreatorText() { static const UILowerString n("creator.text"); return n; }
    const UILowerString &propTargetText() { static const UILowerString n("target.text"); return n; }
    const UILowerString &propRewardText() { static const UILowerString n("reward.text"); return n; }
    const UILowerString &propLocationText() { static const UILowerString n("location.text"); return n; }
    const UILowerString &propDestLocationText() { static const UILowerString n("destlocation.text"); return n; }
    const UILowerString &propEfficiencyText() { static const UILowerString n("efficiency.text"); return n; }
    const UILowerString &propRewardVisible() { static const UILowerString n("reward.visible"); return n; }
    const UILowerString &propDifficultyText() { static const UILowerString n("difficulty.text"); return n; }
    const UILowerString &propDifficultyVisible() { static const UILowerString n("difficulty.visible"); return n; }

    void clearText(UIText &text)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }

    // the eight type names, in the order of the original's static initialisers
    const char *const cs_typeNames[8] = { "Destroy", "Deliver", "Bounty", "Entertainer", "Survey", "Crafting", "Hunting", "Assassin" };
}

int SwgCuiMissionDetails::getDetailsType() { return s_detailsType; }

int SwgCuiMissionDetails::findMissionTypeId(const std::string &name)
{
    for (int i = 0; i < 8; ++i)
        if (SWG_STRICMP(name.c_str(), cs_typeNames[i]) == 0)
            return i + 1;
    return 0;
}

SwgCuiMissionDetails *SwgCuiMissionDetails::createInto(UIPage &parent)
{
    UIPage *const page = CuiMediatorFactory::duplicateInto(parent, CreateIntoPath);
    if (!page)
        return nullptr;
    return new SwgCuiMissionDetails(*page);
}

SwgCuiMissionDetails::SwgCuiMissionDetails(UIPage &page)
: CuiMediator("SwgCuiMissionDetails", page),
  UIEventCallback(),
  MessageDispatch::Receiver(),
  m_pageDestroy(nullptr),
  m_pageDeliver(nullptr),
  m_pageBounty(nullptr),
  m_pageSurvey(nullptr),
  m_pageEntertainer(nullptr),
  m_pageCrafting(nullptr),
  m_pageHunting(nullptr),
  m_pageAssassin(nullptr),
  m_textDescription(nullptr),
  m_textTitle(nullptr),
  m_buttonExit(nullptr),
  m_buttonAccept(nullptr),
  m_buttonAbort(nullptr),
  m_buttonWaypoint(nullptr),
  m_messageBox(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_missionObjectDetails(nullptr),
  m_viewer(nullptr),
  m_target(nullptr),
  m_waypoint(),
  m_defaultViewerPitch(0.0f)
{
    s_detailsType = 1;                                                               // DT_None

    getCodeDataObject(TUIButton, m_buttonExit, "buttonExit", false);
    getCodeDataObject(TUIButton, m_buttonAccept, "buttonAccept", false);
    getCodeDataObject(TUIButton, m_buttonAbort, "buttonDelete", false);
    getCodeDataObject(TUIButton, m_buttonWaypoint, "buttonWaypoint", false);

    getCodeDataObject(TUIPage, m_pageDestroy, "compDestroy", false);
    getCodeDataObject(TUIPage, m_pageDeliver, "compDeliver", false);
    getCodeDataObject(TUIPage, m_pageBounty, "compBounty", false);
    getCodeDataObject(TUIPage, m_pageSurvey, "compSurvey", false);
    getCodeDataObject(TUIPage, m_pageEntertainer, "compEntertainer", false);
    getCodeDataObject(TUIPage, m_pageCrafting, "compCrafting", false);
    getCodeDataObject(TUIPage, m_pageHunting, "compHunting", false);
    getCodeDataObject(TUIPage, m_pageAssassin, "compAssassin", false);
    getCodeDataObject(TUIText, m_textDescription, "textDescription", false);
    getCodeDataObject(TUIText, m_textTitle, "labelTitle", false);

    UIWidget *viewer = nullptr;
    getCodeDataObject(TUIWidget, viewer, "viewer", false);
    m_viewer = viewer;
    if (m_viewer)
    {
        CuiMissionViewer &v = CuiMissionHost::get().getViewer(*m_viewer);
        v.setCameraLodBias(2.0f);
        m_defaultViewerPitch = v.getCameraPitch();                                   // viewer +0x128
        v.setLocalTooltip(CuiStringIdsAvatarUi::tooltip_viewer_3d_controls().localize());
        v.setAutoZoomOutOnly(false);
        v.setCameraZoomInWhileTurn(false);
        v.setAlterObjects(true);
        v.setCameraLookAtCenter(true);
        v.setDragYawOk(true);
        v.setPaused(false);
        v.setDragable(false);
        v.setContextCapable(true, false);
        v.setRotateSpeed(1.0f);
        v.setCameraForceTarget(false);
        v.setCameraTransformToObject(true);
        v.setCameraLodBias(3.0f);
        v.setCameraLodBiasOverride(true);
    }

    showDetailsPage(nullptr);                                                        // hide all the details pages
}

SwgCuiMissionDetails::~SwgCuiMissionDetails()
{
    m_pageDestroy = nullptr;
    m_pageDeliver = nullptr;
    m_pageBounty = nullptr;
    m_pageSurvey = nullptr;
    m_pageHunting = nullptr;
    m_pageAssassin = nullptr;
    m_buttonExit = nullptr;
    m_buttonAccept = nullptr;
    m_buttonAbort = nullptr;
    m_buttonWaypoint = nullptr;
    m_textDescription = nullptr;
    m_messageBox = nullptr;
    m_viewer = nullptr;
    m_missionObjectDetails = nullptr;
    m_waypoint = nullptr;
    if (m_target)
        CuiMissionHost::get().destroyTargetObject(m_target);
    m_target = nullptr;
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiMissionDetails::performActivate()
{
    UIEventCallback *const callback = this;
    m_buttonExit->AddCallback(callback);
    m_buttonAbort->AddCallback(callback);
    m_buttonWaypoint->AddCallback(callback);
    m_buttonAccept->AddCallback(callback);

    CuiManager::requestPointer(true);

    CuiMissionHost &host = CuiMissionHost::get();
    if (m_viewer)
        host.getViewer(*m_viewer).setPaused(false);

    updateDetails();

    if (!m_waypoint.getPointer())
        m_buttonWaypoint->SetVisible(false);                                         // vtable +0xb4(0)
    else
    {
        // the waypoint button is shown, with "Deactivate" while the waypoint is active and "Activate" otherwise
        m_buttonWaypoint->SetVisible(true);
        if (m_waypoint->isWaypointActive())                                          // +0x2ac
            m_buttonWaypoint->SetText(CuiStringIdsMission::waypoint_deactivate().localize());   // ECX
        else
            m_buttonWaypoint->SetText(CuiStringIdsMission::waypoint_activate().localize());     // ECX
    }

    setState(MS_closeable);
    setState(MS_closeDeactivates);

    m_textDescription->ScrollToPoint(UIPoint(0, 0));

    CuiWorkspaceHost *const workspace = CuiMediatorHost::services().getGameWorkspace ? CuiMediatorHost::services().getGameWorkspace() : nullptr;
    if (workspace)
        workspace->focusMediator(*this, true);

    m_callback->connect(*this, &SwgCuiMissionDetails::onMissionAccept, static_cast<CuiMissionManager::Messages::ResponseAccept *>(nullptr));
    m_callback->connect(*this, &SwgCuiMissionDetails::onMissionRemove, static_cast<CuiMissionManager::Messages::ResponseRemove *>(nullptr));
    m_callback->connect(*this, &SwgCuiMissionDetails::onMissionAbort, static_cast<CuiMissionManager::Messages::ResponseAbort *>(nullptr));

    if (!getPage().IsEnabled())
        getPage().SetEnabled(true);
}

void SwgCuiMissionDetails::performDeactivate()
{
    m_callback->disconnect(*this, &SwgCuiMissionDetails::onMissionAccept, static_cast<CuiMissionManager::Messages::ResponseAccept *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiMissionDetails::onMissionRemove, static_cast<CuiMissionManager::Messages::ResponseRemove *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiMissionDetails::onMissionAbort, static_cast<CuiMissionManager::Messages::ResponseAbort *>(nullptr));

    if (m_viewer)
        CuiMissionHost::get().getViewer(*m_viewer).setPaused(true);

    CuiManager::requestPointer(false);

    UIEventCallback *const callback = this;
    m_buttonExit->RemoveCallback(callback);
    m_buttonAbort->RemoveCallback(callback);
    m_buttonWaypoint->RemoveCallback(callback);
    m_buttonAccept->RemoveCallback(callback);

    m_waypoint = nullptr;                                                            // the watcher at +0xe0 lets go
}

void SwgCuiMissionDetails::onMissionAccept(const MessageQueueMissionGenericResponse &) { deactivate(); }   // the window closes when the mission is accepted
void SwgCuiMissionDetails::onMissionRemove(const MessageQueueMissionGenericResponse &) { deactivate(); }   // also when it is removed
void SwgCuiMissionDetails::onMissionAbort(const MessageQueueDataId &) { deactivate(); }                   // and when it is aborted

void SwgCuiMissionDetails::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &)
{
}

void SwgCuiMissionDetails::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonExit)
    {
        deactivate();
    }
    else if (context == m_buttonAccept)
    {
        if (m_missionObjectDetails)
            CuiMissionManager::acceptMission(m_missionObjectDetails->getNetworkId(), false);
    }
    else if (context == m_buttonAbort)
    {
        if (s_detailsType != 0)
            WarningStrictFatal("Bad details type for mission");
        if (m_missionObjectDetails)
            CuiMissionManager::removeMission(m_missionObjectDetails->getNetworkId(), false);
    }
    else if (context == m_buttonWaypoint)
    {
        // toggle the waypoint
        ClientWaypointObject *const waypoint = m_waypoint.getPointer();
        if (waypoint)
        {
            if (!waypoint->isWaypointActive())
            {
                CuiMissionHost::get().setWaypointActive(*waypoint, true);
                m_buttonWaypoint->SetText(CuiStringIdsMission::waypoint_deactivate().localize());
            }
            else
            {
                CuiMissionHost::get().setWaypointActive(*waypoint, false);
                m_buttonWaypoint->SetText(CuiStringIdsMission::waypoint_activate().localize());
            }
        }
    }
}

void SwgCuiMissionDetails::clearDetails()
{
    clearText(*m_textTitle);
    clearText(*m_textDescription);
    if (m_target)
        CuiMissionHost::get().destroyTargetObject(m_target);                         // the object's deleting destructor
    m_target = nullptr;
    if (m_viewer)
        CuiMissionHost::get().getViewer(*m_viewer).clearObjects();

    UIPage *const pages[8] = { m_pageDestroy, m_pageDeliver, m_pageBounty, m_pageSurvey, m_pageCrafting, m_pageEntertainer, m_pageHunting, m_pageAssassin };
    const Unicode::String empty;
    for (size_t i = 0; i < 8; ++i)
    {
        UIPage *const page = pages[i];
        page->SetProperty(propCreatorText(), empty);
        page->SetProperty(propTargetText(), empty);
        page->SetProperty(propRewardText(), empty);
        page->SetProperty(propLocationText(), empty);
        page->SetProperty(propDestLocationText(), empty);
        page->SetProperty(propLocationText(), empty);
        page->SetProperty(propEfficiencyText(), empty);
    }
}

void SwgCuiMissionDetails::updateDetails()
{
    clearDetails();

    if (!CuiMissionManager::getDetailsType() || !CuiMissionManager::getMission())
        deactivate();
    else
        setDetails(*CuiMissionManager::getMission());

    if (!getPage().IsEnabled())
        getPage().SetEnabled(true);
}

void SwgCuiMissionDetails::setSharedDetails(UIPage *page, const ClientMissionObject &details)
{
    showDetailsPage(page);
    if (!page)
        return;

    page->SetVisible(true);                                                          // vtable +0xb4
    page->SetScrollLocation(UIPoint(0, 0));                                          // vtable +0x84

    CuiMissionHost &host = CuiMissionHost::get();
    if (m_target)
        host.destroyTargetObject(m_target);
    m_target = host.createTargetObject(details.getTargetAppearanceCrc());            // ObjectTemplateList::lookUp / createObject, endBaselines

    m_textDescription->SetText(details.getDescription().localize());
    m_textTitle->SetText(details.getTitle().localize());
}

void SwgCuiMissionDetails::addCreatorToDetails(UIPage *page, const ClientMissionObject &details) const
{
    const Unicode::String &creator = details.getMissionCreator();
    if (creator.empty())
        page->SetProperty(propCreatorText(), CuiStringIdsMission::dynamic_mission().localize());   // ECX
    else
        page->SetProperty(propCreatorText(), creator);
}

void SwgCuiMissionDetails::addRewardToDetails(UIPage *page, const ClientMissionObject &details) const
{
    Unicode::String moneyStr;
    CuiMissionManager::formatMoney(moneyStr, details.getReward());
    page->SetProperty(propRewardVisible(), strTrue());
    page->SetProperty(propRewardText(), moneyStr);
}

void SwgCuiMissionDetails::addTargetToDetails(UIPage *page, const ClientMissionObject &details, bool)
{
    const Unicode::String targetName = Unicode::narrowToWide(details.getTargetName());
    if (!m_target)
    {
        if (m_viewer)
            CuiMissionHost::get().getViewer(*m_viewer).setObject(nullptr);
    }
    else if (m_viewer)
    {
        CuiMissionViewer &viewer = CuiMissionHost::get().getViewer(*m_viewer);
        viewer.setCameraForceTarget(true);
        viewer.setObject(m_target);
        viewer.recomputeZoom();
        viewer.setCameraForceTarget(false);
    }
    page->SetProperty(propTargetText(), targetName);
}

void SwgCuiMissionDetails::addStartLocationToDetails(UIPage *page) const
{
    Unicode::String text;
    if (page)
    {
        CuiMissionManager::formatLocationString(text, m_missionObjectDetails->getStartLocation());
        page->SetProperty(propLocationText(), text);
    }
}

void SwgCuiMissionDetails::addDestLocationToDetails(UIPage *page) const
{
    Unicode::String text;
    if (page)
    {
        CuiMissionManager::formatLocationString(text, m_missionObjectDetails->getEndLocation());     // getEndLocation
        page->SetProperty(propDestLocationText(), text);
    }
}

void SwgCuiMissionDetails::addDifficultyToDetails(UIPage *page, const ClientMissionObject &details) const
{
    Unicode::String difficulty;
    CuiMissionManager::formatDifficulty(difficulty, details.getDifficulty());
    page->SetProperty(propDifficultyVisible(), strTrue());
    page->SetProperty(propDifficultyText(), difficulty);
}

void SwgCuiMissionDetails::setDestroyDetails(const ClientMissionObject &details)
{
    UIPage *const page = m_pageDestroy;
    setSharedDetails(page, details);
    addTargetToDetails(page, details, false);
    addStartLocationToDetails(page);
    addCreatorToDetails(page, details);
    addRewardToDetails(page, details);
    addDifficultyToDetails(page, details);
}

void SwgCuiMissionDetails::setDeliverDetails(const ClientMissionObject &details)
{
    UIPage *const page = m_pageDeliver;
    setSharedDetails(page, details);
    addTargetToDetails(page, details, true);
    addStartLocationToDetails(page);
    addDestLocationToDetails(page);
    addCreatorToDetails(page, details);
    addRewardToDetails(page, details);
    addDifficultyToDetails(page, details);
}

void SwgCuiMissionDetails::setBountyDetails(const ClientMissionObject &details)
{
    UIPage *const page = m_pageBounty;
    setSharedDetails(page, details);
    addTargetToDetails(page, details, false);
    // the location of a bounty target is not known
    page->SetProperty(propLocationText(), CuiStringIdsMission::unknown_planet().localize());   // ECX
    addCreatorToDetails(page, details);
    addRewardToDetails(page, details);
    addDifficultyToDetails(page, details);
}

void SwgCuiMissionDetails::setSurveyDetails(const ClientMissionObject &details)
{
    UIPage *const page = m_pageSurvey;
    setSharedDetails(page, details);
    addCreatorToDetails(page, details);
    Unicode::String efficiency;
    UIUtils::FormatLong(efficiency, details.getDifficulty());                        // the difficulty of a survey mission is its efficiency
    page->SetProperty(propEfficiencyText(), efficiency);
    addTargetToDetails(page, details, false);
    addRewardToDetails(page, details);
}

void SwgCuiMissionDetails::setEntertainerDetails(const ClientMissionObject &details)
{
    UIPage *const page = m_pageEntertainer;
    setSharedDetails(page, details);
    addStartLocationToDetails(page);
    addCreatorToDetails(page, details);
    addTargetToDetails(page, details, false);
    addRewardToDetails(page, details);
    addDifficultyToDetails(page, details);
}

void SwgCuiMissionDetails::setCraftingDetails(const ClientMissionObject &details)
{
    UIPage *const page = m_pageCrafting;
    setSharedDetails(page, details);
    addStartLocationToDetails(page);
    addDestLocationToDetails(page);
    addCreatorToDetails(page, details);
    addTargetToDetails(page, details, false);
    addRewardToDetails(page, details);
    addDifficultyToDetails(page, details);
}

void SwgCuiMissionDetails::setHuntingDetails(const ClientMissionObject &details)
{
    UIPage *const page = m_pageHunting;
    setSharedDetails(page, details);
    addCreatorToDetails(page, details);
    addTargetToDetails(page, details, false);
    addRewardToDetails(page, details);
    addDifficultyToDetails(page, details);
}

void SwgCuiMissionDetails::setAssassinDetails(const ClientMissionObject &details)
{
    UIPage *const page = m_pageAssassin;
    setSharedDetails(page, details);
    addTargetToDetails(page, details, false);
    addStartLocationToDetails(page);
    addCreatorToDetails(page, details);
    addRewardToDetails(page, details);
    addDifficultyToDetails(page, details);
}

void SwgCuiMissionDetails::showDetailsPage(UIPage *page)
{
    // first hide all the pages ...
    m_pageDeliver->SetVisible(false);
    m_pageDestroy->SetVisible(false);
    m_pageBounty->SetVisible(false);
    m_pageSurvey->SetVisible(false);
    m_pageEntertainer->SetVisible(false);
    m_pageCrafting->SetVisible(false);
    m_pageHunting->SetVisible(false);
    m_pageAssassin->SetVisible(false);
    // ... then the one that was asked for (one of the above, or nullptr)
    if (page)
        page->SetVisible(true);
}

void SwgCuiMissionDetails::setDetails(const ClientMissionObject &details)
{
    s_detailsType = 0;                                                               // DT_ClientMissionObject

    CuiMissionHost &host = CuiMissionHost::get();
    if (!host.missionHasContainer(details))                                          // ContainerInterface::getContainer
    {
        deactivate();
        return;
    }

    m_missionObjectDetails = &details;

    // the mission's waypoint, when it has a visible one: its button text follows its state
    if (ClientWaypointObject *const waypoint = host.findMissionWaypoint(details))
    {
        m_waypoint = waypoint;
        if (m_waypoint->isWaypointActive())
            m_buttonWaypoint->SetText(CuiStringIdsMission::waypoint_deactivate().localize());
        else
            m_buttonWaypoint->SetText(CuiStringIdsMission::waypoint_activate().localize());
    }

    const MissionTypes &t = missionTypes();
    const unsigned int type = details.getType();
    if (type == t.destroy || type == t.recon)
        setDestroyDetails(details);
    else if (type == t.deliver || type == t.escorttocreator || type == t.escort)
        setDeliverDetails(details);
    else if (type == t.bounty)
        setBountyDetails(details);
    else if (type == t.survey)
        setSurveyDetails(details);
    else if (type == t.dancer || type == t.musician)
        setEntertainerDetails(details);
    else if (type == t.crafting)
        setCraftingDetails(details);
    else if (type == t.hunting)
        setHuntingDetails(details);
    else if (type == t.assassin)
        setAssassinDetails(details);
    else
        WarningStrictFatal("Bad mission details type %i:", static_cast<int>(type));

    // a mission in the player's datapad is already accepted: it can be aborted and tracked, a mission still in the terminal can be accepted
    if (host.isMissionInPlayerDatapad(details))
    {
        m_buttonAccept->SetVisible(false);
        m_buttonAbort->SetVisible(true);
        m_buttonWaypoint->SetVisible(true);
    }
    else
    {
        m_buttonAccept->SetVisible(true);
        m_buttonAbort->SetVisible(false);
        m_buttonWaypoint->SetVisible(false);
    }

    if (!getPage().IsEnabled())
        getPage().SetEnabled(true);
}
