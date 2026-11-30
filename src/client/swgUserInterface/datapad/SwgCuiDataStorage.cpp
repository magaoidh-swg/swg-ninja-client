// SwgCuiDataStorage.cpp -- see SwgCuiDataStorage.h.
#include "SwgCuiDataStorage.h"

#include "Callback.h"
#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "CuiManager.h"
#include "DatapadExternals.h"
#include "Fatal.h"
#include "Object.h"
#include "SwgCuiContainerInterface.h"
#include "SwgCuiContainerProviderDefault.h"
#include "SwgCuiContainerProviderPoi.h"
#include "SwgCuiDatapadUtil.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIImage.h"
#include "UIPage.h"
#include "UITabbedPane.h"
#include "UIText.h"
#include "UIWidget.h"
#include "VolumeContainer.h"
#include "X87Precision.h"

#include <cstdint>
#include <cstdio>
#include <string>

const char *const SwgCuiDataStorage::MediatorName = "WS_DataStorage";
const char *const SwgCuiDataStorage::PagePath = "/pda.datapad";

namespace
{
    // the CuiSettings keys
    const char *const cs_keyCurrentPlanetOnly = "waypointsCurrentPlanetOnly";
    const char *const cs_keySingleWaypointMode = "waypointsSingleWaypointMode";
    const char *const cs_keyTabSelection = "datapadTabSelection";
    const char *const cs_keyWaypointsColumn = "datapadWaypointsSortColumn";
    const char *const cs_keyWaypointsSelection = "datapadWaypointsSortSelection";
    const char *const cs_keyDataColumn = "datapadDataSortColumn";
    const char *const cs_keyDataSelection = "datapadDataSortSelection";
    const char *const cs_keyPoiColumn = "datapadPoiSortColumn";
    const char *const cs_keyPoiSelection = "datapadPoiSortSelection";
    const char *const cs_keyDraftColumn = "datapadDraftSortColumn";
    const char *const cs_keyDraftSelection = "datapadDraftSortSelection";
    const char *const cs_capacityFormat = "%3d%% (%d/%d)";
    const char *const cs_capacityWarning = "Data Pad total or current volume < 0 (%d total,%d current)";

    // Game::setScene stores(scene id) there -- the scene id with its last two characters cut when it contains "_2"
    // (strstr(id, "_2") != 0 -> id.erase(size - 2)), the planet of an instanced scene.  It is not the scene id itself.
    std::string nonInstanceSceneId()
    {
        std::string id = DatapadExternals::hooks().getSceneId();
        if (id.find("_2") != std::string::npos)
            id.erase(id.size() - 2);
        return id;
    }

    bool waypointOnCurrentPlanet(const ClientWaypointObject &waypoint)
    {
        return waypoint.getPlanetName() == nonInstanceSceneId();
    }

    // the width of a capacity bar: fild(parent width - 2 * left) * ratio, __ftol
    int capacityBarWidth(UIPage &bar, float ratio)
    {
        const UIWidget *const parent = bar.GetParentWidget();
        const int parentWidth = parent ? parent->GetWidth() : 0;
        const int span = parentWidth - bar.GetLocation().x * 2;
        const X87::Rounder q;
        return SwgCuiDatapadUtil::ftolTruncate(q.pc24() ? X87::mul24(static_cast<double>(span), static_cast<double>(ratio)) : static_cast<double>(span) * static_cast<double>(ratio));
    }
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ filters
SwgCuiDataStorage::FilterWps::FilterWps() : m_currentPlanetOnly(false), m_groupWaypoints(false), m_singleWaypointMode(true), m_unknown4(5) {}

bool SwgCuiDataStorage::FilterWps::showObject(const ClientObject &obj) const
{
    const ClientWaypointObject *const waypoint = dynamic_cast<const ClientWaypointObject *>(&obj);
    if (!waypoint || waypoint->isGroupWaypoint() != m_groupWaypoints)                                                     // (flags +0x3c0 >> 1 & 1) != this+9
        return false;
    if (!m_currentPlanetOnly)
        return true;
    return waypointOnCurrentPlanet(*waypoint);
}

SwgCuiDataStorage::FilterData::FilterData() : m_unknown4(5) {}

bool SwgCuiDataStorage::FilterData::showObject(const ClientObject &obj) const
{
    return dynamic_cast<const ClientWaypointObject *>(&obj) == nullptr;
}

SwgCuiDataStorage::FilterPoi::FilterPoi() : m_unknown4(5) {}

bool SwgCuiDataStorage::FilterPoi::showObject(const ClientObject &obj) const
{
    const ClientWaypointObject *const waypoint = dynamic_cast<const ClientWaypointObject *>(&obj);
    return waypoint && waypointOnCurrentPlanet(*waypoint);
}

void SwgCuiDataStorage::CallbackReceiverShowGroupWaypoints::receive()
{
    m_owner->updateGroupWaypointsTab();
}

// ------------------------------------------------------------------------------------------------------------------------------------------------ the mediator
int SwgCuiDataStorage::activeTabOrInvalid(const UITabbedPane &tabs)
{
    const long tab = tabs.GetActiveTab();                                                                                // +0x134
    return (tab < 0 || tab > 4) ? 5 : static_cast<int>(tab);
}

SwgCuiDataStorage::SwgCuiDataStorage(UIPage &page)
: CuiMediator("SwgCuiDataStorage", page),
  UIEventCallback(),
  m_window(nullptr),
  m_capacityBar(nullptr),
  m_capacityLabel(nullptr),
  m_capacityBarWp(nullptr),
  m_capacityLabelWp(nullptr),
  m_buttonNewWaypoint(nullptr),
  m_tabs(nullptr),
  m_checkCurrentPlanetOnly(nullptr),
  m_checkSingleWaypointMode(nullptr),
  m_checkShowWaypointIndicators(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_unused(false),
  m_filterWps(new FilterWps),
  m_filterData(new FilterData),
  m_filterPoi(new FilterPoi),
  m_container(new CachedNetworkId),
  m_providerWaypoints(new SwgCuiContainerProviderDefault),
  m_providerData(new SwgCuiContainerProviderDefault),
  m_providerPoi(new SwgCuiContainerProviderPoi),
  m_providerDraft(nullptr),
  m_showGroupReceiver(nullptr)
{
    m_viewers[0] = m_viewers[1] = m_viewers[2] = m_viewers[3] = nullptr;
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    m_providerDraft = host.createDraftProvider();
    m_showGroupReceiver = new CallbackReceiverShowGroupWaypoints(*this);

    getCodeDataObject(TUIPage, m_capacityBar, "capacityBar", false);
    getCodeDataObject(TUIText, m_capacityLabel, "capacityLabel", false);
    getCodeDataObject(TUIPage, m_capacityBarWp, "capacityBarwp", false);
    getCodeDataObject(TUIText, m_capacityLabelWp, "capacityLabelwp", false);
    getCodeDataObject(TUITabbedPane, m_tabs, "tabs", false);                                                             // type 0x22
    getCodeDataObject(TUIButton, m_buttonNewWaypoint, "buttonNewWaypoint", false);
    getCodeDataObject(TUICheckbox, m_checkCurrentPlanetOnly, "checkWaypointCurrentPlanetOnly", false);
    getCodeDataObject(TUICheckbox, m_checkSingleWaypointMode, "checkWaypointSingleWaypointMode", false);
    getCodeDataObject(TUICheckbox, m_checkShowWaypointIndicators, "checkWaypointShowWaypointIndicators", false);
    m_checkCurrentPlanetOnly->SetChecked(false, true);
    m_checkSingleWaypointMode->SetChecked(host.getSingleWaypointModeDefault(), true);
    m_checkShowWaypointIndicators->SetChecked(host.getShowWaypointIndicators(), true);

    UIPage *infoPage = nullptr;
    getCodeDataObject(TUIPage, infoPage, "info", false);
    m_window = host.createContainerWindow(*infoPage, 0);
    if (m_window)
        m_window->fetch();

    UIPage *containerWaypoints = nullptr;
    getCodeDataObject(TUIPage, containerWaypoints, "containerWaypoints", false);                                         // Fatal
    m_viewers[0] = host.createViewer(*containerWaypoints, 4);
    if (m_viewers[0])
        m_viewers[0]->getMediator()->fetch();
    m_providerWaypoints->setFilter(m_filterWps);
    if (m_viewers[0])
        m_viewers[0]->setProvider(m_providerWaypoints);

    UIPage *containerData = nullptr;
    getCodeDataObject(TUIPage, containerData, "containerData", false);
    m_viewers[1] = host.createViewer(*containerData, 1);
    if (m_viewers[1])
        m_viewers[1]->getMediator()->fetch();
    m_providerData->setFilter(m_filterData);
    if (m_viewers[1])
        m_viewers[1]->setProvider(m_providerData);

    UIPage *containerPoi = nullptr;
    getCodeDataObject(TUIPage, containerPoi, "containerPoi", false);
    m_viewers[2] = host.createViewer(*containerPoi, 5);
    if (m_viewers[2])
    {
        m_viewers[2]->setOwnedByUI(true);                                                                                // *(char *)(viewer + 0xfc) = 1 (the poi objects are made by the UI)
        m_viewers[2]->getMediator()->fetch();
    }
    m_providerPoi->setFilter(m_filterPoi);
    if (m_viewers[2])
        m_viewers[2]->setProvider(m_providerPoi);

    UIPage *containerDraft = nullptr;
    getCodeDataObject(TUIPage, containerDraft, "containerDraft", false);                                                 // Fatal
    m_viewers[3] = host.createViewer(*containerDraft, 3);
    if (m_viewers[3])
    {
        // *(char *)(viewer + 0xfc) = 1.  The draft schematic objects are made by DraftSchematicInfo (not in the world, in no container), so the viewer of every icon
        // has to alter them (getViewerForObject(1)): an appearance with levels (DetailAppearance) shows no level, and so has no extent, until it is altered
        m_viewers[3]->setOwnedByUI(true);
        m_viewers[3]->getMediator()->fetch();
    }
    if (m_viewers[3] && m_providerDraft)
        m_viewers[3]->setProvider(m_providerDraft);

    if (m_window)
        for (int i = 0; i < 4; ++i)
            if (m_viewers[i])
                host.addViewerToWindow(*m_window, *m_viewers[i]);

    setContainer(DatapadExternals::hooks().getPlayerDatapad());
    registerMediatorObject(*m_tabs, true);
    registerMediatorObject(*m_buttonNewWaypoint, true);
    registerMediatorObject(*m_checkCurrentPlanetOnly, true);
    registerMediatorObject(*m_checkSingleWaypointMode, true);
    registerMediatorObject(*m_checkShowWaypointIndicators, true);
    setState(MS_closeable);                                                                                              // states |= 4
    setState(MS_closeDeactivates);                                                                                       // states |= 0x4000
}

SwgCuiDataStorage::~SwgCuiDataStorage()
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    delete m_container;
    m_container = nullptr;
    delete m_callback;
    m_callback = nullptr;
    m_capacityBar = nullptr;
    m_capacityLabel = nullptr;
    m_capacityBarWp = nullptr;
    m_capacityLabelWp = nullptr;
    m_buttonNewWaypoint = nullptr;
    m_tabs = nullptr;
    m_checkCurrentPlanetOnly = nullptr;
    m_checkSingleWaypointMode = nullptr;
    m_checkShowWaypointIndicators = nullptr;
    if (m_window)
    {
        for (int i = 0; i < 4; ++i)
            if (m_viewers[i])
                host.removeViewerFromWindow(*m_window, *m_viewers[i]);
        m_window->release();
        m_window = nullptr;
    }
    for (int i = 0; i < 4; ++i)
    {
        if (m_viewers[i])
        {
            m_viewers[i]->setProvider(nullptr);
            m_viewers[i]->getMediator()->release();
            m_viewers[i] = nullptr;
        }
    }
    m_providerWaypoints->setFilter(nullptr);
    delete m_providerWaypoints;
    m_providerWaypoints = nullptr;
    m_providerData->setFilter(nullptr);
    delete m_providerData;
    m_providerData = nullptr;
    m_providerPoi->setFilter(nullptr);
    delete m_providerPoi;
    m_providerPoi = nullptr;
    if (m_providerDraft)
        m_providerDraft->setFilter(nullptr);
    delete m_providerDraft;
    m_providerDraft = nullptr;
    delete m_filterWps;
    m_filterWps = nullptr;
    delete m_filterData;
    m_filterData = nullptr;
    delete m_filterPoi;
    m_filterPoi = nullptr;
    delete m_showGroupReceiver;
    m_showGroupReceiver = nullptr;
}

void SwgCuiDataStorage::performActivate()
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    host.addPreferencesReceiver(*m_showGroupReceiver);
    updateGroupWaypointsTab();
    if (m_window)
        m_window->activate(nullptr);
    OnTabbedPaneChanged(m_tabs);                                                                                         // UIEventCallback slot 22
    CuiManager::requestPointer(true);
    m_callback->connect(*this, &SwgCuiDataStorage::onContainerChanged, static_cast<ClientObject::Messages::AddedToContainer *>(nullptr));
    m_callback->connect(*this, &SwgCuiDataStorage::onContainerChanged, static_cast<ClientObject::Messages::RemovedFromContainer *>(nullptr));
    setContainer(DatapadExternals::hooks().getPlayerDatapad());
    updateCapacity();
    removeState(MS_settingsLoaded);                                                                                      // states &= ~0x20000
}

void SwgCuiDataStorage::performDeactivate()
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    host.removePreferencesReceiver(*m_showGroupReceiver);
    m_callback->disconnect(*this, &SwgCuiDataStorage::onContainerChanged, static_cast<ClientObject::Messages::AddedToContainer *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiDataStorage::onContainerChanged, static_cast<ClientObject::Messages::RemovedFromContainer *>(nullptr));
    if (m_window)
        m_window->deactivate();

    // the view mode of the viewer that was on screen is handed to the others
    SwgCuiDatapadViewer *const v0 = m_viewers[0];
    SwgCuiDatapadViewer *const v1 = m_viewers[1];
    SwgCuiDatapadViewer *const v2 = m_viewers[2];
    SwgCuiDatapadViewer *const v3 = m_viewers[3];
    if (v0 && v1 && v2 && v3)
    {
        int mode = 0;
        SwgCuiDatapadViewer *last = v3;
        if (!v1->getMediator()->isActive())                                                                              // (states +0x1c & 0x800)
        {
            if (v3->getMediator()->isActive())
            {
                v0->setViewMode(v3->getViewMode());
                v1->setViewMode(v3->getViewMode());
                mode = v3->getViewMode();
                last = v2;
            }
            else if (!v2->getMediator()->isActive())
            {
                v1->setViewMode(v0->getViewMode());
                v2->setViewMode(v2->getViewMode());
                mode = v0->getViewMode();
            }
            else
            {
                v0->setViewMode(v2->getViewMode());
                v1->setViewMode(v2->getViewMode());
                mode = v2->getViewMode();
            }
        }
        else
        {
            v0->setViewMode(v1->getViewMode());
            v2->setViewMode(v1->getViewMode());
            mode = v1->getViewMode();
        }
        last->setViewMode(mode);
    }
    for (int i = 0; i < 4; ++i)
        if (m_viewers[i])
            m_viewers[i]->getMediator()->deactivate();
    CuiManager::requestPointer(false);
}

void SwgCuiDataStorage::OnButtonPressed(UIWidget *context)
{
    if (context != m_buttonNewWaypoint)
        return;
    Object *const player = SwgCuiDatapadHost::get().getClientPlayer();
    if (!player)
        return;
    SwgCuiDatapadHost::get().createWaypointAtPlayer(player->getTransform_o2w().getPosition_p());                         // the transform's position (+0xc, +0x1c, +0x2c)
}

void SwgCuiDataStorage::handleCheckbox(UIWidget *context)
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    if (context == m_checkCurrentPlanetOnly)
    {
        m_filterWps->m_currentPlanetOnly = m_checkCurrentPlanetOnly->IsChecked();                                        // +8 = checkbox +0x108
    }
    else if (context == m_checkSingleWaypointMode)
    {
        m_filterWps->m_singleWaypointMode = m_checkSingleWaypointMode->IsChecked();                                      // +10
        ClientObject *const selected = m_viewers[0] ? m_viewers[0]->getLastSelectedObject() : nullptr;
        host.setSingleWaypointMode(m_checkSingleWaypointMode->IsChecked(), selected, false);
    }
    else if (context == m_checkShowWaypointIndicators)
    {
        host.setShowWaypointIndicators(m_checkShowWaypointIndicators->IsChecked());
        return;
    }
    else
        return;
    m_providerWaypoints->updateObjectVector();
    m_providerWaypoints->setContentDirty(true);
    m_providerWaypoints->setProviderDirty(true);
}

void SwgCuiDataStorage::OnCheckboxSet(UIWidget *context)
{
    handleCheckbox(context);
}

void SwgCuiDataStorage::OnCheckboxUnset(UIWidget *context)
{
    handleCheckbox(context);
}

void SwgCuiDataStorage::OnTabbedPaneChanged(UIWidget *context)
{
    if (context != m_tabs)
        return;
    SwgCuiDatapadViewer *target = nullptr;
    SwgCuiDatapadViewer *others[3] = { nullptr, nullptr, nullptr };
    const long tab = m_tabs->GetActiveTab();                                                                             // +0x134
    if (tab == 0 || tab == 1)
    {
        m_filterWps->m_groupWaypoints = tab == 1;                                                                        // *(filter + 9)
        m_providerWaypoints->updateObjectVector();
        m_providerWaypoints->setContentDirty(true);
        m_providerWaypoints->setProviderDirty(true);
        target = m_viewers[0];
        others[0] = m_viewers[1];
        others[1] = m_viewers[2];
        others[2] = m_viewers[3];
    }
    else if (tab == 2)
    {
        target = m_viewers[1];
        others[0] = m_viewers[0];
        others[1] = m_viewers[2];
        others[2] = m_viewers[3];
    }
    else if (tab == 3)
    {
        target = m_viewers[2];
        others[0] = m_viewers[0];
        others[1] = m_viewers[1];
        others[2] = m_viewers[3];
    }
    else if (tab == 4)
    {
        target = m_viewers[3];
        others[0] = m_viewers[0];
        others[1] = m_viewers[1];
        others[2] = m_viewers[2];
    }
    else
        return;                                                                                                          // the original would activate a null viewer here
    for (int i = 0; i < 3; ++i)
    {
        if (!others[i])
            continue;
        if (others[i]->getMediator()->isActive() && target)                                                              // (states +0x1c & 0x800)
            target->setViewMode(others[i]->getViewMode());
        others[i]->getMediator()->deactivate();
    }
    if (target)
        target->getMediator()->activate(nullptr);
}

void SwgCuiDataStorage::setContainer(ClientObject *container)
{
    const std::string noSlot;
    if (m_viewers[1])
        m_viewers[1]->setContainerObject(container, noSlot);
    if (m_viewers[0])
        m_viewers[0]->setContainerObject(container, noSlot);
    if (!container)
        *m_container = NetworkId::cms_invalid;
    else
        *m_container = CachedNetworkId(*container);
    updateCapacity();
}

void SwgCuiDataStorage::onContainerChanged(const std::pair<ClientObject *, ClientObject *> &msg)
{
    if (!m_viewers[1])
        return;
    const ClientObject *const shown = m_viewers[1]->getContainerObject();
    if (!shown || !msg.first)
        return;
    if (shown->getNetworkId() == msg.first->getNetworkId())
        updateCapacity();
}

void SwgCuiDataStorage::updateCapacity()
{
    if (!m_viewers[1])
        return;
    const ClientObject *const container = m_viewers[1]->getContainerObject();
    if (!container)
        return;
    const VolumeContainer *const volume = SwgCuiContainerInterface::getVolumeContainer(*container);
    if (!volume)
        return;
    const int total = volume->getTotalVolume();                                                                          // +0x24
    const int current = volume->getCurrentVolume();                                                                      // +0x20
    float ratio = 0.0f;
    if (total < 0 || current < 0)
        Warning(cs_capacityWarning, total, current);
    else if (total != 0)
    {
        // fild / fidiv / fstp dword: at PC_24 the quotient is rounded once to 24 bits (div24, not a double quotient rounded again)
        const X87::Rounder q;
        ratio = static_cast<float>(q.pc24() ? X87::div24(static_cast<double>(current), static_cast<double>(total)) : static_cast<double>(current) / static_cast<double>(total));
    }
    // imul eax, eax, 0x64 (32-bit, wraps) / cdq / idiv
    const int percent = total != 0 ? static_cast<int>(static_cast<uint32_t>(current) * 100u) / total : 0;
    char text[0x20];
    std::snprintf(text, sizeof(text), cs_capacityFormat, percent, current, total);                                       // "%3d%% (%d/%d)" into a 0x20 byte buffer

    m_capacityBar->SetWidth(capacityBarWidth(*m_capacityBar, ratio));                                                    // vtable +0x7c
    m_capacityLabel->SetPreLocalized(true);
    m_capacityLabel->SetLocalText(SwgCuiDatapadUtil::widen(text));
    m_capacityBarWp->SetWidth(capacityBarWidth(*m_capacityBarWp, ratio));
    m_capacityLabelWp->SetPreLocalized(true);
    m_capacityLabelWp->SetLocalText(SwgCuiDatapadUtil::widen(text));
}

void SwgCuiDataStorage::updateGroupWaypointsTab()
{
    UIButton *const tab = m_tabs->GetTabButton(1);
    if (!tab)
        return;
    const bool visible = tab->IsVisible();
    const bool wanted = SwgCuiDatapadHost::get().getShowGroupWaypointsTab();
    if (visible == wanted)
        return;
    if (visible && m_tabs->GetActiveTab() == 1)
        m_tabs->SetActiveTab(0);
    tab->SetVisible(!visible);                                                                                           // vtable +0xb4
    tab->SetEnabled(!visible);
    m_tabs->SetSize(m_tabs->GetSize());                                                                                  // vtable +0x78 with the size at +0x34
}

void SwgCuiDataStorage::saveViewerSettings(SwgCuiDatapadViewer *viewer, const char *columnKey, const char *selectionKey) const
{
    if (!viewer)
        return;
    int column = 0;
    int selection = 0;
    viewer->getSortSettings(column, selection);
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    host.settingsSaveInteger(getMediatorDebugName(), columnKey, column);
    host.settingsSaveInteger(getMediatorDebugName(), selectionKey, selection);
}

void SwgCuiDataStorage::loadViewerSettings(SwgCuiDatapadViewer *viewer, const char *columnKey, const char *selectionKey)
{
    if (!viewer)
        return;
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    if (!host.getLoadListSettings())
        return;
    int column = viewer->getSortColumn();
    int selection = 0;
    host.settingsLoadInteger(getMediatorDebugName(), columnKey, column);
    host.settingsLoadInteger(getMediatorDebugName(), selectionKey, selection);
    viewer->setSortSettings(column, selection);
}

void SwgCuiDataStorage::saveSettings() const
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    host.settingsSaveInteger(getMediatorDebugName(), cs_keyTabSelection, static_cast<int>(m_tabs->GetActiveTab()));
    host.settingsSaveBoolean(getMediatorDebugName(), cs_keyCurrentPlanetOnly, m_checkCurrentPlanetOnly->IsChecked());
    host.settingsSaveBoolean(getMediatorDebugName(), cs_keySingleWaypointMode, m_checkSingleWaypointMode->IsChecked());
    saveViewerSettings(m_viewers[0], cs_keyWaypointsColumn, cs_keyWaypointsSelection);
    saveViewerSettings(m_viewers[1], cs_keyDataColumn, cs_keyDataSelection);
    saveViewerSettings(m_viewers[2], cs_keyPoiColumn, cs_keyPoiSelection);
    saveViewerSettings(m_viewers[3], cs_keyDraftColumn, cs_keyDraftSelection);
    CuiMediator::saveSettings();
}

void SwgCuiDataStorage::loadSettings()
{
    SwgCuiDatapadHost &host = SwgCuiDatapadHost::get();
    bool value = false;
    if (host.settingsLoadBoolean(getMediatorDebugName(), cs_keyCurrentPlanetOnly, value))
    {
        m_checkCurrentPlanetOnly->SetChecked(value, true);
        if (!value)
            OnCheckboxUnset(m_checkCurrentPlanetOnly);                                                                   // callback slot 13
        else
            OnCheckboxSet(m_checkCurrentPlanetOnly);                                                                     // callback slot 12
    }
    bool singleMode = host.getSingleWaypointModeDefault();
    if (host.settingsLoadBoolean(getMediatorDebugName(), cs_keySingleWaypointMode, singleMode))
    {
        m_checkSingleWaypointMode->SetChecked(singleMode, true);
        if (!singleMode)
            OnCheckboxUnset(m_checkSingleWaypointMode);
        else
            OnCheckboxSet(m_checkSingleWaypointMode);
    }
    loadViewerSettings(m_viewers[0], cs_keyWaypointsColumn, cs_keyWaypointsSelection);
    loadViewerSettings(m_viewers[1], cs_keyDataColumn, cs_keyDataSelection);
    loadViewerSettings(m_viewers[2], cs_keyPoiColumn, cs_keyPoiSelection);
    loadViewerSettings(m_viewers[3], cs_keyDraftColumn, cs_keyDraftSelection);
    int tab = 0;
    if (host.settingsLoadInteger(getMediatorDebugName(), cs_keyTabSelection, tab))
    {
        m_tabs->SetActiveTab(tab);
        updateGroupWaypointsTab();
        OnTabbedPaneChanged(m_tabs);                                                                                     // callback slot 22
    }
    m_checkShowWaypointIndicators->SetChecked(host.getShowWaypointIndicators(), true);
    ClientObject *const selected = m_viewers[0] ? m_viewers[0]->getLastSelectedObject() : nullptr;
    host.setSingleWaypointMode(m_checkSingleWaypointMode->IsChecked(), selected, true);
    CuiMediator::loadSettings();
}
