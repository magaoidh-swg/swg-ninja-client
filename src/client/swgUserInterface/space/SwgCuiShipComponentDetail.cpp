// SwgCuiShipComponentDetail.cpp -- see SwgCuiShipComponentDetail.h.
#include "SwgCuiShipComponentDetail.h"

#include "CuiDialogsUtil.h"
#include "CuiManager.h"
#include "CuiWidget3dObjectListViewer.h"
#include "GroundRadarCrtFormat.h"
#include "ObjectAttributeManager.h"
#include "ShipChassis.h"
#include "ShipChassisSlot.h"
#include "ShipChassisSlotType.h"
#include "ShipComponentData.h"
#include "SwgCuiShipStrings.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIImage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UnicodeUtils.h"

#include <list>
#include <string>

namespace
{
    std::vector<UIButton *> s_slotButtons;
    const UILowerString s_slotNameProperty("slotname");
    const std::string s_membraneShader("shader/ui_membrane.sht");
    const Unicode::String s_space = Unicode::narrowToWide(std::string(" "));
    const Unicode::String s_colon = Unicode::narrowToWide(std::string(":"));
    const Unicode::String s_newline = Unicode::narrowToWide(std::string("\n"));

    // sprintf of the 2005 CRT: "%.<n>f"
    std::string crtFixed(float value, int decimals) { return GroundRadarCrtFormat::fixed(static_cast<double>(value), decimals); }
}

namespace
{
    namespace S = SwgCuiShipStrings;
}

const char *const SwgCuiShipComponentDetail::MediatorName = "WS_ShipComponentDetail";
const char *const SwgCuiShipComponentDetail::PagePath = "/space.componentdetails";
const char *const SwgCuiShipComponentDetail::SlotNameProperty = "slotname";

SwgCuiShipComponentDetail::SwgCuiShipComponentDetail(UIPage &page)
: CuiMediator("SwgCuiShipComponentDetail", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_ship(),
  m_shipViewer(nullptr),
  m_detailsPage(nullptr),
  m_indicatorLine(nullptr),
  m_slotsComposite(nullptr),
  m_slotSample(nullptr),
  m_slotInfoText(nullptr),
  m_slotName(nullptr),
  m_healthBar(nullptr),
  m_healthBarHolster(nullptr),
  m_shipInfoText(nullptr),
  m_selectedSlotName(),
  m_lastUpdatedSlotName(),
  m_damageText(nullptr)
{
    UIWidget *viewerWidget = nullptr;
    getCodeDataObject(TUIWidget, viewerWidget, "shipviewer", false);
    m_shipViewer = dynamic_cast<CuiWidget3dObjectListViewer *>(viewerWidget);
    if (!m_shipViewer)
        Fatal("SwgCuiShipComponentDetail: the CodeData object 'shipviewer' is not a CuiWidget3dObjectListViewer");
    m_shipViewer->setAlterObjects(false);

    getCodeDataObject(TUIPage, m_detailsPage, "sampledetails", false);
    m_detailsPage->SetVisible(false);                                                               // vtable +0xB4
    getCodeDataObject(TUIPage, m_indicatorLine, "indicator", false);
    m_indicatorLine->SetVisible(false);
    getCodeDataObject(TUIComposite, m_slotsComposite, "slots", false);
    m_slotsComposite->Clear();                                                                      // vtable +0xF0
    getCodeDataObject(TUIPage, m_slotSample, "slotsample", false);
    m_slotSample->SetVisible(false);
    getCodeDataObject(TUIText, m_slotInfoText, "slotinfotext", false);
    CuiDialogsUtil::clearText(*m_slotInfoText);
    getCodeDataObject(TUIText, m_slotName, "slotname", false);
    CuiDialogsUtil::clearText(*m_slotName);
    getCodeDataObject(TUIPage, m_healthBar, "healthbar", false);
    getCodeDataObject(TUIPage, m_healthBarHolster, "healthbarholster", false);
    getCodeDataObject(TUIText, m_shipInfoText, "shipinfotext", false);
    CuiDialogsUtil::clearText(*m_shipInfoText);
    getCodeDataObject(TUIText, m_damageText, "damagetext", false);
    CuiDialogsUtil::clearText(*m_damageText);

    setState(MS_closeable);
    setState(MS_closeDeactivates);
}

SwgCuiShipComponentDetail::~SwgCuiShipComponentDetail()
{
    clearUI();
    m_ship = static_cast<ShipObject *>(nullptr);
    m_shipViewer = nullptr;
    m_detailsPage = nullptr;
    m_indicatorLine = nullptr;
    m_slotsComposite = nullptr;
    m_slotSample = nullptr;
    m_slotInfoText = nullptr;
    m_slotName = nullptr;
    m_healthBar = nullptr;
    m_healthBarHolster = nullptr;
    m_shipInfoText = nullptr;
    m_damageText = nullptr;
    m_selectedSlotName.clear();
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiShipComponentDetail::performActivate()
{
    populateUI();
    CuiManager::requestPointer(true);
    m_shipViewer->setPaused(false);
    setIsUpdating(true);
    updateShipSelectionVisuals();
}

void SwgCuiShipComponentDetail::performDeactivate()
{
    for (std::vector<UIButton *>::iterator i = s_slotButtons.begin(); i != s_slotButtons.end(); ++i)
        if (*i)
            (*i)->RemoveCallback(this);                                                             // the UIEventCallback face of the mediator
    clearUI();
    m_shipViewer->setPaused(true);
    CuiManager::requestPointer(false);
    setIsUpdating(false);
}

void SwgCuiShipComponentDetail::OnButtonPressed(UIWidget *context)
{
    UIButton *const button = dynamic_cast<UIButton *>(context);
    if (!button)
        return;
    UIString slotName;
    if (button->GetProperty(s_slotNameProperty, slotName))                                          // vtable +0x34
    {
        m_detailsPage->SetVisible(true);
        m_selectedSlotName = Unicode::wideToNarrow(slotName);
        updateShipSelectionVisuals();
    }
}

void SwgCuiShipComponentDetail::updateShipSelectionVisuals() const {}

void SwgCuiShipComponentDetail::setShip(ShipObject *ship)
{
    if (ship == m_ship.getPointer())
        return;

    if (ship)
    {
        m_ship = ship;
        m_shipViewer->clearObjects();
        m_shipViewer->addObject(ship);
        m_shipViewer->setViewDirty(true);
        m_shipViewer->setAutoZoomOutOnly(false);
        m_shipViewer->setCameraZoomInWhileTurn(false);
        m_shipViewer->setAlterObjects(false);
        m_shipViewer->setCameraLookAtCenter(true);
        m_shipViewer->setCameraPitch(1.5707964f);
        m_shipViewer->setCameraYaw(0.0f, true);
        m_shipViewer->setDragYawOk(false);
        m_shipViewer->SetDragable(false);
        m_shipViewer->SetContextCapable(true, false);
        m_shipViewer->setRotateSpeed(0.0f);
        m_shipViewer->setCameraTransformToObj(true);
        m_shipViewer->setCameraLodBias(3.0f);
        m_shipViewer->setCameraLodBiasOverride(true);
        m_shipViewer->setCameraForceTarget(true);
        m_shipViewer->recomputeZoom();
        m_shipViewer->setCameraForceTarget(false);
        m_shipViewer->setOverrideTexture(s_membraneShader, true);
        m_shipViewer->setViewDirty(true);
    }

    if (isActive())
        populateUI();
}

void SwgCuiShipComponentDetail::populateUI()
{
    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return;

    clearUI();
    m_slotsComposite->Clear();

    const ShipChassis *const chassis = ShipChassis::findShipChassisByCrc(ship->getChassisType());
    if (!chassis)
        return;

    const ShipChassis::SlotVector &slots = chassis->getSlots();
    for (ShipChassis::SlotVector::const_iterator i = slots.begin(); i != slots.end(); ++i)
    {
        const ShipChassisSlot &slot = *i;
        if (!ship->isSlotInstalled(slot.getSlotType()))
            continue;

        const std::string &name = ShipChassisSlotType::getNameFromType(slot.getSlotType());
        UIPage *const newSlotPage = dynamic_cast<UIPage *>(m_slotSample->DuplicateObject());        // vtable +0x6C
        if (!newSlotPage)
            continue;

        if (UIButton *const newSlotButton = getButtonFromSlotPage(*newSlotPage))
        {
            newSlotButton->SetProperty(s_slotNameProperty, Unicode::narrowToWide(name));            // vtable +0x2C
            newSlotButton->SetText(slot.getLocalizedSlotName());
            newSlotButton->SetTooltip(slot.getLocalizedSlotDescription());
            newSlotButton->Attach(nullptr);                                                         // vtable +0x10
            if (isActive())
                newSlotButton->AddCallback(this);
            s_slotButtons.push_back(newSlotButton);
        }
        if (UIImage *const hitpointsImage = getHitpointsImageFromSlotPage(*newSlotPage))
            hitpointsImage->SetVisible(false);
        if (UIImage *const unpoweredImage = getUnpoweredImageFromSlotPage(*newSlotPage))
            unpoweredImage->SetVisible(false);
        if (UIImage *const disabledImage = getDisabledImageFromSlotPage(*newSlotPage))
            disabledImage->SetVisible(false);
        newSlotPage->SetVisible(true);
        m_slotsComposite->AddChild(newSlotPage);                                                    // vtable +0x40
    }
    m_slotsComposite->Link();                                                                       // vtable +0x68
}

void SwgCuiShipComponentDetail::clearUI()
{
    for (std::vector<UIButton *>::iterator i = s_slotButtons.begin(); i != s_slotButtons.end(); ++i)
    {
        UIButton *const button = *i;
        if (!button)
            continue;
        if (isActive())
            button->RemoveCallback(this);
        UIBaseObject *const parent = button->GetParent();
        if (parent && parent->IsA(TUIPage))
            parent->RemoveChild(button);                                                            // vtable +0x44
        button->Detach(nullptr);                                                                    // vtable +0x14
    }
    s_slotButtons.clear();
}

UIButton *SwgCuiShipComponentDetail::getButtonFromSlotPage(UIBaseObject &slotPage) { return dynamic_cast<UIButton *>(slotPage.GetChild("sampleButton")); }
UIImage *SwgCuiShipComponentDetail::getHitpointsImageFromSlotPage(UIBaseObject &slotPage) { return dynamic_cast<UIImage *>(slotPage.GetChild("hitpoints")); }
UIImage *SwgCuiShipComponentDetail::getUnpoweredImageFromSlotPage(UIBaseObject &slotPage) { return dynamic_cast<UIImage *>(slotPage.GetChild("unpowered")); }
UIImage *SwgCuiShipComponentDetail::getDisabledImageFromSlotPage(UIBaseObject &slotPage) { return dynamic_cast<UIImage *>(slotPage.GetChild("disabled")); }

void SwgCuiShipComponentDetail::appendShipItemToText(Unicode::String &text, const StringId &preLabel, float value, const StringId &units)
{
    text += preLabel.localize() + s_colon + s_space;
    text += Unicode::narrowToWide(crtFixed(value, 1));                                              // "%.1f"
    if (!units.isInvalid())
        text += s_space + units.localize();
    text += s_newline;
}

void SwgCuiShipComponentDetail::updateUI()
{
    ShipObject *const ship = m_ship.getPointer();
    if (!ship)
        return;

    CuiDialogsUtil::clearText(*m_shipInfoText);
    Unicode::String newText;
    const StringId noUnits;

    appendShipItemToText(newText, S::ShipComponent::engine_speed_max(), ship->getEngineSpeedMaximum(), noUnits);
    newText += s_newline;
    appendShipItemToText(newText, S::ShipComponent::engine_yaw_accel(), ship->getEngineYawAccelerationRate(), noUnits);
    appendShipItemToText(newText, S::ShipComponent::engine_pitch_accel(), ship->getEnginePitchAccelerationRate(), noUnits);
    appendShipItemToText(newText, S::ShipComponent::engine_roll_accel(), ship->getEngineRollAccelerationRate(), noUnits);
    appendShipItemToText(newText, S::ShipComponent::engine_yaw_max(), ship->getEngineYawRateMaximum(), noUnits);
    appendShipItemToText(newText, S::ShipComponent::engine_pitch_max(), ship->getEnginePitchRateMaximum(), noUnits);
    appendShipItemToText(newText, S::ShipComponent::engine_roll_max(), ship->getEngineRollRateMaximum(), noUnits);
    newText += s_newline;
    appendShipItemToText(newText, S::ShipComponent::chassis_hp(), ship->getCurrentChassisHitPoints(), noUnits);
    appendShipItemToText(newText, S::ShipComponent::chassis_hp_max(), ship->getMaximumChassisHitPoints(), noUnits);
    newText += s_newline;
    appendShipItemToText(newText, S::ShipComponent::shield_front_hp(), ship->getShieldHitpointsFrontCurrent(), noUnits);
    appendShipItemToText(newText, S::ShipComponent::shield_front_hp_max(), ship->getShieldHitpointsFrontMaximum(), noUnits);
    appendShipItemToText(newText, S::ShipComponent::shield_back_hp(), ship->getShieldHitpointsBackCurrent(), noUnits);
    appendShipItemToText(newText, S::ShipComponent::shield_back_hp_max(), ship->getShieldHitpointsBackMaximum(), noUnits);
    {
        const float efficiency = ship->getComponentEfficiencyGeneral(ShipChassisSlotType::SCST_shield_0);
        appendShipItemToText(newText, S::ShipComponent::shield_recharge_rate(), ship->getShieldRechargeRate() * efficiency, noUnits);
    }
    newText += s_newline;
    appendShipItemToText(newText, S::ShipComponent::mass(), ship->getChassisComponentMassCurrent(), noUnits);
    appendShipItemToText(newText, S::ShipComponent::mass_max(), ship->getChassisComponentMassMaximum(), noUnits);
    newText += s_newline;
    {
        const float capacitorEfficiency = ship->getComponentEfficiencyGeneral(ShipChassisSlotType::SCST_capacitor);          // slot 6
        const float capacitorMaximum = ship->getCapacitorEnergyMaximum() * capacitorEfficiency;
        appendShipItemToText(newText, S::ShipComponent::capacitor(), ship->getCapacitorEnergyCurrent(), noUnits);
        appendShipItemToText(newText, S::ShipComponent::capacitor_max(), capacitorMaximum, noUnits);
        const float rechargeEfficiency = ship->getComponentEfficiencyGeneral(ShipChassisSlotType::SCST_capacitor);
        appendShipItemToText(newText, S::ShipComponent::capacitor_recharge_rate(), ship->getCapacitorEnergyRechargeRate() * rechargeEfficiency, noUnits);
    }
    newText += s_newline;
    m_shipInfoText->SetText(newText);

    // the selected component: only when the selection changed since the last update
    if (!m_selectedSlotName.empty() && m_selectedSlotName != m_lastUpdatedSlotName)
    {
        m_lastUpdatedSlotName = m_selectedSlotName;
        const ShipChassisSlotType::Type slotType = ShipChassisSlotType::getTypeFromName(m_selectedSlotName);
        ShipComponentData *const data = ship->createShipComponentData(slotType);
        if (data)
        {
            ShipComponentData::AttributeVector attributes;
            data->getAttributes(attributes);                                                        // vtable +0x18
            Unicode::String result;
            ObjectAttributeManager::formatAttributes(attributes, result, false);
            m_slotInfoText->SetLocalText(result);

            const ShipChassis *const chassis = ShipChassis::findShipChassisByCrc(ship->getChassisType());
            if (chassis && chassis->getSlot(slotType))
            {
                m_slotName->SetText(ship->getComponentName(slotType));
                if (data->m_hitpointsCurrent >= 0.0f)
                {
                    const float ratio = data->m_hitpointsCurrent / data->m_hitpointsMaximum;
                    const long holsterLength = m_healthBarHolster->GetWidth();
                    m_healthBar->SetWidth(static_cast<long>(static_cast<float>(holsterLength) * ratio));    // vtable +0x7C, __ftol
                    const float ratioPercent = ratio * 100.0f;
                    m_damageText->SetLocalText(Unicode::narrowToWide(crtFixed(ratioPercent, 0) + "%"));     // "%.0f%%"
                }
            }
            delete data;
        }
    }

    // the status icons of every slot page
    UIBaseObject::UIObjectList children;
    m_slotsComposite->GetChildren(children);                                                        // vtable +0x50
    for (UIBaseObject::UIObjectList::iterator i = children.begin(); i != children.end(); ++i)
    {
        UIBaseObject *const page = *i;
        if (!page)
            continue;
        UIButton *const button = getButtonFromSlotPage(*page);
        if (!button)
            continue;
        UIString slotName;
        if (!button->GetProperty(s_slotNameProperty, slotName))
            continue;
        const ShipChassisSlotType::Type slotType = ShipChassisSlotType::getTypeFromName(Unicode::wideToNarrow(slotName));

        if (ship->getComponentHitpointsMaximum(slotType) > 0.0f)
        {
            const float ratio = ship->getComponentHitpointsCurrent(slotType) / ship->getComponentHitpointsMaximum(slotType);
            if (UIImage *const hitpointsImage = getHitpointsImageFromSlotPage(*page))
                hitpointsImage->SetVisible(ratio < 0.25f);
        }
        if (UIImage *const unpoweredImage = getUnpoweredImageFromSlotPage(*page))
            unpoweredImage->SetVisible(ship->isComponentLowPower(slotType));
        if (UIImage *const disabledImage = getDisabledImageFromSlotPage(*page))
            disabledImage->SetVisible(ship->isComponentDisabled(slotType));
    }
}

void SwgCuiShipComponentDetail::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    updateUI();
}

const std::vector<UIButton *> &SwgCuiShipComponentDetail::getSlotButtons() { return s_slotButtons; }

void SwgCuiShipComponentDetail::resetStateForTests() { s_slotButtons.clear(); }
