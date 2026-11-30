// SwgCuiShipComponentManagement.cpp -- see SwgCuiShipComponentManagement.h.
#include "SwgCuiShipComponentManagement.h"

#include "Container.h"
#include "ContainerInterface.h"
#include "CreatureObject.h"
#include "CuiDialogsUtil.h"
#include "CuiManager.h"
#include "CuiWidget3dObjectListViewer.h"
#include "Fatal.h"
#include "GroundRadarCrtFormat.h"
#include "NetworkIdManager.h"
#include "ObjectAttributeManager.h"
#include "ObjectTemplateList.h"
#include "ShipChassis.h"
#include "ShipChassisSlot.h"
#include "ShipComponentData.h"
#include "ShipComponentDescriptor.h"
#include "SwgCuiShipManagementHost.h"
#include "SwgCuiShipManagementTypes.h"
#include "SwgCuiShipStrings.h"
#include "TangibleObject.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIDataSourceContainer.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITreeView.h"
#include "UITreeView_DataNode.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <list>

namespace
{
    namespace S = SwgCuiShipStrings;
    namespace T = SwgCuiShipManagementTypes;

    ShipChassisSlotType::Type s_currentSlot = ShipChassisSlotType::SCST_num_types;
    bool s_currentSlotIsDroid = false;
    NetworkId s_currentComponent;
    NetworkId s_terminal;
    bool s_energyUsageDirty = false;
    float s_currentEnergyUsage = 0.0f;
    bool s_badShipSet = false;
    bool s_rebuildingTree = false;
    std::vector<const UIDataSourceContainer *> s_nodesToIgnore;

    const long cms_treeViewBadRow = -1;
    const std::string cms_installed("installed");
    const std::string cms_massAttribName("ship_component.ship_component_mass");
    const std::string cms_missileLauncherCompatability("wpn_1 ");                      // includes the trailing space of getCompatibilityString
    const std::string cms_countermeasureLauncherCompatability("cms_0 ");
    const std::string cms_ammunitionSlotName("ammunition");
    const std::string cms_countermeasurePacksSlotName("countermeasurepacks");
    const std::string cms_droidSlotName("droid");
    const std::string cms_installCommandName("installShipComponent");
    const std::string cms_uninstallCommandName("uninstallShipComponent");
    const std::string cms_repairCommandName("repairShipComponentInSlot");
    const std::string cms_loadItemOntoSlotCommandName("insertItemIntoShipComponentSlot");
    const std::string cms_associateDroidCommandName("associateDroidControlDeviceWithShip");
    const std::string cms_shipComponentAttributePre("ship_component.");

    const int cms_numNewbieShips = 3;
    const char *const cms_newbieShips[cms_numNewbieShips] = { "object/ship/player/shared_player_basic_tiefighter.iff", "object/ship/player/shared_player_basic_hutt_light.iff",
                                                              "object/ship/player/shared_player_basic_z95.iff" };
    const int cms_numNonCombatShips = 1;
    const char *const cms_noncombatShips[cms_numNonCombatShips] = { "object/ship/player/shared_player_sorosuub_space_yacht.iff" };

    const UILowerString s_slotNameProperty("SlotName");

    // the std::sprintf of the 2005 CRT: "%.<n>f"
    std::string crtFixed(float value, int decimals) { return GroundRadarCrtFormat::fixed(static_cast<double>(value), decimals); }

    // "<a> <b>" and friends of the _snprintf(buf, 255, ...) calls: the buffer holds 255 characters
    std::string clip(std::string text)
    {
        if (text.size() > 255)
            text.resize(255);
        return text;
    }

    std::string slotNumber(ShipChassisSlotType::Type slot)
    {
        char buffer[34];
        std::snprintf(buffer, sizeof(buffer), "%d", static_cast<int>(slot));
        return buffer;
    }

}

const char *const SwgCuiShipComponentManagement::MediatorName = "WS_ShipComponentManagement";
const char *const SwgCuiShipComponentManagement::PagePath = "/space.shipcomponents";
const char *const SwgCuiShipComponentManagement::SlotNameProperty = "SlotName";
const float SwgCuiShipComponentManagement::UpdateSeconds = 0.25f;
const float SwgCuiShipComponentManagement::MaxRangeFromTerminal = 16.0f;

SwgCuiShipComponentManagement::SwgCuiShipComponentManagement(UIPage &page)
: CuiMediator("SwgCuiShipComponentManagement", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_ship(),
  m_shipViewer(nullptr),
  m_tree(nullptr),
  m_timer(0.0f),
  m_selectedComponentText(nullptr),
  m_installedComponentText(nullptr),
  m_selectedComponentName(nullptr),
  m_installedComponentName(nullptr),
  m_loadButton(nullptr),
  m_unloadButton(nullptr),
  m_repairButton(nullptr),
  m_repairChassisButton(nullptr),
  m_massText(nullptr),
  m_powerText(nullptr),
  m_energyText(nullptr),
  m_chassisText(nullptr),
  m_notCertifiedForShipText(nullptr),
  m_closeButton(nullptr),
  m_pageNotNearTerminal(nullptr)
{
    UIWidget *viewerWidget = nullptr;
    getCodeDataObject(TUIWidget, viewerWidget, "shipviewer", false);
    m_shipViewer = dynamic_cast<CuiWidget3dObjectListViewer *>(viewerWidget);
    if (!m_shipViewer)
        Fatal("SwgCuiShipComponentManagement: the CodeData object 'shipviewer' is not a CuiWidget3dObjectListViewer");
    m_shipViewer->setAlterObjects(false);

    getCodeDataObject(TUITreeView, m_tree, "treeinventory", false);
    m_tree->ClearData();
    s_nodesToIgnore.clear();

    getCodeDataObject(TUIText, m_installedComponentText, "installedobjecttext", false);
    CuiDialogsUtil::clearText(*m_installedComponentText);
    getCodeDataObject(TUIText, m_selectedComponentText, "selectedobjecttext", false);
    CuiDialogsUtil::clearText(*m_selectedComponentText);
    getCodeDataObject(TUIText, m_selectedComponentName, "selectedcomponentname", false);
    CuiDialogsUtil::clearText(*m_selectedComponentName);
    getCodeDataObject(TUIText, m_installedComponentName, "installedcomponentname", false);
    CuiDialogsUtil::clearText(*m_installedComponentName);

    getCodeDataObject(TUIButton, m_loadButton, "buttonload", false);
    registerMediatorObject(*m_loadButton, true);
    getCodeDataObject(TUIButton, m_unloadButton, "buttonunload", false);
    registerMediatorObject(*m_unloadButton, true);
    getCodeDataObject(TUIButton, m_repairButton, "buttonrepair", false);
    registerMediatorObject(*m_repairButton, true);
    getCodeDataObject(TUIButton, m_repairChassisButton, "buttonrepairchassis", false);
    registerMediatorObject(*m_repairChassisButton, true);
    m_repairChassisButton->SetVisible(false);

    getCodeDataObject(TUIText, m_massText, "masstext", false);
    CuiDialogsUtil::clearText(*m_massText);
    getCodeDataObject(TUIText, m_powerText, "powertext", false);
    CuiDialogsUtil::clearText(*m_powerText);
    getCodeDataObject(TUIText, m_energyText, "energytext", false);
    CuiDialogsUtil::clearText(*m_energyText);
    getCodeDataObject(TUIText, m_chassisText, "chassistext", false);
    CuiDialogsUtil::clearText(*m_chassisText);
    getCodeDataObject(TUIText, m_notCertifiedForShipText, "notcertifiedforshiptext", false);
    m_notCertifiedForShipText->SetVisible(false);

    getCodeDataObject(TUIButton, m_closeButton, "buttonDone", false);
    registerMediatorObject(*m_closeButton, true);

    getCodeDataObject(TUIPage, m_pageNotNearTerminal, "pageNotNearTerminal", false);
    m_pageNotNearTerminal->SetVisible(false);
    if (UIBaseObject *const parent = m_pageNotNearTerminal->GetParent())
        parent->Link();                                                                             // vtable +0x68

    clearUI();
    setState(MS_closeable);
}

// the original does not disconnect the callbacks here (performDeactivate did); the pointers are cleared
SwgCuiShipComponentManagement::~SwgCuiShipComponentManagement()
{
    m_ship = static_cast<ShipObject *>(nullptr);
    m_shipViewer = nullptr;
    m_installedComponentText = nullptr;
    m_selectedComponentText = nullptr;
    m_selectedComponentName = nullptr;
    m_installedComponentName = nullptr;
    m_loadButton = nullptr;
    m_unloadButton = nullptr;
    m_repairButton = nullptr;
    m_massText = nullptr;
    m_powerText = nullptr;
    m_energyText = nullptr;
    m_chassisText = nullptr;
    m_closeButton = nullptr;
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiShipComponentManagement::performActivate()
{
    if (s_badShipSet)                                                                               // a ship that was refused leaves the page closed
        deactivate();

    CuiManager::requestPointer(true);
    m_shipViewer->setPaused(false);
    m_tree->AddCallback(this);
    populateUI();
    setIsUpdating(true);
    m_loadButton->SetEnabled(false);
    m_unloadButton->SetEnabled(false);

    m_callback->connect(*this, &SwgCuiShipComponentManagement::onComponentsChanged, static_cast<ShipObject::Messages::ComponentsChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiShipComponentManagement::onDroidPcdChanged, static_cast<ShipObject::Messages::DroidPcdChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiShipComponentManagement::onObjectAddedToContainer, static_cast<ClientObject::Messages::AddedToContainer *>(nullptr));
    m_callback->connect(*this, &SwgCuiShipComponentManagement::onObjectRemovedFromContainer, static_cast<ClientObject::Messages::RemovedFromContainer *>(nullptr));
}

void SwgCuiShipComponentManagement::performDeactivate()
{
    clearUI();
    m_callback->disconnect(*this, &SwgCuiShipComponentManagement::onComponentsChanged, static_cast<ShipObject::Messages::ComponentsChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiShipComponentManagement::onDroidPcdChanged, static_cast<ShipObject::Messages::DroidPcdChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiShipComponentManagement::onObjectAddedToContainer, static_cast<ClientObject::Messages::AddedToContainer *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiShipComponentManagement::onObjectRemovedFromContainer, static_cast<ClientObject::Messages::RemovedFromContainer *>(nullptr));
    setIsUpdating(false);
    m_tree->RemoveCallback(this);
    m_shipViewer->setPaused(true);
    CuiManager::requestPointer(false);
}

void SwgCuiShipComponentManagement::OnGenericSelectionChanged(UIWidget *context)
{
    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return;
    m_loadButton->SetEnabled(false);
    m_unloadButton->SetEnabled(false);

    if (context == m_tree)
    {
        bool currentSlotSet = false;
        const long row = m_tree->GetLastSelectedRow();
        UIDataSourceContainer *const dsc = (row != cms_treeViewBadRow) ? m_tree->GetDataSourceContainerAtRow(row) : nullptr;
        if (dsc)
        {
            // the node's name is a network id (an uninstalled component), "installed", or a slot name
            const std::string name = dsc->GetName();
            const NetworkId nid(name);
            if (nid.isValid())
            {
                updateSelectedComponent(nid);
                m_loadButton->SetEnabled(true);
                UIDataSourceContainer *const parentDsc = dynamic_cast<UIDataSourceContainer *>(dsc->GetParent());
                if (parentDsc)
                {
                    const std::string parentName = parentDsc->GetName();
                    if (isADroidControlDevice(nid))
                    {
                        m_loadButton->SetEnabled(true);
                        if (ship->getInstalledDroidControlDevice().isValid())
                            m_unloadButton->SetEnabled(true);
                        updateInstalledComponent(ship->getInstalledDroidControlDevice());
                        s_currentSlot = ShipChassisSlotType::SCST_num_types;
                        s_currentSlotIsDroid = true;
                        currentSlotSet = true;
                    }
                    else
                    {
                        const ShipChassisSlotType::Type slot = ShipChassisSlotType::getTypeFromName(parentName);
                        if (slot != ShipChassisSlotType::SCST_num_types)
                        {
                            updateInstalledComponent(slot);
                            if (ship->isSlotInstalled(slot))
                                m_unloadButton->SetEnabled(true);
                            s_currentSlot = slot;
                            s_currentSlotIsDroid = false;
                            currentSlotSet = true;
                        }
                    }
                }
            }
            else if (name == cms_installed)
            {
                updateSelectedComponent(nid);
                UIDataSourceContainer *const parentDsc = dynamic_cast<UIDataSourceContainer *>(dsc->GetParent());
                if (parentDsc)
                {
                    const ShipChassisSlotType::Type slot = ShipChassisSlotType::getTypeFromName(parentDsc->GetName());
                    if (slot != ShipChassisSlotType::SCST_num_types)
                    {
                        updateInstalledComponent(slot);
                        updateSelectedComponent(NetworkId::cms_invalid);
                        s_currentSlot = slot;
                        s_currentSlotIsDroid = false;
                        currentSlotSet = true;
                        m_unloadButton->SetEnabled(true);
                    }
                }
            }
            else
            {
                // a base slot node
                const ShipChassisSlotType::Type slot = ShipChassisSlotType::getTypeFromName(name);
                if (slot != ShipChassisSlotType::SCST_num_types)
                {
                    updateInstalledComponent(slot);
                    if (ship->isSlotInstalled(slot))
                        m_unloadButton->SetEnabled(true);
                    updateSelectedComponent(NetworkId::cms_invalid);
                    s_currentSlot = slot;
                    s_currentSlotIsDroid = false;
                    currentSlotSet = true;
                }
                if (name == cms_droidSlotName)
                {
                    if (ship->getInstalledDroidControlDevice().isValid())
                        m_unloadButton->SetEnabled(true);
                    s_currentSlot = ShipChassisSlotType::SCST_num_types;
                    s_currentSlotIsDroid = true;                                                    // (reset below: currentSlotSet stays false, like the original)
                }
            }
        }
        if (!currentSlotSet)
        {
            s_currentSlot = ShipChassisSlotType::SCST_num_types;
            s_currentSlotIsDroid = false;
        }
    }

    if (!canModifyShip())
    {
        m_loadButton->SetEnabled(false);
        m_unloadButton->SetEnabled(false);
    }
}

void SwgCuiShipComponentManagement::OnButtonPressed(UIWidget *context)
{
    if (context == m_closeButton)
        closeThroughWorkspace();                                                                    // no return: the original falls through the tests below

    if (context == m_loadButton)
    {
        installSelectedComponent();
        return;
    }

    if (context == m_unloadButton)
    {
        bool isADroid = false;
        const long row = m_tree->GetLastSelectedRow();
        if (row != cms_treeViewBadRow)
        {
            UIDataSourceContainer *const componentDsc = m_tree->GetDataSourceContainerAtRow(row);
            if (componentDsc && dynamic_cast<UIDataSourceContainer *>(componentDsc->GetParent()))
            {
                const NetworkId objectId(componentDsc->GetName());
                if (isADroidControlDevice(objectId))
                {
                    associateDroidWithShip(NetworkId::cms_invalid);
                    isADroid = true;
                }
            }
        }
        if (!isADroid)
            uninstallSlot(s_currentSlot);
        return;
    }

    ShipChassisSlotType::Type slot;
    if (context == m_repairButton)
    {
        slot = s_currentSlot;
        if (slot == ShipChassisSlotType::SCST_num_types)
            return;
    }
    else if (context == m_repairChassisButton)
        slot = ShipChassisSlotType::SCST_num_types;
    else
        return;
    repairSlot(slot);
}

// a double click on the tree installs the selected component
bool SwgCuiShipComponentManagement::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (msg.Type == UIMessage::LeftMouseDoubleClick && context == m_tree)
    {
        if (m_tree->GetLastSelectedRow() != cms_treeViewBadRow && canModifyShip())
            installSelectedComponent();
    }
    return true;
}

void SwgCuiShipComponentManagement::OnTreeRowExpansionToggled(UIWidget *context, int row)
{
    if (context == m_tree)
        if (UIDataSourceContainer *const dsrc = m_tree->GetDataSourceContainerAtRow(row))
            rebuildTreeShipSlot(*dsrc);
}

// "repairShipComponentInSlot" "<ship id> <slot number>"
void SwgCuiShipComponentManagement::repairSlot(ShipChassisSlotType::Type slotType) const
{
    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return;
    SwgCuiShipManagementHost::get().enqueueCommand(cms_repairCommandName, getCommandTableTarget(),
                                                   Unicode::narrowToWide(clip(ship->getNetworkId().getValueString() + " " + slotNumber(slotType))));
}

// "uninstallShipComponent" "<ship id> <slot number>"
void SwgCuiShipComponentManagement::uninstallSlot(ShipChassisSlotType::Type slot) const
{
    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return;
    SwgCuiShipManagementHost::get().enqueueCommand(cms_uninstallCommandName, getCommandTableTarget(),
                                                   Unicode::narrowToWide(clip(ship->getNetworkId().getValueString() + " " + slotNumber(slot))));
}

void SwgCuiShipComponentManagement::installSelectedComponent()
{
    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return;

    const long row = m_tree->GetLastSelectedRow();
    if (row == cms_treeViewBadRow)
        return;
    UIDataSourceContainer *const componentDsc = m_tree->GetDataSourceContainerAtRow(row);
    if (!componentDsc)
        return;
    if (std::find(s_nodesToIgnore.begin(), s_nodesToIgnore.end(), componentDsc) != s_nodesToIgnore.end())
        return;
    UIDataSourceContainer *const slotDsc = dynamic_cast<UIDataSourceContainer *>(componentDsc->GetParent());
    if (!slotDsc)
        return;

    UIString slotNameWide;
    slotDsc->GetProperty(s_slotNameProperty, slotNameWide);                                         // vtable +0x34
    const ShipChassisSlotType::Type slotType = ShipChassisSlotType::getTypeFromName(Unicode::wideToNarrow(slotNameWide));
    const NetworkId objectId(componentDsc->GetName());
    SwgCuiShipManagementHost &host = SwgCuiShipManagementHost::get();

    if (isADroidControlDevice(objectId))
    {
        associateDroidWithShip(objectId);
        return;
    }
    if (isAMissilePack(objectId) || isACountermeasurePack(objectId))
    {
        loadConsumablePack(objectId, slotType);
        return;
    }

    // would the ship become too heavy?
    ObjectAttributeManager::AttributeVector attributes;
    if (ObjectAttributeManager::getAttributes(objectId, attributes, false, true))
    {
        Unicode::String massText;
        for (ObjectAttributeManager::AttributeVector::const_iterator i = attributes.begin(); i != attributes.end(); ++i)
            if (i->first == cms_massAttribName)
            {
                massText = i->second;
                break;
            }
        float componentMass = 0.0f;
        if (std::sscanf(Unicode::wideToNarrow(massText).c_str(), "%f", &componentMass) == 1)
        {
            const float currentMass = ship->getChassisComponentMassCurrent();
            const float existingMass = ship->getComponentMass(slotType);
            const float newMass = (currentMass + componentMass) - existingMass;
            if (newMass > ship->getChassisComponentMassMaximum())
            {
                host.createInfoBox(S::ShipComponents::err_too_heavy().localize());
                return;
            }
        }
    }

    // certification of the player for the component
    Object *const object = NetworkIdManager::getObjectById(objectId);
    ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
    TangibleObject *const tangible = clientObject ? clientObject->asTangibleObject() : nullptr;      // vtable +0x6C
    if (tangible && !host.hasCertificationsForItem(*tangible))                                      // on Game::getPlayerCreature
    {
        host.createInfoBox(S::ShipComponents::err_component_not_certified().localize());
        return;
    }

    // out with the old, in with the new
    if (ship->isSlotInstalled(slotType))
        uninstallSlot(slotType);

    // "installShipComponent" "<ship id> <slot number> <component id>"
    host.enqueueCommand(cms_installCommandName, getCommandTableTarget(),
                        Unicode::narrowToWide(clip(ship->getNetworkId().getValueString() + " " + slotNumber(slotType) + " " + componentDsc->GetName())));
}

void SwgCuiShipComponentManagement::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    m_timer += deltaTimeSecs;
    if (UpdateSeconds <= m_timer)
    {
        m_timer = 0.0f;
        updateCurrentSelectedAndInstalledSlots();
        updateBaseShipInformation();
        m_tree->SetDataSourceContainer(m_tree->GetDataSourceContainer());
    }
}

void SwgCuiShipComponentManagement::updateCurrentSelectedAndInstalledSlots()
{
    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return;
    updateSelectedComponent(s_currentComponent);
    if (!s_currentSlotIsDroid)
        updateInstalledComponent(s_currentSlot);
    else
        updateInstalledComponent(ship->getInstalledDroidControlDevice());
}

void SwgCuiShipComponentManagement::rebuildOpenTreeBranches()
{
    if (!m_ship.getPointer())
        return;
    UIDataSourceContainer *const baseContainer = m_tree->GetDataSourceContainer();
    if (!baseContainer)
        return;
    UIBaseObject::UIObjectList children;
    baseContainer->GetChildren(children);                                                           // vtable +0x50
    for (UIBaseObject::UIObjectList::iterator i = children.begin(); i != children.end(); ++i)
    {
        UIDataSourceContainer *const child = dynamic_cast<UIDataSourceContainer *>(*i);
        if (!child)
            continue;
        int row = static_cast<int>(cms_treeViewBadRow);
        UITreeView::DataNode *const dataNode = m_tree->FindDataNodeByDataSource(*child, row);
        if (dataNode && dataNode->expanded)
            rebuildTreeShipSlot(*child);
    }
}

void SwgCuiShipComponentManagement::rebuildTreeShipSlot(UIDataSourceContainer &slotBaseContainer)
{
    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return;

    const std::string &name = slotBaseContainer.GetName();
    const ShipChassisSlotType::Type slotType = ShipChassisSlotType::getTypeFromName(name);
    if (slotType == ShipChassisSlotType::SCST_num_types)
    {
        if (name == cms_droidSlotName)
        {
            slotBaseContainer.Clear();                                                              // vtable +0x74
            addDroidSlot(slotBaseContainer);
        }
        return;
    }

    slotBaseContainer.Clear();
    if (ship->isSlotInstalled(slotType))
        addInstalledShipComponentToTree(slotBaseContainer, ship->getComponentName(slotType), name);

    const ShipChassis *const chassis = ShipChassis::findShipChassisByCrc(ship->getChassisType());
    if (!chassis)
        return;
    const ShipChassisSlot *const slot = chassis->getSlot(slotType);
    if (!slot)
        return;

    addInventoryComponentsForSlotToTreeView(*slot, slotBaseContainer);

    int row = static_cast<int>(cms_treeViewBadRow);
    const std::string compatibility = slot->getCompatibilityString();
    if (compatibility == cms_missileLauncherCompatability)
    {
        UIDataSourceContainer &ammunition = addTreeItem(slotBaseContainer, cms_ammunitionSlotName, S::ShipComponents::ammunition().localize(), name);
        s_nodesToIgnore.push_back(&ammunition);
        addMissileAmmunitionToSlot(ammunition, slotType);
        if (UITreeView::DataNode *const node = m_tree->FindDataNodeByDataSource(ammunition, row))
            node->expanded = true;
    }
    else if (compatibility == cms_countermeasureLauncherCompatability)
    {
        UIDataSourceContainer &packs = addTreeItem(slotBaseContainer, cms_countermeasurePacksSlotName, S::ShipComponents::countermeasurepacks().localize(), name);
        s_nodesToIgnore.push_back(&packs);
        addCountermeasurePacksToSlot(packs, slotType);
        if (UITreeView::DataNode *const node = m_tree->FindDataNodeByDataSource(packs, row))
            node->expanded = true;
    }
}

void SwgCuiShipComponentManagement::rebuildTree()
{
    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return;

    m_tree->ClearData();
    s_nodesToIgnore.clear();

    UIDataSourceContainer *const container = m_tree->GetDataSourceContainer();
    if (!container)
        return;

    s_rebuildingTree = true;
    container->Attach(&getPage());                                                                  // vtable +0x10: kept alive while the tree lets go of it
    m_tree->SetDataSourceContainer(nullptr);                                                        // detached for speed

    const ShipChassis *const chassis = ShipChassis::findShipChassisByCrc(ship->getChassisType());
    if (chassis)
    {
        const ShipChassis::SlotVector &slots = chassis->getSlots();
        for (ShipChassis::SlotVector::const_iterator i = slots.begin(); i != slots.end(); ++i)
        {
            const ShipChassisSlot &slot = *i;
            const std::string &name = ShipChassisSlotType::getNameFromType(slot.getSlotType());
            UIDataSourceContainer &newContainer = addTreeItem(*container, name, slot.getLocalizedSlotName(), name);

            if (ship->isSlotInstalled(slot.getSlotType()))
                addInstalledShipComponentToTree(newContainer, ship->getComponentName(slot.getSlotType()), name);

            addInventoryComponentsForSlotToTreeView(slot, newContainer);

            const std::string compatibility = slot.getCompatibilityString();
            if (compatibility == cms_missileLauncherCompatability)
            {
                UIDataSourceContainer &ammunition = addTreeItem(newContainer, cms_ammunitionSlotName, S::ShipComponents::ammunition().localize(), name);
                s_nodesToIgnore.push_back(&ammunition);
                addMissileAmmunitionToSlot(ammunition, slot.getSlotType());
            }
            else if (compatibility == cms_countermeasureLauncherCompatability)
            {
                UIDataSourceContainer &packs = addTreeItem(newContainer, cms_countermeasurePacksSlotName, S::ShipComponents::countermeasurepacks().localize(), name);
                s_nodesToIgnore.push_back(&packs);
                addCountermeasurePacksToSlot(packs, slot.getSlotType());
            }
        }

        UIDataSourceContainer &droidContainer = addTreeItem(*container, cms_droidSlotName, S::ShipComponents::droid().localize(), cms_droidSlotName);
        addDroidSlot(droidContainer);
    }

    m_tree->SetDataSourceContainer(container);
    container->Detach(&getPage());                                                                  // vtable +0x14
    s_rebuildingTree = false;
}

void SwgCuiShipComponentManagement::addInstalledShipComponentToTree(UIDataSourceContainer &parent, const Unicode::String &displayName, const std::string &slotName) const
{
    const Unicode::String result = displayName + S::ShipComponents::loaded().localize();
    addTreeItem(parent, cms_installed, result, slotName);
}

UIDataSourceContainer &SwgCuiShipComponentManagement::addTreeItem(UIDataSourceContainer &parent, const std::string &internalName, const Unicode::String &displayName,
                                                                 const std::string &slotName) const
{
    UIDataSourceContainer *container = nullptr;
    if (!s_rebuildingTree)
    {
        container = m_tree->GetDataSourceContainer();
        container->Attach(&getPage());
        m_tree->SetDataSourceContainer(nullptr);
    }

    UIDataSourceContainer *const newChild = new UIDataSourceContainer;                              // operator new(0x38)
    newChild->SetName(internalName);
    newChild->SetProperty(UITreeView::DataProperties::LocalText, displayName);                      // vtable +0x2C
    newChild->SetProperty(s_slotNameProperty, Unicode::narrowToWide(slotName));
    parent.AddChild(newChild);                                                                      // vtable +0x40

    if (!s_rebuildingTree)
    {
        m_tree->SetDataSourceContainer(container);
        if (container)
            container->Detach(&getPage());
    }
    return *newChild;
}

// the pack search walks every container of the player (no bank / crafting tool filter)
void SwgCuiShipComponentManagement::addMissileAmmunitionToSlot(UIDataSourceContainer &container, ShipChassisSlotType::Type slotType)
{
    if (CreatureObject *const player = SwgCuiShipManagementHost::get().getPlayerCreature())
        addMissileAmmunitionToSlotRecursive(container, *player, slotType);
}

void SwgCuiShipComponentManagement::addMissileAmmunitionToSlotRecursive(UIDataSourceContainer &container, const ClientObject &inventoryObject, ShipChassisSlotType::Type slotType)
{
    const Container *const inventoryContainer = ContainerInterface::getContainer(static_cast<const Object &>(inventoryObject));
    if (!inventoryContainer)
        return;
    for (ContainerConstIterator i = inventoryContainer->begin(); i != inventoryContainer->end(); ++i)
    {
        Object *const object = (*i).getObject();
        ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
        if (!clientObject)
            continue;
        addMissileAmmunitionToSlotRecursive(container, *clientObject, slotType);
        if (isAMissilePack(clientObject->getNetworkId()))
            addTreeItem(container, clientObject->getNetworkId().getValueString(), clientObject->getLocalizedName(), ShipChassisSlotType::getNameFromType(slotType));
    }
}

void SwgCuiShipComponentManagement::addCountermeasurePacksToSlot(UIDataSourceContainer &container, ShipChassisSlotType::Type slotType)
{
    if (CreatureObject *const player = SwgCuiShipManagementHost::get().getPlayerCreature())
        addCountermeasurePacksToSlotRecursive(container, *player, slotType);
}

void SwgCuiShipComponentManagement::addCountermeasurePacksToSlotRecursive(UIDataSourceContainer &container, const ClientObject &inventoryObject, ShipChassisSlotType::Type slotType)
{
    const Container *const inventoryContainer = ContainerInterface::getContainer(static_cast<const Object &>(inventoryObject));
    if (!inventoryContainer)
        return;
    for (ContainerConstIterator i = inventoryContainer->begin(); i != inventoryContainer->end(); ++i)
    {
        Object *const object = (*i).getObject();
        ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
        if (!clientObject)
            continue;
        addCountermeasurePacksToSlotRecursive(container, *clientObject, slotType);
        if (isACountermeasurePack(clientObject->getNetworkId()))
            addTreeItem(container, clientObject->getNetworkId().getValueString(), clientObject->getLocalizedName(), ShipChassisSlotType::getNameFromType(slotType));
    }
}

bool SwgCuiShipComponentManagement::isAMissilePack(const NetworkId &objectId) const
{
    Object *const object = NetworkIdManager::getObjectById(objectId);
    ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
    return clientObject && clientObject->getGameObjectType() == T::GOT_ship_component_missilepack;
}

bool SwgCuiShipComponentManagement::isACountermeasurePack(const NetworkId &objectId) const
{
    Object *const object = NetworkIdManager::getObjectById(objectId);
    ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
    return clientObject && clientObject->getGameObjectType() == T::GOT_ship_component_countermeasurepack;
}

// "insertItemIntoShipComponentSlot" "<ship id> <slot number> <item id>"
void SwgCuiShipComponentManagement::loadConsumablePack(const NetworkId &objectId, ShipChassisSlotType::Type slotType) const
{
    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return;
    SwgCuiShipManagementHost::get().enqueueCommand(cms_loadItemOntoSlotCommandName, getCommandTableTarget(),
                                                   Unicode::narrowToWide(clip(ship->getNetworkId().getValueString() + " " + slotNumber(slotType) + " " + objectId.getValueString())));
}

// the components of the player that fit the slot (not the bank, not the contents of crafting tools)
void SwgCuiShipComponentManagement::addInventoryComponentsForSlotToTreeView(const ShipChassisSlot &slot, UIDataSourceContainer &container)
{
    if (CreatureObject *const player = SwgCuiShipManagementHost::get().getPlayerCreature())
        addInventoryComponentsForSlotToTreeViewRecursive(slot, container, *player);
}

bool SwgCuiShipComponentManagement::shouldCheckContainerForComponents(const ClientObject &inventoryObject) const
{
    CreatureObject *const player = SwgCuiShipManagementHost::get().getPlayerCreature();
    if (!player)
        return false;
    if (&inventoryObject == player->getBank())
        return false;
    if (inventoryObject.getGameObjectType() == T::GOT_tool_crafting)                                // 0x8001
        return false;
    return true;
}

void SwgCuiShipComponentManagement::addInventoryComponentsForSlotToTreeViewRecursive(const ShipChassisSlot &slot, UIDataSourceContainer &container, const ClientObject &inventoryObject)
{
    if (!shouldCheckContainerForComponents(inventoryObject))
        return;
    ShipObject *const ship = m_ship.getPointer();
    SwgCuiShipManagementHost &host = SwgCuiShipManagementHost::get();

    const Container *const inventoryContainer = ContainerInterface::getContainer(static_cast<const Object &>(inventoryObject));
    if (!inventoryContainer)
        return;
    for (ContainerConstIterator i = inventoryContainer->begin(); i != inventoryContainer->end(); ++i)
    {
        Object *const object = (*i).getObject();
        ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
        if (!clientObject)
            continue;

        addInventoryComponentsForSlotToTreeViewRecursive(slot, container, *clientObject);

        // a component: its shared object template is a ship component descriptor the slot accepts
        const std::string templateName = clientObject->getTemplateName();
        const auto crcString = ObjectTemplateList::lookUp(templateName.c_str());
        const ShipComponentDescriptor *const descriptor = ShipComponentDescriptor::findShipComponentDescriptorBySharedObjectTemplate(crcString.crc);
        if (!descriptor)
            continue;
        if (!ShipChassis::findShipChassisByCrc(ship ? ship->getChassisType() : 0))
            continue;
        if (!slot.canAcceptComponent(*descriptor))
            continue;

        Unicode::String finalName = clientObject->getLocalizedName();
        TangibleObject *const tangible = clientObject->asTangibleObject();                          // vtable +0x70
        if (tangible && !host.hasCertificationsForItem(*tangible))
            finalName = Unicode::narrowToWide(std::string("\\#808080")) + finalName + S::ShipComponents::not_certified().localize();
        addTreeItem(container, clientObject->getNetworkId().getValueString(), finalName, ShipChassisSlotType::getNameFromType(slot.getSlotType()));
        ObjectAttributeManager::requestUpdate(clientObject->getNetworkId(), true);
    }
}

SwgCuiShipComponentManagement::SetShipResult SwgCuiShipComponentManagement::setShip(ShipObject *ship)
{
    s_badShipSet = true;
    if (!ship)
        return SSR_noShip;

    SwgCuiShipManagementHost &host = SwgCuiShipManagementHost::get();
    if (!host.isAdmin())
    {
        // newbie ships and the yacht can not have their components managed; a ship the pilot is not certified for neither
        const std::string templateName = ship->getObjectTemplateName();
        for (int i = 0; i < cms_numNewbieShips; ++i)
            if (templateName == cms_newbieShips[i])
                return SSR_newbieShip;
        for (int i = 0; i < cms_numNonCombatShips; ++i)
            if (templateName == cms_noncombatShips[i])
                return SSR_nonCombatShip;
        if (host.getPlayerCreature() && !host.hasCertificationsForItem(*ship))
            return SSR_notCertifiedForShip;
    }
    else
        host.sendFakeSystemMessage(Unicode::narrowToWide(std::string("(unlocalized) Bypassing ShipManagement checks due to GOD mode.")));

    if (ship != m_ship.getPointer())
        m_ship = ship;
    if (isActive())
        populateUI();

    s_badShipSet = false;
    return SSR_ok;
}

void SwgCuiShipComponentManagement::setTerminal(const NetworkId &terminal)
{
    s_terminal = terminal;
    Object *const object = NetworkIdManager::getObjectById(terminal);
    ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
    if (clientObject && clientObject->getGameObjectType() == T::GOT_terminal_space)
    {
        setAssociatedObjectId(s_terminal);
        setMaxRangeFromObject(MaxRangeFromTerminal);
    }

    // without a terminal the page that says the ship can not be changed is shown
    m_pageNotNearTerminal->SetVisible(!canModifyShip());
    if (UIBaseObject *const parent = m_pageNotNearTerminal->GetParent())
        parent->Link();
}

void SwgCuiShipComponentManagement::clearUI()
{
    m_tree->ClearData();
    s_nodesToIgnore.clear();
    m_loadButton->SetEnabled(false);
    m_unloadButton->SetEnabled(false);
    m_repairButton->SetVisible(false);
    CuiDialogsUtil::clearText(*m_selectedComponentText);
    CuiDialogsUtil::clearText(*m_installedComponentText);
    CuiDialogsUtil::clearText(*m_selectedComponentName);
    CuiDialogsUtil::clearText(*m_installedComponentName);
    CuiDialogsUtil::clearText(*m_massText);
    CuiDialogsUtil::clearText(*m_powerText);
    CuiDialogsUtil::clearText(*m_energyText);
    CuiDialogsUtil::clearText(*m_chassisText);
}

void SwgCuiShipComponentManagement::populateUI()
{
    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return;
    clearUI();
    m_shipViewer->clearObjects();
    m_shipViewer->addObject(ship);
    m_shipViewer->setViewDirty(true);
    m_shipViewer->setCameraForceTarget(true);
    m_shipViewer->recomputeZoom();
    m_shipViewer->setCameraForceTarget(false);
    m_shipViewer->setRotateSpeed(0.2f);
    s_energyUsageDirty = true;
    rebuildTree();
}

// the attributes of the ship component part of the object
void SwgCuiShipComponentManagement::updateSelectedComponent(const NetworkId &object)
{
    s_currentComponent = object;
    CuiDialogsUtil::clearText(*m_selectedComponentText);
    CuiDialogsUtil::clearText(*m_selectedComponentName);
    if (object == NetworkId::cms_invalid)
        return;

    ObjectAttributeManager::AttributeVector attributes;
    if (ObjectAttributeManager::getAttributes(object, attributes, false, true))
    {
        // the slice of the attributes whose names start with "ship_component.": from the first one up to (not including) the first one that does not
        ObjectAttributeManager::AttributeVector::const_iterator begin = attributes.begin();
        ObjectAttributeManager::AttributeVector::const_iterator end = attributes.end();
        bool inShipComponentAttributes = false;
        for (ObjectAttributeManager::AttributeVector::const_iterator i = attributes.begin(); i != attributes.end(); ++i)
        {
            const bool has = i->first.find(cms_shipComponentAttributePre) != std::string::npos;
            if (!inShipComponentAttributes)
            {
                if (has)
                {
                    begin = i;
                    inShipComponentAttributes = true;
                }
            }
            else if (!has)
            {
                end = i;
                break;
            }
        }
        ObjectAttributeManager::AttributeVector finalAttributes(begin, end);
        Unicode::String text;
        ObjectAttributeManager::formatAttributes(finalAttributes, text, false);
        m_selectedComponentText->SetLocalText(text);
    }

    Object *const o = NetworkIdManager::getObjectById(object);
    ClientObject *const clientObject = o ? o->asClientObject() : nullptr;
    if (clientObject)
        m_selectedComponentName->SetLocalText(clientObject->getLocalizedName());
}

void SwgCuiShipComponentManagement::updateInstalledComponent(ShipChassisSlotType::Type slot)
{
    CuiDialogsUtil::clearText(*m_installedComponentText);
    CuiDialogsUtil::clearText(*m_installedComponentName);
    m_repairButton->SetVisible(false);

    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return;
    if (!ShipChassis::findShipChassisByCrc(ship->getChassisType()))
        return;
    ShipComponentData *const data = ship->createShipComponentData(slot);
    if (!data)
        return;

    if (data->m_hitpointsCurrent < data->m_hitpointsMaximum || data->m_armorHitpointsCurrent < data->m_armorHitpointsMaximum)
        m_repairButton->SetVisible(true);

    ShipComponentData::AttributeVector attributes;
    data->getAttributes(attributes);                                                                // vtable +0x18
    delete data;
    Unicode::String text;
    ObjectAttributeManager::formatAttributes(attributes, text, false);
    m_installedComponentText->SetLocalText(text);
    m_installedComponentName->SetLocalText(ship->getComponentName(slot));

    if (!canModifyShip())
        m_repairButton->SetVisible(false);
}

void SwgCuiShipComponentManagement::updateInstalledComponent(const NetworkId &objectId)
{
    CuiDialogsUtil::clearText(*m_installedComponentText);
    CuiDialogsUtil::clearText(*m_installedComponentName);
    m_repairButton->SetVisible(false);

    if (objectId != NetworkId::cms_invalid)
    {
        ObjectAttributeManager::AttributeVector attributes;
        if (ObjectAttributeManager::getAttributes(objectId, attributes, false, true))
        {
            Unicode::String text;
            ObjectAttributeManager::formatAttributes(attributes, text, false);
            m_installedComponentText->SetLocalText(text);
        }
        Object *const o = NetworkIdManager::getObjectById(objectId);
        ClientObject *const clientObject = o ? o->asClientObject() : nullptr;
        if (clientObject)
            m_installedComponentName->SetLocalText(clientObject->getLocalizedName());
    }

    if (!canModifyShip())
        m_repairButton->SetVisible(false);
}

void SwgCuiShipComponentManagement::updateBaseShipInformation()
{
    CuiDialogsUtil::clearText(*m_massText);
    CuiDialogsUtil::clearText(*m_powerText);
    CuiDialogsUtil::clearText(*m_energyText);
    CuiDialogsUtil::clearText(*m_chassisText);

    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return;

    m_repairChassisButton->SetVisible(canModifyShip() && ship->getCurrentChassisHitPoints() < ship->getMaximumChassisHitPoints());

    m_massText->SetLocalText(Unicode::narrowToWide(crtFixed(ship->getChassisComponentMassCurrent(), 0) + "/" + crtFixed(ship->getChassisComponentMassMaximum(), 0)));    // "%.0f/%.0f"

    const float energyUsage = getEnergyUsageOfShip();
    const float energyGeneration = ship->getReactorEnergyGenerationRate();
    if (energyUsage > energyGeneration)
        m_energyText->SetLocalText(Unicode::narrowToWide("\\#ff0000" + crtFixed(energyUsage, 0) + "/" + crtFixed(energyGeneration, 0) + "\\#."));    // "\#ff0000%.0f/%.0f\#."
    else
        m_energyText->SetLocalText(Unicode::narrowToWide(crtFixed(energyUsage, 0) + "/" + crtFixed(energyGeneration, 0)));

    m_chassisText->SetLocalText(Unicode::narrowToWide(crtFixed(ship->getCurrentChassisHitPoints(), 0) + "/" + crtFixed(ship->getMaximumChassisHitPoints(), 0)));
}

void SwgCuiShipComponentManagement::addDroidSlot(UIDataSourceContainer &droidContainer) const
{
    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return;
    CreatureObject *const player = SwgCuiShipManagementHost::get().getPlayerCreature();
    ClientObject *const datapad = player ? player->getDatapad() : nullptr;
    if (!datapad)
        return;
    const Container *const datapadContainer = ContainerInterface::getContainer(static_cast<const Object &>(*datapad));
    if (!datapadContainer)
        return;

    // every data_droid_control_device of the datapad; the one that is loaded into the ship is shown red and marked loaded
    for (ContainerConstIterator i = datapadContainer->begin(); i != datapadContainer->end(); ++i)
    {
        Object *const object = (*i).getObject();
        ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
        if (!clientObject || !isADroidControlDevice(clientObject->getNetworkId()))
            continue;
        const NetworkId &installedDroidId = ship->getInstalledDroidControlDevice();
        Unicode::String displayName = clientObject->getLocalizedName();
        if (installedDroidId.isValid() && clientObject->getNetworkId() == installedDroidId)
            displayName = Unicode::narrowToWide(std::string("\\#ff0000")) + clientObject->getLocalizedName() + S::ShipComponents::loaded().localize();
        addTreeItem(droidContainer, clientObject->getNetworkId().getValueString(), displayName, cms_droidSlotName);
    }
}

void SwgCuiShipComponentManagement::onComponentsChanged(ShipObject &ship)
{
    if (&ship == m_ship.getPointer())
    {
        s_energyUsageDirty = true;
        rebuildOpenTreeBranches();
    }
}

void SwgCuiShipComponentManagement::onDroidPcdChanged(ShipObject &ship)
{
    if (&ship == m_ship.getPointer())
        rebuildOpenTreeBranches();
}

void SwgCuiShipComponentManagement::onObjectAddedToContainer(const ClientObject::Messages::ContainerMsg &payload)
{
    if (payload.second && isAnObjectWeCareAbout(*payload.second))
        rebuildOpenTreeBranches();
}

void SwgCuiShipComponentManagement::onObjectRemovedFromContainer(const ClientObject::Messages::ContainerMsg &payload)
{
    if (payload.second && isAnObjectWeCareAbout(*payload.second))
        rebuildOpenTreeBranches();
}

// a data_droid_control_device
bool SwgCuiShipComponentManagement::isADroidControlDevice(const NetworkId &objNid) const
{
    Object *const object = NetworkIdManager::getObjectById(objNid);
    ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
    return clientObject && clientObject->getGameObjectType() == T::GOT_data_droid_control_device;
}

// "associateDroidControlDeviceWithShip" "<ship id> <droid id>"; the invalid id is legal and means "no droid"
void SwgCuiShipComponentManagement::associateDroidWithShip(const NetworkId &droidControlDeviceId) const
{
    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return;
    if (!isADroidControlDevice(droidControlDeviceId) && droidControlDeviceId.isValid())
        return;
    SwgCuiShipManagementHost::get().enqueueCommand(cms_associateDroidCommandName, getCommandTableTarget(),
                                                   Unicode::narrowToWide(clip(ship->getNetworkId().getValueString() + " " + droidControlDeviceId.getValueString())));
}

// a god mode player may always modify, everybody else needs the terminal
bool SwgCuiShipComponentManagement::canModifyShip() const
{
    return SwgCuiShipManagementHost::get().isAdmin() ? true : s_terminal.isValid();
}

const NetworkId &SwgCuiShipComponentManagement::getCommandTableTarget() const
{
    SwgCuiShipManagementHost &host = SwgCuiShipManagementHost::get();
    if (host.isAdmin())
    {
        Object *const player = host.getPlayer();
        return player ? player->getNetworkId() : NetworkId::cms_invalid;
    }
    return s_terminal;
}

bool SwgCuiShipComponentManagement::isAnObjectWeCareAbout(const ClientObject &co) const
{
    return co.isGameObjectTypeOf(T::GOT_ship_component) || isADroidControlDevice(co.getNetworkId());
}

// the energy the components need, recomputed when a component changed
float SwgCuiShipComponentManagement::getEnergyUsageOfShip() const
{
    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return 0.0f;
    if (s_energyUsageDirty)
    {
        s_energyUsageDirty = false;
        s_currentEnergyUsage = ship->getShipTotalComponentEnergyRequirement();
    }
    return s_currentEnergyUsage;
}

ShipChassisSlotType::Type SwgCuiShipComponentManagement::getCurrentSlot() { return s_currentSlot; }
bool SwgCuiShipComponentManagement::isCurrentSlotDroid() { return s_currentSlotIsDroid; }
const NetworkId &SwgCuiShipComponentManagement::getCurrentComponent() { return s_currentComponent; }
const NetworkId &SwgCuiShipComponentManagement::getTerminal() { return s_terminal; }
bool SwgCuiShipComponentManagement::isBadShipSet() { return s_badShipSet; }
bool SwgCuiShipComponentManagement::isRebuildingTree() { return s_rebuildingTree; }
bool SwgCuiShipComponentManagement::isEnergyUsageDirty() { return s_energyUsageDirty; }
const std::vector<const UIDataSourceContainer *> &SwgCuiShipComponentManagement::getNodesToIgnore() { return s_nodesToIgnore; }

void SwgCuiShipComponentManagement::resetStateForTests()
{
    s_currentSlot = ShipChassisSlotType::SCST_num_types;
    s_currentSlotIsDroid = false;
    s_currentComponent = NetworkId::cms_invalid;
    s_terminal = NetworkId::cms_invalid;
    s_energyUsageDirty = false;
    s_currentEnergyUsage = 0.0f;
    s_badShipSet = false;
    s_rebuildingTree = false;
    s_nodesToIgnore.clear();
}
