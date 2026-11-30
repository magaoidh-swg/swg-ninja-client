// SwgCuiWeaponGroupAssignment.cpp -- see SwgCuiWeaponGroupAssignment.h.
#include "SwgCuiWeaponGroupAssignment.h"

#include "ClientObject.h"
#include "CuiDialogsUtil.h"
#include "CuiManager.h"
#include "NetworkIdManager.h"
#include "ObjectAttributeManager.h"
#include "ShipChassisSlotType.h"
#include "ShipComponentData.h"
#include "ShipObject.h"
#include "ShipWeaponGroup.h"
#include "ShipWeaponGroupManager.h"
#include "ShipWeaponGroupsForShip.h"
#include "SwgCuiShipManagementHost.h"
#include "SwgCuiShipStrings.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIList.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UnicodeUtils.h"
#include "UtilityDiag.h"

#include <cstdio>
#include <string>

namespace
{
    const UILowerString s_weaponIndexProperty("weaponindex");
    const Unicode::String s_highlight = Unicode::narrowToWide(std::string("\\#pcontrast1 "));   // the colour code of a weapon that can be added to the group

    // the weapon index a row carries ("weaponindex"); false without a row or without the property
    bool getWeaponIndexOfRow(const UIList &list, long row, int &weaponIndex)
    {
        const UIData *const data = list.GetDataAtRow(row);
        return data && data->GetPropertyInteger(s_weaponIndexProperty, weaponIndex);
    }
}

const char *const SwgCuiWeaponGroupAssignment::MediatorName = "WS_WeaponGroupAssignment";
const char *const SwgCuiWeaponGroupAssignment::PagePath = "/space.weapongroupassignment";
const char *const SwgCuiWeaponGroupAssignment::WeaponIndexProperty = "weaponindex";

SwgCuiWeaponGroupAssignment::SwgCuiWeaponGroupAssignment(UIPage &page)
: UIEventCallback(),
  CuiMediator("SwgCuiWeaponGroupAssignment", page),                                                 // on this + 4 (name)
  m_weaponGroupList(nullptr),
  m_allWeaponsList(nullptr),
  m_weaponsInSelectedGroupList(nullptr),
  m_addButton(nullptr),
  m_removeButton(nullptr),
  m_shipId(NetworkId::cms_invalid),
  m_selectedGroup(0),
  m_callback(new MessageDispatch::Callback),
  m_textAttribsTop(nullptr),
  m_textAttribsBottom(nullptr)
{
    getCodeDataObject(TUIList, m_weaponGroupList, "leftlist", false);
    m_weaponGroupList->Clear();
    registerMediatorObject(*m_weaponGroupList, true);

    getCodeDataObject(TUIList, m_allWeaponsList, "toplist", false);
    m_allWeaponsList->Clear();
    registerMediatorObject(*m_allWeaponsList, true);

    getCodeDataObject(TUIList, m_weaponsInSelectedGroupList, "bottomlist", false);
    m_weaponsInSelectedGroupList->Clear();
    registerMediatorObject(*m_weaponsInSelectedGroupList, true);

    getCodeDataObject(TUIButton, m_addButton, "addbutton", false);
    registerMediatorObject(*m_addButton, true);
    getCodeDataObject(TUIButton, m_removeButton, "removebutton", false);
    registerMediatorObject(*m_removeButton, true);

    getCodeDataObject(TUIText, m_textAttribsTop, "topTextAttribs", false);
    getCodeDataObject(TUIText, m_textAttribsBottom, "bottomTextAttribs", false);

    setState(MS_closeable);
    setState(MS_closeDeactivates);

    m_textAttribsTop->SetPreLocalized(true);
    m_textAttribsBottom->SetPreLocalized(true);
}

SwgCuiWeaponGroupAssignment::~SwgCuiWeaponGroupAssignment()
{
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiWeaponGroupAssignment::performActivate()
{
    CuiMediator::performActivate();
    CuiManager::requestPointer(true);

    const ShipObject *const ship = SwgCuiShipManagementHost::get().getPlayerPilotedShip();
    if (ship)
        m_shipId = ship->getNetworkId();

    initializeUi();
    m_callback->connect(*this, &SwgCuiWeaponGroupAssignment::onWeaponGroupsResetForShip, static_cast<ShipWeaponGroupManager::Messages::WeaponGroupsResetForShip *>(nullptr));
}

void SwgCuiWeaponGroupAssignment::performDeactivate()
{
    CuiMediator::performDeactivate();
    CuiManager::requestPointer(false);
    m_callback->disconnect(*this, &SwgCuiWeaponGroupAssignment::onWeaponGroupsResetForShip, static_cast<ShipWeaponGroupManager::Messages::WeaponGroupsResetForShip *>(nullptr));
}

void SwgCuiWeaponGroupAssignment::initializeUi()
{
    m_allWeaponsList->Clear();
    m_weaponsInSelectedGroupList->Clear();
    CuiDialogsUtil::clearText(*m_textAttribsTop);
    CuiDialogsUtil::clearText(*m_textAttribsBottom);

    if (!m_shipId.isValid())
    {
        m_weaponGroupList->Clear();
        return;
    }

    initializeGroupListUi();
    updateWeaponDescriptions();
}

void SwgCuiWeaponGroupAssignment::initializeGroupListUi()
{
    long selectedRow = m_weaponGroupList->GetLastSelectedRow();
    if (selectedRow < 0)
        selectedRow = 0;

    m_weaponGroupList->Clear();
    if (!m_shipId.isValid())
        return;

    const ShipWeaponGroupsForShip &weaponGroups = ShipWeaponGroupManager::getShipWeaponGroupsForShip(m_shipId);
    for (int i = 0; i < weaponGroups.getGroupCount(); ++i)
    {
        const Unicode::String pre = SwgCuiShipStrings::SpaceHud::weapon_group().localize();
        char buffer[256];
        std::snprintf(buffer, sizeof(buffer) - 1, "%d", i + 1);                                     // the groups are numbered from 1 in the window
        buffer[sizeof(buffer) - 1] = '\0';

        Unicode::String suffix;
        const ShipWeaponGroup &group = weaponGroups.getGroup(i);
        if (group.isEmpty())
            suffix = SwgCuiShipStrings::WeaponGroupAssignment::suffix_empty().localize();
        else if (group.hasMissiles())
            suffix = SwgCuiShipStrings::WeaponGroupAssignment::suffix_missile().localize();
        else if (group.hasCountermeasures())
            suffix = SwgCuiShipStrings::WeaponGroupAssignment::suffix_countermeasure().localize();
        else
            suffix = SwgCuiShipStrings::WeaponGroupAssignment::suffix_projectile().localize();

        const Unicode::String text = pre + Unicode::narrowToWide(std::string(buffer)) + suffix;
        m_weaponGroupList->AddRow(text, Unicode::wideToNarrow(text));
    }

    m_weaponGroupList->SelectRow(selectedRow);
    setSelectedWeaponGroup(static_cast<int>(m_weaponGroupList->GetLastSelectedRow()));
}

void SwgCuiWeaponGroupAssignment::OnGenericSelectionChanged(UIWidget *context)
{
    if (context == m_weaponGroupList)
    {
        setSelectedWeaponGroup(static_cast<int>(m_weaponGroupList->GetLastSelectedRow()));
        return;
    }

    bool addEnabled;
    if (context == m_allWeaponsList)
        addEnabled = true;
    else if (context == m_weaponsInSelectedGroupList)
        addEnabled = false;
    else
        return;

    m_addButton->SetEnabled(addEnabled);
    m_removeButton->SetEnabled(!addEnabled);
    updateWeaponDescriptions();
}

// a double click on a weapon list presses the button next to it; false = the message is handled
bool SwgCuiWeaponGroupAssignment::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (msg.Type == UIMessage::LeftMouseDoubleClick)
    {
        if (context == m_allWeaponsList)
        {
            m_addButton->Press();
            return false;
        }
        if (context == m_weaponsInSelectedGroupList)
        {
            m_removeButton->Press();
            return false;
        }
    }
    return true;
}

void SwgCuiWeaponGroupAssignment::OnButtonPressed(UIWidget *context)
{
    if (!m_shipId.isValid())
        return;

    if (context == m_addButton)
    {
        int weaponIndex = 0;
        if (!getWeaponIndexOfRow(*m_allWeaponsList, m_allWeaponsList->GetLastSelectedRow(), weaponIndex))
            return;

        ShipObject *const ship = getShipObject();
        if (!ship)
        {
            UtilityDiag::warning("Invalid ship [%s] in SwgCuiWeaponGroupAssignment::OnButtonPressed", m_shipId.getValueString().c_str());
            return;
        }

        const bool isMissile = ship->isMissile(weaponIndex);
        const bool isCountermeasure = ship->isCountermeasure(weaponIndex);
        ShipWeaponGroup &group = ShipWeaponGroupManager::getShipWeaponGroupsForShip(m_shipId).getGroup(m_selectedGroup);
        if (!group.canWeaponAdd(isMissile, isCountermeasure))
            return;
        group.addWeapon(weaponIndex, isMissile, isCountermeasure);
    }
    else if (context == m_removeButton)
    {
        int weaponIndex = 0;
        if (!getWeaponIndexOfRow(*m_weaponsInSelectedGroupList, m_weaponsInSelectedGroupList->GetLastSelectedRow(), weaponIndex))
            return;
        ShipWeaponGroupManager::getShipWeaponGroupsForShip(m_shipId).getGroup(m_selectedGroup).removeWeapon(weaponIndex);
    }
    else
        return;

    initializeGroupListUi();
}

void SwgCuiWeaponGroupAssignment::setSelectedWeaponGroup(int groupNumber)
{
    m_allWeaponsList->Clear();
    m_weaponsInSelectedGroupList->Clear();

    if (!m_shipId.isValid() || groupNumber < 0)
        return;

    const ShipWeaponGroupsForShip &weaponGroups = ShipWeaponGroupManager::getShipWeaponGroupsForShip(m_shipId);
    ShipObject *const ship = getShipObject();
    if (!ship)
        return;

    const ShipWeaponGroup &group = weaponGroups.getGroup(groupNumber);
    // the 100 weapon slots (chassis slots 0x0C .. 0x6F); the weapon index is the slot minus the first weapon slot
    int weaponIndex = 0;
    for (int slot = ShipChassisSlotType::SCST_weapon_first; slot <= ShipChassisSlotType::SCST_weapon_last; ++slot, ++weaponIndex)
    {
        if (!ship->isSlotInstalled(slot))
            continue;

        // (the original also builds StringId("ship_slot_n", getNameFromType(slot)) here and never reads it)
        char buffer[16];
        std::snprintf(buffer, sizeof(buffer), "%d", weaponIndex);
        char prefix[1024];
        std::snprintf(prefix, sizeof(prefix), "(%d)\\>032 ", weaponIndex + 1);

        const Unicode::String weaponName = ship->getComponentName(slot);
        const bool isMissile = ship->isMissile(weaponIndex);
        const bool isCountermeasure = ship->isCountermeasure(weaponIndex);
        const Unicode::String display = (group.canWeaponAdd(isMissile, isCountermeasure) ? s_highlight : Unicode::String()) + Unicode::narrowToWide(std::string(prefix)) + weaponName;

        UIList *const target = group.hasWeapon(weaponIndex) ? m_weaponsInSelectedGroupList : m_allWeaponsList;
        target->AddRow(display, Unicode::wideToNarrow(weaponName));
        if (UIData *const data = target->GetDataAtRow(target->GetRowCount() - 1))
            data->SetProperty(s_weaponIndexProperty, Unicode::narrowToWide(std::string(buffer)));
    }
    m_selectedGroup = groupNumber;
}

void SwgCuiWeaponGroupAssignment::onWeaponGroupsResetForShip(const NetworkId &shipId)
{
    if (m_shipId == shipId)
        initializeUi();
}

void SwgCuiWeaponGroupAssignment::updateWeaponDescriptions()
{
    CuiDialogsUtil::clearText(*m_textAttribsTop);
    CuiDialogsUtil::clearText(*m_textAttribsBottom);

    ShipObject *const ship = getShipObject();
    if (!ship)
        return;

    // the weapon selected in the top list
    {
        int weaponIndex = 0;
        if (getWeaponIndexOfRow(*m_allWeaponsList, m_allWeaponsList->GetLastSelectedRow(), weaponIndex))
        {
            ShipComponentData *const componentData = ship->createShipComponentData(ShipChassisSlotType::SCST_weapon_first + weaponIndex);
            if (componentData)
            {
                ShipComponentData::AttributeVector attributes;
                componentData->getAttributes(attributes);                                           // vtable +0x18
                delete componentData;
                Unicode::String text;
                ObjectAttributeManager::formatAttributes(attributes, text, false);
                m_textAttribsTop->SetLocalText(text);
            }
        }
    }

    // the weapon selected in the bottom list: the original takes the DATA of the row from the TOP list (uses +0x8C with the selection of +0x90), a defect kept as it is
    {
        int weaponIndex = 0;
        if (getWeaponIndexOfRow(*m_allWeaponsList, m_weaponsInSelectedGroupList->GetLastSelectedRow(), weaponIndex))
        {
            ShipComponentData *const componentData = ship->createShipComponentData(ShipChassisSlotType::SCST_weapon_first + weaponIndex);
            if (componentData)
            {
                ShipComponentData::AttributeVector attributes;
                componentData->getAttributes(attributes);
                delete componentData;
                Unicode::String text;
                ObjectAttributeManager::formatAttributes(attributes, text, false);
                m_textAttribsBottom->SetLocalText(text);
            }
        }
    }
}

ShipObject *SwgCuiWeaponGroupAssignment::getShipObject() const
{
    Object *const object = NetworkIdManager::getObjectById(m_shipId);
    ClientObject *const clientObject = object ? object->asClientObject() : nullptr;                 // vtable +0x44
    return clientObject ? clientObject->asShipObject() : nullptr;                                   // vtable +0x78
}
