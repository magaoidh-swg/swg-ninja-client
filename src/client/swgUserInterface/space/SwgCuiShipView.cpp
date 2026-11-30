// SwgCuiShipView.cpp -- see SwgCuiShipView.h.
//
//   * the group button is enabled from the player's group (populateGroupButton: a player with a group object and a multi passenger ship), refreshed by four group
//     callbacks (GroupObject MembersChanged / MemberAdded / MemberRemoved, CreatureObject GroupChanged) that performActivate connects;
//   * the group button only opens the space group launch window (it does not hand it the ship);
//   * performActivate / performDeactivate count the open launch UIs in GroupManager instead of closing the launch window.
// One quirk is kept on purpose: populateGroupButton tests the LAUNCH button (+0xAC), not the group button, before it looks at the player.
#include "SwgCuiShipView.h"

#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "ContainedByProperty.h"
#include "ContainerInterface.h"
#include "CreatureObject.h"
#include "CuiDialogsUtil.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiWidget3dObjectListViewer.h"
#include "Fatal.h"
#include "NetworkIdManager.h"
#include "ShipChassis.h"
#include "ShipChassisSlot.h"
#include "SwgCuiShipManagementHost.h"
#include "SwgCuiShipManagementTypes.h"
#include "SwgCuiShipStrings.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UIText.h"
#include "UnicodeUtils.h"
#include "UtilityDiag.h"

#include <cstdio>
#include <string>

namespace
{
    NetworkId s_terminal;
    float s_timer = 0.0f;

    // "%d" of the count the launch command carries
    std::string intToString(int value)
    {
        char buffer[16];
        std::snprintf(buffer, sizeof(buffer) - 1, "%d", value);
        buffer[sizeof(buffer) - 1] = '\0';
        return buffer;
    }

    // the clamped percentage of populateUiText: the x87 sequence (ratio = current / maximum when the maximum is not 0.0, clamped to 0.0 .. 1.0
    // times 100.0, __ftol) with the 24 bit precision control of the retail client
    int percentOf(float current, float maximum)
    {
        float ratio = (maximum != 0.0f) ? current / maximum : 0.0f;
        if (ratio < 0.0f)
            ratio = 0.0f;
        else if (ratio > 1.0f)
            ratio = 1.0f;
        return static_cast<int>(ratio * 100.0f);
    }
}

const char *const SwgCuiShipView::MediatorName = "WS_ShipView";
const char *const SwgCuiShipView::PagePath = "/space.shipview";
const float SwgCuiShipView::UpdateSeconds = 1.0f;
const float SwgCuiShipView::MaxRangeFromTerminal = 16.0f;

SwgCuiShipView::SwgCuiShipView(UIPage &page)
: CuiMediator("SwgCuiShipView", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_ship(),
  m_shipViewer(nullptr),
  m_title(nullptr),
  m_statsAttribs(nullptr),
  m_statsValues(nullptr),
  m_manageButton(nullptr),
  m_groupButton(nullptr),
  m_launchButton(nullptr),
  m_travelButton(nullptr)
{
    UIWidget *viewerWidget = nullptr;
    getCodeDataObject(TUIWidget, viewerWidget, "shipviewer", false);
    m_shipViewer = dynamic_cast<CuiWidget3dObjectListViewer *>(viewerWidget);
    if (!m_shipViewer)
        Fatal("SwgCuiShipView: the CodeData object 'shipviewer' is not a CuiWidget3dObjectListViewer");
    m_shipViewer->setAlterObjects(false);

    getCodeDataObject(TUIText, m_title, "title", false);
    CuiDialogsUtil::clearText(*m_title);
    m_title->SetPreLocalized(true);

    getCodeDataObject(TUIText, m_statsAttribs, "statsattribs", false);
    CuiDialogsUtil::clearText(*m_statsAttribs);
    m_statsAttribs->SetPreLocalized(true);

    getCodeDataObject(TUIText, m_statsValues, "statsvalues", false);
    CuiDialogsUtil::clearText(*m_statsValues);
    m_statsValues->SetPreLocalized(true);

    getCodeDataObject(TUIButton, m_manageButton, "buttonmanage", false);
    registerMediatorObject(*m_manageButton, true);
    getCodeDataObject(TUIButton, m_groupButton, "buttongroup", false);
    registerMediatorObject(*m_groupButton, true);
    getCodeDataObject(TUIButton, m_launchButton, "buttonlaunch", false);
    registerMediatorObject(*m_launchButton, true);
    getCodeDataObject(TUIButton, m_travelButton, "buttontravel", false);                            // the IsA test
    registerMediatorObject(*m_travelButton, true);

    clearUi();

    setState(MS_closeable);

    SwgCuiShipManagementHost::get().resetAcceptedLaunchMembers();
}

SwgCuiShipView::~SwgCuiShipView()
{
    clearUi();
    m_ship = static_cast<ShipObject *>(nullptr);                                                    // WatchedByList::remove
    m_shipViewer = nullptr;
    m_title = nullptr;
    m_statsAttribs = nullptr;
    m_statsValues = nullptr;
    m_manageButton = nullptr;
    m_groupButton = nullptr;
    m_launchButton = nullptr;
    m_travelButton = nullptr;
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiShipView::performActivate()
{
    CuiManager::requestPointer(true);
    m_shipViewer->setPaused(false);
    populateUi();
    setIsUpdating(true);

    m_callback->connect(*this, &SwgCuiShipView::onComponentsChanged, static_cast<ShipObject::Messages::ComponentsChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiShipView::onGroupMembersChanged, static_cast<GroupObject::Messages::MembersChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiShipView::onGroupMemberAdded, static_cast<GroupObject::Messages::MemberAdded *>(nullptr));
    m_callback->connect(*this, &SwgCuiShipView::onGroupMemberRemoved, static_cast<GroupObject::Messages::MemberRemoved *>(nullptr));
    m_callback->connect(*this, &SwgCuiShipView::onCreatureGroupChanged, static_cast<CreatureObject::Messages::GroupChanged *>(nullptr));

    SwgCuiShipManagementHost::get().openedLaunchIntoSpaceUI();
}

void SwgCuiShipView::performDeactivate()
{
    m_callback->disconnect(*this, &SwgCuiShipView::onComponentsChanged, static_cast<ShipObject::Messages::ComponentsChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiShipView::onGroupMembersChanged, static_cast<GroupObject::Messages::MembersChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiShipView::onGroupMemberAdded, static_cast<GroupObject::Messages::MemberAdded *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiShipView::onGroupMemberRemoved, static_cast<GroupObject::Messages::MemberRemoved *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiShipView::onCreatureGroupChanged, static_cast<CreatureObject::Messages::GroupChanged *>(nullptr));

    m_shipViewer->setPaused(true);
    setIsUpdating(false);
    CuiManager::requestPointer(false);
    SwgCuiShipManagementHost::get().closedLaunchIntoSpaceUI();
}

void SwgCuiShipView::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    s_timer += deltaTimeSecs;
    if (UpdateSeconds <= s_timer)
    {
        s_timer = 0.0f;
        populateUiText();
    }
}

void SwgCuiShipView::OnButtonPressed(UIWidget *context)
{
    SwgCuiShipManagementHost &host = SwgCuiShipManagementHost::get();
    ShipObject *const ship = m_ship.getPointer();

    if (context == m_manageButton)
    {
        if (!ship)
            return;
        // CuiActionManager::performAction(manageShipComponents, "<ship id> <terminal id>"); the buffer is 256 bytes (_snprintf 255)
        std::string parameters = ship->getNetworkId().getValueString() + " " + s_terminal.getValueString();
        if (parameters.size() > 255)
            parameters.resize(255);
        host.performAction("manageShipComponents", Unicode::narrowToWide(parameters));
    }
    else if (context == m_groupButton)
    {
        CuiMediatorFactory::activateInWorkspace("WS_SpaceGroupLaunch", false, true);                // the window is not handed the ship in this build
    }
    else if (context == m_launchButton)
    {
        if (!ship)
            return;

        if (!s_terminal.isValid())
        {
            UtilityDiag::warning("SwgCuiShipView launch invalid terminal [%s]", s_terminal.getValueString().c_str());
            return;
        }

        const ContainedByProperty *const containedBy = ContainerInterface::getContainedByProperty(*ship);
        if (!containedBy)
        {
            UtilityDiag::warning("SwgCuiShipView launch invalid ship contained by");
            return;
        }

        Unicode::String errorMessage;
        switch (ship->getShipLaunchable())
        {
        case ShipObject::SL_noReactor:
            errorMessage = SwgCuiShipStrings::ShipView::condition_reactor_uninstalled().localize();
            break;
        case ShipObject::SL_reactorDisabled:
            errorMessage = SwgCuiShipStrings::ShipView::condition_reactor_disabled().localize();
            break;
        case ShipObject::SL_noEngine:
            errorMessage = SwgCuiShipStrings::ShipView::condition_engine_uninstalled().localize();
            break;
        case ShipObject::SL_engineDisabled:
            errorMessage = SwgCuiShipStrings::ShipView::condition_engine_disabled().localize();
            break;
        default:
            break;
        }
        if (!errorMessage.empty())
        {
            host.createInfoBox(errorMessage);
            return;
        }

        // "<container id> <member count> <member id> ..." (the members that accepted the invitation of the group launch window)
        const std::set<NetworkId> &members = host.getAcceptedLaunchMembers();
        std::string parameterString = containedBy->getContainedByNetworkId().getValueString();
        parameterString += " " + intToString(static_cast<int>(members.size()));
        for (std::set<NetworkId>::const_iterator i = members.begin(); i != members.end(); ++i)
            parameterString += " " + i->getValueString();

        host.enqueueCommand("launchIntoSpace", s_terminal, Unicode::narrowToWide(parameterString));
        closeThroughWorkspace();
    }
    else if (context == m_travelButton)
    {
        const ContainedByProperty *const containedBy = ship ? ContainerInterface::getContainedByProperty(*ship) : nullptr;
        host.openTicketPurchaseForShip(ship != nullptr, s_terminal, containedBy != nullptr, containedBy ? containedBy->getContainedByNetworkId() : NetworkId::cms_invalid);
    }
}

void SwgCuiShipView::setShip(ShipObject *ship)
{
    if (!ship)
        return;
    if (ship != m_ship.getPointer())
        m_ship = ship;
    populateUi();
}

void SwgCuiShipView::setTerminal(const NetworkId &terminal)
{
    Object *const object = NetworkIdManager::getObjectById(terminal);
    ClientObject *const clientObject = object ? object->asClientObject() : nullptr;                 // vtable +0x40
    if (clientObject && clientObject->getGameObjectType() == SwgCuiShipManagementTypes::GOT_terminal_space)
    {
        s_terminal = terminal;
        setAssociatedObjectId(s_terminal);
        setMaxRangeFromObject(MaxRangeFromTerminal);
    }
}

void SwgCuiShipView::onGroupMembersChanged(const GroupObject &) { populateGroupButton(); }
void SwgCuiShipView::onCreatureGroupChanged(const CreatureObject &) { populateGroupButton(); }
void SwgCuiShipView::onGroupMemberAdded(const GroupObject::Messages::MemberAdded::Payload &) { populateGroupButton(); }
void SwgCuiShipView::onGroupMemberRemoved(const GroupObject::Messages::MemberRemoved::Payload &) { populateGroupButton(); }

void SwgCuiShipView::clearUi()
{
    m_shipViewer->clearObjects();
    CuiDialogsUtil::clearText(*m_title);
    CuiDialogsUtil::clearText(*m_statsAttribs);
    CuiDialogsUtil::clearText(*m_statsValues);
}

void SwgCuiShipView::populateUi()
{
    if (!m_ship.getPointer())
        return;
    clearUi();
    setupViewer();
    populateUiText();
    populateGroupButton();
}

void SwgCuiShipView::setupViewer()
{
    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return;
    m_shipViewer->clearObjects();
    m_shipViewer->addObject(ship);
    m_shipViewer->setViewDirty(true);
    m_shipViewer->setCameraForceTarget(true);
    m_shipViewer->recomputeZoom();
    m_shipViewer->setCameraForceTarget(false);
    m_shipViewer->setRotateSpeed(0.2f);
}

void SwgCuiShipView::populateUiText()
{
    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return;

    m_title->SetLocalText(ship->getLocalizedName());

    Unicode::String resultAttribs;
    Unicode::String resultValues;
    const Unicode::String colonNewline = Unicode::narrowToWide(std::string(":\n"));

    // the chassis line
    resultAttribs += SwgCuiShipStrings::ShipComponents::chassis().localize() + colonNewline;
    char buffer[64];
    std::snprintf(buffer, 63, "%d%%\n", percentOf(ship->getCurrentChassisHitPoints(), ship->getMaximumChassisHitPoints()));
    resultValues += Unicode::narrowToWide(std::string(buffer));

    // one line per installed component
    const ShipChassis *const chassis = ShipChassis::findShipChassisByCrc(ship->getChassisType());
    if (chassis)
    {
        const ShipChassis::SlotVector &slots = chassis->getSlots();
        for (ShipChassis::SlotVector::const_iterator i = slots.begin(); i != slots.end(); ++i)
        {
            const ShipChassisSlot &slot = *i;
            if (!ship->isSlotInstalled(slot.getSlotType()))
                continue;
            resultAttribs += slot.getLocalizedSlotName() + colonNewline;
            std::snprintf(buffer, 63, "%d%%\n", percentOf(ship->getComponentHitpointsCurrent(slot.getSlotType()), ship->getComponentHitpointsMaximum(slot.getSlotType())));
            resultValues += Unicode::narrowToWide(std::string(buffer));
        }
    }

    m_statsAttribs->SetLocalText(resultAttribs);
    m_statsValues->SetLocalText(resultValues);
}

void SwgCuiShipView::populateGroupButton()
{
    bool enabled = false;
    if (m_launchButton)                                                                             // the original tests the launch button here
    {
        CreatureObject *const player = SwgCuiShipManagementHost::get().getPlayerCreature();
        if (player)
        {
            const CachedNetworkId group(player->getGroup());                                        // player + 0x7B8
            Object *const groupObject = group.getObject();
            ShipObject *const ship = m_ship.getPointer();
            enabled = groupObject && ship && ship->isMultiPassenger();
        }
    }
    if (m_groupButton)
        m_groupButton->SetEnabled(enabled);
}

void SwgCuiShipView::onComponentsChanged(ShipObject &ship)
{
    if (&ship == m_ship.getPointer())
        populateUi();
}

const NetworkId &SwgCuiShipView::getTerminal() { return s_terminal; }
float SwgCuiShipView::getTimer() { return s_timer; }

void SwgCuiShipView::resetStateForTests()
{
    s_terminal = NetworkId::cms_invalid;
    s_timer = 0.0f;
}
