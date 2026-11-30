// SwgCuiShipChoose.cpp -- see SwgCuiShipChoose.h.
#include "SwgCuiShipChoose.h"

#include "ClientObject.h"
#include "Container.h"
#include "ContainerInterface.h"
#include "CreatureObject.h"
#include "CuiDialogsUtil.h"
#include "CuiManager.h"
#include "CuiWidget3dObjectListViewer.h"
#include "NetworkIdManager.h"
#include "ObjectAttributeManager.h"
#include "ShipObject.h"
#include "SwgCuiShipManagementHost.h"
#include "SwgCuiShipManagementTypes.h"
#include "SwgCuiShipStrings.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIData.h"
#include "UIPage.h"
#include "UIText.h"
#include "UnicodeUtils.h"
#include "VolumeContainer.h"

#include <string>

namespace
{
    NetworkId s_terminal;
    bool s_closing = false;
    bool s_needToBuildCompPages = true;
    std::map<NetworkId, UIComposite *> s_shipCompPages;
    const UILowerString s_shipNetworkIdProperty("ShipNetworkId");

    UIText *textChild(UIBaseObject *page, const char *path)
    {
        return dynamic_cast<UIText *>(page->GetChild(path));
    }
}

const char *const SwgCuiShipChoose::MediatorName = "WS_ShipChoose";
const char *const SwgCuiShipChoose::PagePath = "/space.shipchoose";
const char *const SwgCuiShipChoose::ShipNetworkIdProperty = "ShipNetworkId";
const float SwgCuiShipChoose::MaxRangeFromTerminal = 16.0f;

SwgCuiShipChoose::SwgCuiShipChoose(UIPage &page)
: CuiMediator("SwgCuiShipChoose", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_shipComp(nullptr),
  m_sample(nullptr),
  m_closeButton(nullptr),
  m_parkingDataReceived(false)
{
    getCodeDataObject(TUIComposite, m_shipComp, "shipComp", false);
    m_shipComp->Clear();                                                                            // vtable +0xF0
    getCodeDataObject(TUIPage, m_sample, "sampleShip", false);
    getCodeDataObject(TUIButton, m_closeButton, "closeButton", false);
    registerMediatorObject(*m_closeButton, true);

    s_shipCompPages.clear();
    s_terminal = NetworkId::cms_invalid;
    s_closing = false;
    s_needToBuildCompPages = true;

    clearUI();
    setState(MS_closeable);

    m_callback->connect(*this, &SwgCuiShipChoose::onShipParkingDataReceived, static_cast<ShipParkingDataReceived *>(nullptr));
}

SwgCuiShipChoose::~SwgCuiShipChoose()
{
    m_callback->disconnect(*this, &SwgCuiShipChoose::onShipParkingDataReceived, static_cast<ShipParkingDataReceived *>(nullptr));
    clearUI();
    m_closeButton = nullptr;
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiShipChoose::performActivate()
{
    s_closing = false;
    CuiManager::requestPointer(true);
    if (s_needToBuildCompPages)
    {
        s_needToBuildCompPages = false;
        populateUI();
    }
}

void SwgCuiShipChoose::performDeactivate()
{
    CuiManager::requestPointer(false);
}

void SwgCuiShipChoose::OnButtonPressed(UIWidget *context)
{
    if (context == m_closeButton)
    {
        closeThroughWorkspace();
        return;
    }

    UIButton *const button = dynamic_cast<UIButton *>(context);                                     // __RTDynamicCast (UIButton)
    if (!button || s_closing)
        return;

    UINarrowString shipIdText;
    button->GetPropertyNarrow(s_shipNetworkIdProperty, shipIdText);
    const NetworkId shipId(shipIdText);
    if (!shipId.isValid())
        return;

    SwgCuiShipManagementHost &host = SwgCuiShipManagementHost::get();
    if (!host.isAdmin() && !m_parkingDataReceived && host.getValidateShipParkingLocation())         // m_parkingDataReceived is +0x98
    {
        host.createInfoBox(SwgCuiShipStrings::ShipChoose::no_parking_data().localize());
        return;
    }

    if (!s_terminal.isValid())
        return;

    Object *const object = NetworkIdManager::getObjectById(shipId);
    ClientObject *const clientObject = object ? object->asClientObject() : nullptr;                 // vtable +0x44
    ShipObject *const ship = clientObject ? clientObject->asShipObject() : nullptr;                 // vtable +0x78
    if (ship)
    {
        std::string parameters = shipIdText + " " + s_terminal.getValueString();                    // "%s %s", 256 byte buffer (_snprintf 255)
        if (parameters.size() > 255)
            parameters.resize(255);
        s_closing = true;
        host.performAction("shipView", Unicode::narrowToWide(parameters));                          // CuiActions::shipView: "<ship id> <terminal id>"
        closeThroughWorkspace();
    }
}

void SwgCuiShipChoose::setTerminal(const NetworkId &terminal)
{
    Object *const object = NetworkIdManager::getObjectById(terminal);
    ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
    if (clientObject && clientObject->getGameObjectType() == SwgCuiShipManagementTypes::GOT_terminal_space)    // 0x400B
    {
        setAssociatedObjectId(terminal);
        setMaxRangeFromObject(MaxRangeFromTerminal);
        s_terminal = terminal;
    }
}

void SwgCuiShipChoose::clearUI()
{
    m_shipComp->Clear();
    s_shipCompPages.clear();
}

void SwgCuiShipChoose::populateUI()
{
    clearUI();

    SwgCuiShipManagementHost &host = SwgCuiShipManagementHost::get();
    CreatureObject *const player = host.getPlayerCreature();
    if (!player)
        return;
    ClientObject *const datapad = player->getDatapad();
    if (!datapad)
        return;
    const VolumeContainer *const datapadContainer = ContainerInterface::getVolumeContainer(static_cast<const Object &>(*datapad));
    if (!datapadContainer)
        return;

    bool playerOwnsAShip = false;
    // every item of the datapad that contains a ship object is a ship control device
    for (ContainerConstIterator i = datapadContainer->begin(); i != datapadContainer->end(); ++i)
    {
        ShipObject *ship = nullptr;
        Object *const item = (*i).getObject();
        if (item)
        {
            const Container *const itemContainer = ContainerInterface::getContainer(static_cast<const Object &>(*item));
            if (itemContainer)
            {
                for (ContainerConstIterator j = itemContainer->begin(); j != itemContainer->end(); ++j)
                {
                    Object *const child = (*j).getObject();
                    ClientObject *const clientObject = child ? child->asClientObject() : nullptr;
                    ShipObject *const candidate = clientObject ? clientObject->asShipObject() : nullptr;
                    if (candidate)
                    {
                        ObjectAttributeManager::requestUpdate(candidate->getNetworkId(), false);    // the attributes are shown
                        ship = candidate;
                        playerOwnsAShip = true;
                        break;
                    }
                }
            }
        }
        if (ship)
            addShipCompPage(*ship);
    }

    if (!playerOwnsAShip)
    {
        host.sendFakeSystemMessage(SwgCuiShipStrings::ShipChoose::dont_own_a_ship().localize());
        closeThroughWorkspace();
    }
}

void SwgCuiShipChoose::addShipCompPage(ShipObject &ship)
{
    SwgCuiShipManagementHost &host = SwgCuiShipManagementHost::get();

    UIComposite *const newShipPage = dynamic_cast<UIComposite *>(m_sample->DuplicateObject());      // vtable +0x6C
    if (!newShipPage)
        return;
    newShipPage->SetVisible(true);                                                                  // vtable +0xB4

    // the 3D view of the ship
    CuiWidget3dObjectListViewer *const viewer = dynamic_cast<CuiWidget3dObjectListViewer *>(newShipPage->GetChild("viewer.viewer"));    // vtable +0x4C
    if (viewer)
    {
        viewer->setAlterObjects(false);
        viewer->clearObjects();
        viewer->addObject(&ship);
        viewer->setViewDirty(true);
        viewer->setCameraForceTarget(true);
        viewer->recomputeZoom();
        viewer->setCameraForceTarget(false);
        viewer->setRotateSpeed(0.2f);
    }

    // the name
    if (UIText *const title = textChild(newShipPage, "stats.title.name"))
    {
        title->SetPreLocalized(true);
        title->SetLocalText(ship.getLocalizedName());
    }

    // the condition
    if (UIText *const condition = textChild(newShipPage, "stats.condition.text"))
    {
        CuiDialogsUtil::clearText(*condition);
        condition->SetPreLocalized(true);
        Unicode::String conditionText;
        switch (ship.getShipLaunchable())
        {
        case ShipObject::SL_noReactor:
            conditionText = SwgCuiShipStrings::ShipChoose::condition_reactor_uninstalled().localize();
            break;
        case ShipObject::SL_reactorDisabled:
            conditionText = SwgCuiShipStrings::ShipChoose::condition_reactor_disabled().localize();
            break;
        case ShipObject::SL_noEngine:
            conditionText = SwgCuiShipStrings::ShipChoose::condition_engine_uninstalled().localize();
            break;
        case ShipObject::SL_engineDisabled:
            conditionText = SwgCuiShipStrings::ShipChoose::condition_engine_disabled().localize();
            break;
        case ShipObject::SL_damaged:
            conditionText = SwgCuiShipStrings::ShipChoose::condition_damaged().localize();
            break;
        case ShipObject::SL_pristine:
            conditionText = SwgCuiShipStrings::ShipChoose::condition_pristine().localize();
            break;
        default:                                                                                    // the demolished states: the text stays empty
            break;
        }
        condition->SetLocalText(conditionText);
    }

    s_shipCompPages[ship.getNetworkId()] = newShipPage;

    // the Select button
    const bool parkingCheck = !host.isAdmin() && !m_parkingDataReceived && host.getValidateShipParkingLocation();
    if (UIButton *const selectButton = dynamic_cast<UIButton *>(newShipPage->GetChild("stats.buttons.buttonSelect")))
    {
        registerMediatorObject(*selectButton, true);
        selectButton->SetProperty(s_shipNetworkIdProperty, Unicode::narrowToWide(ship.getNetworkId().getValueString()));    // vtable +0x2C
        if (parkingCheck)
            selectButton->SetEnabled(false);                                                        // the button waits for the parking data of the server
    }

    // the parking location text
    if (UIText *const parking = textChild(newShipPage, "stats.parking.text"))
    {
        parking->SetPreLocalized(true);
        if (!host.isAdmin())
        {
            if (!m_parkingDataReceived)
                parking->SetLocalText(SwgCuiShipStrings::ShipChoose::fetching().localize());
            else
                CuiDialogsUtil::clearText(*parking);
        }
        else
            parking->SetLocalText(SwgCuiShipStrings::ShipChoose::godparking().localize());
    }

    m_shipComp->AddChild(newShipPage);                                                              // vtable +0x40
    newShipPage->Link();                                                                            // vtable +0x68
}

void SwgCuiShipChoose::onShipParkingDataReceived(const ShipParkingDataReceived::Payload &payload)
{
    if (payload.empty())
        return;

    // the first entry is the terminal and where it is
    ShipParkingDataReceived::Payload::const_iterator i = payload.begin();
    if (i->first != s_terminal)
        return;
    const std::string terminalLocation = i->second;
    ++i;

    for (; i != payload.end(); ++i)
    {
        const std::map<NetworkId, UIComposite *>::const_iterator page = s_shipCompPages.find(i->first);
        if (page == s_shipCompPages.end() || !page->second)
            continue;
        UIButton *const select = dynamic_cast<UIButton *>(page->second->GetChild("stats.buttons.buttonSelect"));
        UIText *const parking = textChild(page->second, "stats.parking.text");
        if (!select || !parking)
            continue;

        if (i->second.empty() || i->second == terminalLocation)
        {
            // parked at this terminal
            parking->SetLocalText(SwgCuiShipStrings::ShipChoose::here().localize());
            select->SetEnabled(true);
            select->SetLocalText(SwgCuiShipStrings::ShipChoose::select().localize());
        }
        else
        {
            parking->SetLocalText(Unicode::narrowToWide(i->second));
            select->SetEnabled(false);
            select->SetLocalText(SwgCuiShipStrings::ShipChoose::not_parked_here().localize());
        }
    }
    m_parkingDataReceived = true;
}

const NetworkId &SwgCuiShipChoose::getTerminal() { return s_terminal; }
bool SwgCuiShipChoose::isClosing() { return s_closing; }
bool SwgCuiShipChoose::needsToBuildPages() { return s_needToBuildCompPages; }
const std::map<NetworkId, UIComposite *> &SwgCuiShipChoose::getShipCompPages() { return s_shipCompPages; }

void SwgCuiShipChoose::resetStateForTests()
{
    s_terminal = NetworkId::cms_invalid;
    s_closing = false;
    s_needToBuildCompPages = true;
    s_shipCompPages.clear();
}
