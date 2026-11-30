// SwgCuiResourceExtraction.cpp -- see SwgCuiResourceExtraction.h.
#include "SwgCuiResourceExtraction.h"

#include "ClientInstallationSynchronizedUi.h"
#include "CraftResultHost.h"
#include "CraftWidgets.h"
#include "ClientObject.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "CuiResourceManager.h"
#include "Fatal.h"
#include "Game.h"
#include "InstallationObject.h"
#include "ResourceIconManager.h"
#include "ResourceTypeManager.h"
#include "ResourceViewer.h"
#include "ResourceWidgets.h"
#include "SwgCuiResourceExtraction_Hopper.h"
#include "SwgCuiResourceExtraction_SetResource.h"
#include "SwgCuiResourceHost.h"
#include "SwgCuiResourceStringIds.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UILowerString.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIWidget.h"
#include "X87Precision.h"

#include <cstdio>

namespace
{
    const char *const c_hopperName = "WS_ResourceExtraction_Hopper";
    const char *const c_setResourceName = "WS_ResourceExtraction_SetResource";
    const float c_maxRange = 32.0f;                                                    // 0x42000000
    const double c_hundredth = 0.009999999776482582;                                   // the float constant (0.01f)

    // the property values of the hopper percent text and the two pies: "Font" is the pie font of the percent text, "PieValue" the pie fill
    const char *const c_fontLarge = "/Fonts.arial_black_20";
    const char *const c_fontSmall = "/Fonts.arial_black_14";

    // less helpers: the text of the narrow format buffer as a UIString
    UIString narrow(const char *text) { return UIUnicode::narrowToWide(text); }

    void setProperty(UIWidget *widget, const char *name, const UIString &value)
    {
        if (widget)
            widget->SetProperty(UILowerString(name), value);                           // vtable +0x2c with the UILowerString
    }

}

SwgCuiResourceExtraction::SwgCuiResourceExtraction(UIPage &page)
: CuiMediator("SwgCuiResourceExtraction", page),
  UIEventCallback(),
  MessageDispatch::Receiver(),
  m_extractionCallback(new MessageDispatch::Callback),
  m_window(nullptr),
  m_buttonTurnOn(nullptr),
  m_buttonTurnOff(nullptr),
  m_buttonChangeResource(nullptr),
  m_buttonManageHopper(nullptr),
  m_textTitleBar(nullptr),
  m_textExtractionRate(nullptr),
  m_textExtractionRateSpec(nullptr),
  m_textHopperPercent(nullptr),
  m_textIntactPercent(nullptr),
  m_currentResourceName(nullptr),
  m_currentResourceIcon(nullptr),
  m_currentResourceEfficiencyText(nullptr),
  m_pageCurrentResourceVolume(nullptr),
  m_damagePie(nullptr),
  m_hopperPie(nullptr),
  m_currentResourceBar(nullptr),
  m_currentResourceBarBack(nullptr),
  m_buttonOk(nullptr),
  m_runnerL(nullptr),
  m_runnerR(nullptr),
  m_mediatorHopper(nullptr),
  m_mediatorSetResource(nullptr),
  m_hopperActive(false),
  m_harvesterActive(true)
{
    setState(MS_closeable);
    setState(MS_closeDeactivates);

    getCodeDataObject(TUIPage, m_window, "window", false);
    getCodeDataObject(TUIButton, m_buttonTurnOn, "switchon", false);
    getCodeDataObject(TUIButton, m_buttonTurnOff, "switchoff", false);
    getCodeDataObject(TUIButton, m_buttonChangeResource, "buttonchangeresource", false);
    getCodeDataObject(TUIButton, m_buttonManageHopper, "buttonaccesshopper", false);
    getCodeDataObject(TUIText, m_textTitleBar, "titlebar", false);
    getCodeDataObject(TUIText, m_textExtractionRate, "percentActual", false);
    getCodeDataObject(TUIText, m_textExtractionRateSpec, "percentSpec", false);
    getCodeDataObject(TUIText, m_textHopperPercent, "piecapacitypercent", false);
    getCodeDataObject(TUIText, m_textIntactPercent, "piehealthpercent", false);
    m_damagePie = ResourceWidgets::findWidgetOfClass(*this, TUIPie, "Pie", "piehealth", false);
    m_hopperPie = ResourceWidgets::findWidgetOfClass(*this, TUIPie, "Pie", "piecapacity", false);
    getCodeDataObject(TUIText, m_currentResourceName, "nameresource", false);
    getCodeDataObject(TUIWidget, m_currentResourceBar, "barresource", false);
    getCodeDataObject(TUIWidget, m_currentResourceBarBack, "barbackresource", false);
    m_runnerL = CraftWidgets::findRunner(*this, "strobeL", false);
    m_runnerR = CraftWidgets::findRunner(*this, "strobeR", false);
    getCodeDataObject(TUIButton, m_buttonOk, "buttonok", false);

    getCodeDataObject(TUIWidget, m_currentResourceIcon, "iconresource", false);
    ResourceViewer::Face *const iconViewer = ResourceViewer::face(m_currentResourceIcon);
    if (!iconViewer)
        Fatal("Unable to find CodeData object 'iconresource' (a 3D object list viewer) from '%s'", getPage().GetFullPath().c_str());
    m_currentResourceIcon->SetDragable(false);
    m_currentResourceIcon->SetContextCapable(false, false);
    iconViewer->setRotateSpeed(0.0f);
    iconViewer->setCameraLookAtCenter(true);
    iconViewer->setDragYawOk(false);
    iconViewer->setPaused(false);
    iconViewer->setCameraForceTarget(true);
    iconViewer->setAutoZoomOutOnly(true);
    iconViewer->setCameraTransformToObj(true);

    getCodeDataObject(TUIText, m_currentResourceEfficiencyText, "efficiencytext", false);     // IsA, FATAL when missing

    onChangeName();
    m_currentResourceBar->SetWidth(0);                                                // vtable +0x7c
    CraftResultHost::host().runnerSetPaused(*m_runnerL, true);
    CraftResultHost::host().runnerSetPaused(*m_runnerR, true);
}

SwgCuiResourceExtraction::~SwgCuiResourceExtraction()
{
    delete m_extractionCallback;
    m_extractionCallback = nullptr;
    m_window = nullptr;
    m_buttonTurnOn = nullptr;
    m_buttonTurnOff = nullptr;
    m_buttonChangeResource = nullptr;
    m_textTitleBar = nullptr;
    m_pageCurrentResourceVolume = nullptr;
    m_currentResourceName = nullptr;
    m_currentResourceIcon = nullptr;
}

// the original only computes the crc of "Game::SCENE_CHANGED" and does nothing with it
void SwgCuiResourceExtraction::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &)
{
}

// the test at the head of every synchronized ui handler (harvester id) ->, ui owner -> (Object::getNetworkId), compare the 64 bit ids
bool SwgCuiResourceExtraction::isCurrentHarvester(const ClientInstallationSynchronizedUi &sync) const
{
    const ClientObject *const owner = sync.getOwner();
    return owner && owner->getNetworkId() == CuiResourceManager::getHarvesterId().getNetworkId();
}

void SwgCuiResourceExtraction::performActivate()
{
    CuiResourceManager::startListening();
    CuiResourceManager::requestResourceData();
    CuiManager::requestPointer(true);
    CuiResourceManager::requestResourceData();

    InstallationObject *const harvester = CuiResourceManager::getHarvesterInstallation();
    if (!harvester)
        return;

    setAssociatedObjectId(harvester->getNetworkId());
    setMaxRangeFromObject(c_maxRange);
    Object *const player = Game::getPlayer();
    if (!player)
        return;

    harvester->getHarvesterResourceData(*player);
    m_buttonTurnOn->AddCallback(this);
    m_buttonTurnOff->AddCallback(this);
    m_buttonChangeResource->AddCallback(this);
    m_buttonManageHopper->AddCallback(this);
    m_runnerL->AddCallback(this);
    m_runnerR->AddCallback(this);
    m_buttonOk->AddCallback(this);

    m_currentResourceName->SetText(SwgCuiResourceStringIds::res_waiting().localize());
    m_currentResourceEfficiencyText->SetText(UIString());                             // the empty waiting percent
    m_textExtractionRate->SetText(UIString());
    m_textExtractionRateSpec->SetText(UIString());
    m_textHopperPercent->SetText(UIString());
    ResourceViewer::clearObjects(m_currentResourceIcon);

    update();

    m_extractionCallback->connect(*this, &SwgCuiResourceExtraction::onChangeActive, static_cast<ClientInstallationSynchronizedUi::Messages::Active *>(nullptr));
    m_extractionCallback->connect(*this, &SwgCuiResourceExtraction::onChangeExtractionRate, static_cast<ClientInstallationSynchronizedUi::Messages::ExtractionRate *>(nullptr));
    m_extractionCallback->connect(*this, &SwgCuiResourceExtraction::onChangeExtractionRateMax, static_cast<ClientInstallationSynchronizedUi::Messages::ExtractionRateMax *>(nullptr));
    m_extractionCallback->connect(*this, &SwgCuiResourceExtraction::onChangeResourcePool, static_cast<ClientInstallationSynchronizedUi::Messages::ResourcePool *>(nullptr));
    m_extractionCallback->connect(*this, &SwgCuiResourceExtraction::onChangeResourcePoolList, static_cast<ClientInstallationSynchronizedUi::Messages::ResourcePoolsModified *>(nullptr));
    m_extractionCallback->connect(*this, &SwgCuiResourceExtraction::onChangeHopper, static_cast<ClientInstallationSynchronizedUi::Messages::Hopper *>(nullptr));
    m_extractionCallback->connect(*this, &SwgCuiResourceExtraction::onChangeHopperMax, static_cast<ClientInstallationSynchronizedUi::Messages::HopperMax *>(nullptr));
    m_extractionCallback->connect(*this, &SwgCuiResourceExtraction::onUpdateResourcePoolData, static_cast<CuiResourceManager::Messages::PoolsChanged *>(nullptr));
    m_extractionCallback->connect(*this, &SwgCuiResourceExtraction::onChangeCondition, static_cast<ClientInstallationSynchronizedUi::Messages::Condition *>(nullptr));
    m_extractionCallback->connect(*this, &SwgCuiResourceExtraction::onDataReady, static_cast<ClientInstallationSynchronizedUi::Messages::InstallationSynchronizedUiReady *>(nullptr));

    if (m_hopperActive)
    {
        showHopperPage();
        m_hopperActive = false;
    }
    updateActivateButtons();
}

void SwgCuiResourceExtraction::performDeactivate()
{
    CuiResourceManager::stopListening();
    if (m_mediatorHopper && m_mediatorHopper->isActive())
        m_hopperActive = true;

    m_extractionCallback->disconnect(*this, &SwgCuiResourceExtraction::onChangeActive, static_cast<ClientInstallationSynchronizedUi::Messages::Active *>(nullptr));
    m_extractionCallback->disconnect(*this, &SwgCuiResourceExtraction::onChangeExtractionRate, static_cast<ClientInstallationSynchronizedUi::Messages::ExtractionRate *>(nullptr));
    m_extractionCallback->disconnect(*this, &SwgCuiResourceExtraction::onChangeExtractionRateMax, static_cast<ClientInstallationSynchronizedUi::Messages::ExtractionRateMax *>(nullptr));
    m_extractionCallback->disconnect(*this, &SwgCuiResourceExtraction::onChangeResourcePool, static_cast<ClientInstallationSynchronizedUi::Messages::ResourcePool *>(nullptr));
    m_extractionCallback->disconnect(*this, &SwgCuiResourceExtraction::onChangeResourcePoolList, static_cast<ClientInstallationSynchronizedUi::Messages::ResourcePoolsModified *>(nullptr));
    m_extractionCallback->disconnect(*this, &SwgCuiResourceExtraction::onChangeHopper, static_cast<ClientInstallationSynchronizedUi::Messages::Hopper *>(nullptr));
    m_extractionCallback->disconnect(*this, &SwgCuiResourceExtraction::onChangeHopperMax, static_cast<ClientInstallationSynchronizedUi::Messages::HopperMax *>(nullptr));
    m_extractionCallback->disconnect(*this, &SwgCuiResourceExtraction::onUpdateResourcePoolData, static_cast<CuiResourceManager::Messages::PoolsChanged *>(nullptr));
    m_extractionCallback->disconnect(*this, &SwgCuiResourceExtraction::onChangeCondition, static_cast<ClientInstallationSynchronizedUi::Messages::Condition *>(nullptr));
    // onDataReady stays connected (the original never removes the InstallationSynchronizedUiReady receiver)

    ResourceViewer::clearObjects(m_currentResourceIcon);
    m_buttonTurnOn->RemoveCallback(this);
    m_buttonTurnOff->RemoveCallback(this);
    m_buttonChangeResource->RemoveCallback(this);
    m_buttonManageHopper->RemoveCallback(this);
    m_runnerL->RemoveCallback(this);
    m_runnerR->RemoveCallback(this);
    m_buttonOk->RemoveCallback(this);

    CuiManager::requestPointer(false);
    setIsUpdating(false);
}

void SwgCuiResourceExtraction::OnButtonPressed(UIWidget *context)
{
    InstallationObject *const harvester = CuiResourceManager::getHarvesterInstallation();
    if (!harvester)
        return;
    Object *const player = Game::getPlayer();
    if (!player)
        return;

    if (context == m_buttonTurnOn)
    {
        ClientInstallationSynchronizedUi *const sync = CuiResourceManager::getSynchronized();
        if (sync && sync->getSelectedResourcePool() == NetworkId::cms_invalid)
            CuiMessageBox::createInfoBox(SwgCuiResourceStringIds::res_activatedwithoutresource().localize(), nullptr, true);
        else if (sync)
            setActive(true, false);
    }
    else if (context == m_buttonTurnOff)
    {
        if (CuiResourceManager::getSynchronized())
            setActive(false, false);
    }
    else if (context == m_buttonManageHopper)
        showHopperPage();
    else if (context == m_buttonChangeResource)
    {
        harvester->getHarvesterResourceData(*player);
        m_mediatorSetResource = static_cast<SwgCuiResourceExtraction_SetResource *>(CuiMediatorFactory::toggleInWorkspace(c_setResourceName));
    }
    else if (context == m_buttonOk)
        deactivate();
}

void SwgCuiResourceExtraction::showHopperPage()
{
    m_mediatorHopper = static_cast<SwgCuiResourceExtraction_Hopper *>(CuiMediatorFactory::toggleInWorkspace(c_hopperName));
}

void SwgCuiResourceExtraction::update()
{
    ClientInstallationSynchronizedUi *const sync = CuiResourceManager::getSynchronized();
    if (!sync)
        return;

    onChangeExtractionRate(*sync);
    onChangeExtractionRateMax(*sync);
    onChangeActive(*sync);
    onChangeResourcePool(*sync);
    onChangeHopper(*sync);
    onChangeHopperMax(*sync);
    onChangeName();
}

void SwgCuiResourceExtraction::updateActivateButtons()
{
    if (m_harvesterActive)
    {
        m_buttonTurnOn->SetEnabled(false);
        m_buttonTurnOff->SetEnabled(true);
        return;
    }
    m_buttonTurnOn->SetEnabled(true);
    m_buttonTurnOff->SetEnabled(false);
}

void SwgCuiResourceExtraction::onChangeName()
{
    ClientObject *const harvester = CuiResourceManager::getHarvester();
    if (harvester)
        m_textTitleBar->SetText(harvester->getLocalizedName());
}

void SwgCuiResourceExtraction::onChangeExtractionRate(const ClientInstallationSynchronizedUi &sync)
{
    if (!isCurrentHarvester(sync))
        return;
    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), "%.2f", static_cast<double>(sync.getExtractionRateInstalled()));
    m_textExtractionRate->SetText(narrow(buffer));
}

void SwgCuiResourceExtraction::onChangeExtractionRateMax(const ClientInstallationSynchronizedUi &sync)
{
    if (!isCurrentHarvester(sync))
        return;
    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), "%d", sync.getExtractionRateMax());
    m_textExtractionRateSpec->SetText(narrow(buffer));
}

void SwgCuiResourceExtraction::onChangeActive(const ClientInstallationSynchronizedUi &sync)
{
    if (!isCurrentHarvester(sync))
        return;
    setActive(sync.getActive(), true);
    updateActivateButtons();
}

void SwgCuiResourceExtraction::onChangeResourcePool(const ClientInstallationSynchronizedUi &sync)
{
    if (!isCurrentHarvester(sync))
        return;

    const NetworkId &pool = sync.getSelectedResourcePool();
    const CuiResourceManager::ResourceInfo *const info = CuiResourceManager::findResourceInfo(pool);

    if (pool == NetworkId::cms_invalid)
    {
        m_currentResourceName->SetText(SwgCuiResourceStringIds::res_noresourceselected().localize());
        ResourceViewer::clearObjects(m_currentResourceIcon);
        ResourceViewer::setViewDirty(m_currentResourceIcon, true);
        m_currentResourceEfficiencyText->SetText(narrow("0%"));
    }

    UIString label;
    ResourceTypeManager::createTypeDisplayLabel(pool, label);
    m_currentResourceName->SetText(label);

    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%d%%", info ? static_cast<int>(info->efficiency) : 0);
    m_currentResourceEfficiencyText->SetText(narrow(buffer));

    Object *const object = static_cast<Object *>(ResourceIconManager::getObjectForType(pool));
    if (object)
    {
        ResourceViewer::setObject(m_currentResourceIcon, object);
        ResourceViewer::setViewDirty(m_currentResourceIcon, true);
    }
    updateCurrentResourceBar();
}

void SwgCuiResourceExtraction::onChangeHopper(const ClientInstallationSynchronizedUi &sync)
{
    if (!isCurrentHarvester(sync))
        return;

    const X87::Rounder r;
    const float cur = sync.getHopperContentsCur();
    const int max = sync.getHopperContentsMax();
    const int percent = max > 0 ? static_cast<int>(r(r(static_cast<double>(cur) * 100.0) / static_cast<double>(max))) : 0;     // fld / fmul 100.0 / fidiv / __ftol

    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), "%d%%", percent);
    m_textHopperPercent->SetText(narrow(buffer));
    setProperty(m_textHopperPercent, "Font", narrow(percent < 100 ? c_fontLarge : c_fontSmall));

    std::snprintf(buffer, sizeof(buffer), "%.2f", r(static_cast<double>(percent) * c_hundredth));               // fild / fmul 0.01f / fstp qword
    setProperty(m_hopperPie, "PieValue", narrow(buffer));

    if (m_mediatorHopper && m_mediatorHopper->isActive())
        m_mediatorHopper->update();
}

void SwgCuiResourceExtraction::onChangeHopperMax(const ClientInstallationSynchronizedUi &sync)
{
    if (!isCurrentHarvester(sync))
        return;

    const X87::Rounder r;
    const float cur = sync.getHopperContentsCur();
    const int max = sync.getHopperContentsMax();
    const int percent = max > 0 ? static_cast<int>(r(r(static_cast<double>(cur) * 100.0) / static_cast<double>(max))) : 0;

    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), "%d%%", percent);
    m_textHopperPercent->SetText(narrow(buffer));
    setProperty(m_textHopperPercent, "Font", narrow(percent < 100 ? c_fontLarge : c_fontSmall));

    std::snprintf(buffer, sizeof(buffer), "%.2f", r(static_cast<double>(percent) * c_hundredth));
    setProperty(m_hopperPie, "PieValue", narrow(buffer));

    if (m_mediatorHopper && m_mediatorHopper->isActive())
        m_mediatorHopper->update();
    if (m_mediatorSetResource && m_mediatorSetResource->isActive())
        m_mediatorSetResource->update();
}

void SwgCuiResourceExtraction::onUpdateResourcePoolData(const int &)
{
    ClientInstallationSynchronizedUi *const sync = CuiResourceManager::getSynchronized();
    if (sync)
        onChangeResourcePoolList(*sync);
}

void SwgCuiResourceExtraction::onChangeCondition(const ClientInstallationSynchronizedUi &sync)
{
    if (!isCurrentHarvester(sync))
        return;

    const X87::Rounder r;
    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), "%.2f", r(static_cast<double>(sync.getCondition()) * c_hundredth));  // movsx / fild / fmul 0.01f / fstp qword
    setProperty(m_damagePie, "PieValue", narrow(buffer));

    if (m_mediatorHopper && m_mediatorHopper->isActive())
        m_mediatorHopper->update();
}

// the handler ignores the synchronized ui it is given: no owner test
void SwgCuiResourceExtraction::onChangeResourcePoolList(const ClientInstallationSynchronizedUi &)
{
    update();                                                                         // after the empty helper
    if (m_mediatorHopper && m_mediatorHopper->isActive())
        m_mediatorHopper->update();
    if (m_mediatorSetResource && m_mediatorSetResource->isActive())
        m_mediatorSetResource->update();
}

void SwgCuiResourceExtraction::onDataReady(const ClientInstallationSynchronizedUi &sync)
{
    if (!isCurrentHarvester(sync))
        return;
    toggleShowData(true);
}

void SwgCuiResourceExtraction::toggleShowData(bool showData)
{
    m_window->SetVisible(showData);                                                   // vtable +0xb4
}

void SwgCuiResourceExtraction::setActive(bool active, bool calledByServer)
{
    if (active == m_harvesterActive)
    {
        if (!calledByServer)
            return;
    }
    else
    {
        m_harvesterActive = active;
        InstallationObject *const harvester = CuiResourceManager::getHarvesterInstallation();
        if (!harvester)
            return;
        Object *const player = Game::getPlayer();
        if (!player)
            return;
        if (!calledByServer)
        {
            harvester->setHarvesterActive(*player, active);
            return;
        }
    }

    CraftResultHost::host().runnerSetPaused(*m_runnerL, !active);
    CraftResultHost::host().runnerSetPaused(*m_runnerR, !active);
    if (!active)
    {
        CraftResultHost::host().runnerToggleAll(*m_runnerL, false);
        CraftResultHost::host().runnerToggleAll(*m_runnerR, false);
    }
}

void SwgCuiResourceExtraction::updateCurrentResourceBar()
{
    ClientInstallationSynchronizedUi *const sync = CuiResourceManager::getSynchronized();
    if (!sync)
        return;

    const CuiResourceManager::ResourceInfo *const info = CuiResourceManager::findResourceInfo(sync->getSelectedResourcePool());
    const int efficiency = info ? static_cast<int>(info->efficiency) : 0;

    const X87::Rounder r;
    const int width = static_cast<int>(r(r(static_cast<double>(efficiency) * c_hundredth) * static_cast<double>(m_currentResourceBarBack->GetWidth())));    // fild / fmul 0.01f / fimul / __ftol
    m_currentResourceBar->SetWidth(width);                                            // vtable +0x7c
}
