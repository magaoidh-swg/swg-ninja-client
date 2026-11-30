// SwgCuiClusterSelection.cpp -- see SwgCuiClusterSelection.h.
#include "SwgCuiClusterSelection.h"

#include "CuiLoginManager.h"
#include "CuiMediatorHost.h"
#include "Fatal.h"
#include "Message.h"
#include "Random.h"
#include "SwgCuiLoginConfig.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginUtil.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UITableModelDefault.h"
#include "UIWidget.h"

#include <algorithm>
#include <cstdio>

namespace
{
    SwgCuiLoginHost::Services &host() { return SwgCuiLoginHost::services(); }

    float s_nextRefreshTime = 0.0f;                    // the next time update() refreshes the rows (seconds, game elapsed time)
    const bool s_debugPopulationNumbers = false;       // never set in the retail build (the debug flag registration is compiled out)

    const UILowerString clusterIdProperty("ClusterId");
    const UILowerString oldValueProperty("OldValue");

    float elapsedTime()
    {
        const CuiMediatorHost::Services &s = CuiMediatorHost::services();
        return s.getElapsedTime ? s.getElapsedTime() : 0.0f;
    }

    int randomValue()
    {
        if (host().random)
            return host().random();
        return Random::isInstalled() ? Random::random() : 0;
    }

    int getLastSelectedRow(UIWidget &table)
    {
        if (host().tableGetLastSelectedRow)
            return host().tableGetLastSelectedRow(table);
        SwgCuiLoginHost::reportUnimplemented("UITable::GetLastSelectedRow (hook not installed)");
        return -1;
    }

    void selectRow(UIWidget &table, int row)
    {
        if (host().tableSelectRow)
            host().tableSelectRow(table, row);
        else
            SwgCuiLoginHost::reportUnimplemented("UITable::SelectRow (hook not installed)");
    }

    void setIgnoreDataChanges(UIWidget &table, bool b)
    {
        if (host().tableSetIgnoreDataChanges)
            host().tableSetIgnoreDataChanges(table, b);
        else
            SwgCuiLoginHost::reportUnimplemented("UITable::SetIgnoreDataChanges (hook not installed)");
    }

    void setIgnoreSortingChanges(UIWidget &table, bool b)
    {
        if (host().tableSetIgnoreSortingChanges)
            host().tableSetIgnoreSortingChanges(table, b);
        else
            SwgCuiLoginHost::reportUnimplemented("UITable::SetIgnoreSortingChanges (hook not installed)");
    }

    void infoBox(const char *uiTextId) { SwgCuiLoginHost::createInfoBox(SwgCuiLoginUtil::uiText(uiTextId)); }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiClusterSelection::SwgCuiClusterSelection(UIPage &page)
: CuiMediator("SwgCuiClusterSelection", page),
  UIEventCallback(),
  m_receiver(*this, &SwgCuiClusterSelection::receiveMessage),
  m_buttonNext(nullptr),
  m_buttonPrev(nullptr),
  m_box(nullptr),
  m_launcherClusterSelected(false),
  m_table(nullptr),
  m_model(nullptr),
  m_sampleBar(nullptr),
  m_connectionReady(false),
  m_callback(new MessageDispatch::Callback),
  m_connectionPending(false),
  m_dropConnection(false),
  m_requestedClusterId(0),
  m_elapsed(0.0f),
  m_refreshing(false)
{
    getCodeDataObject(TUIButton, m_buttonNext, "buttonNext", false);
    getCodeDataObject(TUIButton, m_buttonPrev, "buttonPrev", false);
    getCodeDataObject(TUITable, m_table, "table", false);
    if (host().tableGetModel)
        m_model = host().tableGetModel(*m_table);                            // *(table + 0x120)
    else
        SwgCuiLoginHost::reportUnimplemented("UITable::GetTableModel (*(table + 0x120)) (hook not installed)");
    if (m_model)
        m_model->Attach(nullptr);                                            // vtable +0x10
    m_table->SetVisible(true);
    getCodeDataObject(TUIPage, m_sampleBar, "sampleBar", false);
    m_sampleBar->SetVisible(false);
}

SwgCuiClusterSelection::~SwgCuiClusterSelection()
{
    m_callback.reset();
    clearBars();
    m_buttonNext = nullptr;
    m_buttonPrev = nullptr;
    m_box = nullptr;
    m_table = nullptr;
    m_sampleBar = nullptr;
    if (m_model)
        m_model->Detach(nullptr);                                            // vtable +0x14
    m_model = nullptr;
    m_receiver.disconnectAll();
}

void SwgCuiClusterSelection::clearBars()
{
    for (std::vector<UIBaseObject *>::iterator it = m_bars.begin(); it != m_bars.end(); ++it)
    {
        getPage().RemoveChild(*it);                                          // page vtable +0x44
        (*it)->Detach(nullptr);                                              // vtable +0x14
    }
    m_bars.clear();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiClusterSelection::performActivate()
{
    SwgCuiLoginHost::setJediOnlyCharacterCreation(false);
    m_elapsed = 0.0f;
    m_refreshing = false;
    m_connectionPending = false;
    m_dropConnection = false;
    m_requestedClusterId = 0;
    m_callback->connect(*this, &SwgCuiClusterSelection::onClusterConnection, static_cast<CuiLoginManager::Messages::ClusterConnection *>(nullptr));
    m_callback->connect(*this, &SwgCuiClusterSelection::onClusterStatusChanged, static_cast<CuiLoginManager::Messages::ClusterStatusChanged *>(nullptr));
    CuiLoginManager::disconnectFromCluster();
    m_receiver.connectToMessage("ConnectionClosed");
    setPointerInputActive(true);
    setKeyboardInputActive(true);
    setInputToggleActive(false);
    m_buttonNext->AddCallback(this);
    m_buttonPrev->AddCallback(this);
    m_table->AddCallback(this);
    updateTable();
    if (m_model)
    {
        m_model->sortOnColumn(COL_TIME_ZONE, UITableModel::SD_up);
        m_model->sortOnColumn(COL_POPULATION, UITableModel::SD_up);
        m_model->sortOnColumn(COL_STATUS, UITableModel::SD_up);
        m_model->clearSortingHistory();
    }
    setIsUpdating(true);
    SwgCuiLoginHost::signalTransitionReady("ClusterSelection");
}

void SwgCuiClusterSelection::performDeactivate()
{
    setIsUpdating(false);
    if (m_box)
        SwgCuiLoginHost::killBox(m_box);
    m_box = nullptr;
    m_callback->disconnect(*this, &SwgCuiClusterSelection::onClusterConnection, static_cast<CuiLoginManager::Messages::ClusterConnection *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiClusterSelection::onClusterStatusChanged, static_cast<CuiLoginManager::Messages::ClusterStatusChanged *>(nullptr));
    clearBars();
    m_receiver.disconnectAll();
    m_buttonNext->RemoveCallback(this);
    m_buttonPrev->RemoveCallback(this);
    m_table->RemoveCallback(this);
    CuiLoginManager::disablePings();
}

void SwgCuiClusterSelection::onClusterStatusChanged(bool)
{
    updateTable();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiClusterSelection::updateTable()
{
    if (host().getSinglePlayer && host().getSinglePlayer())
        CuiLoginManager::createSimulatedClusters();
    clearBars();
    if (!m_model)
        return;
    m_model->ClearData();
    std::vector<CuiLoginManager::ClusterInfo> clusters;
    CuiLoginManager::getClusters(clusters);
    const SwgCuiLoginConfig &config = SwgCuiLoginConfig::get();
    for (size_t i = 0; i < clusters.size(); ++i)
    {
        const CuiLoginManager::ClusterInfo &cluster = clusters[i];
        UIData *const nameCell = m_model->AppendCell(COL_NAME, cluster.name.c_str(), SwgCuiLoginUtil::narrowToUI(cluster.name));
        m_model->AppendCell(COL_TIME_ZONE, nullptr, UIString());
        m_model->AppendCell(COL_STATUS, nullptr, UIString());
        m_model->AppendCell(COL_POPULATION, nullptr, UIString());
        if (nameCell)
            nameCell->SetPropertyLong(clusterIdProperty, static_cast<long>(cluster.id));
        // the launcher named a central server: its cluster is selected and "Next" is pressed once
        if (!m_launcherClusterSelected && config.autoConnectToCentralServer)
        {
            if (cluster.name.size() == config.centralServerName.size() &&
                std::equal(cluster.name.begin(), cluster.name.end(), config.centralServerName.begin(),
                           [](char a, char b) { return (a >= 'A' && a <= 'Z' ? a + 32 : a) == (b >= 'A' && b <= 'Z' ? b + 32 : b); }))
            {
                m_launcherClusterSelected = true;
                const int row = m_model->GetRowCount() - 1;
                selectRow(*m_table, row);
                if (m_buttonNext)
                    m_buttonNext->Press();
                break;
            }
        }
    }
    updateTableRows();
}

int SwgCuiClusterSelection::timeZoneHours(int clusterTimeZone)
{
    int local = host().getLocalTimeZoneOffset ? host().getLocalTimeZoneOffset() : 0;
    int diff = local - clusterTimeZone;
    diff = diff < 0 ? -diff : diff;
    if (0xa8c0 < diff)
        diff = 0x15180 - diff;
    if (0 < diff)
        return diff / 0xe10;
    return diff;
}

void SwgCuiClusterSelection::markRecommended(UIData &data, bool recommended)
{
    static const char *const suffix = "\\>128\\#pcontrast1  (recommended)\\#.";
    static const char *const sortPrefix = "__";
    UIString value;
    if (!recommended)
    {
        if (data.GetProperty(oldValueProperty, value))
        {
            data.SetProperty(UITableModelDefault::DataProperties::Value, value);       // restore the plain name
            data.RemoveProperty(oldValueProperty);
            data.RemoveProperty(UITableModelDefault::DataProperties::SortValue);
        }
        return;
    }
    if (!data.HasProperty(oldValueProperty) && data.GetProperty(UITableModelDefault::DataProperties::Value, value))
    {
        data.SetProperty(oldValueProperty, value);
        value += SwgCuiLoginUtil::narrowToUI(suffix);
        data.SetProperty(UITableModelDefault::DataProperties::Value, value);
        value = SwgCuiLoginUtil::narrowToUI(sortPrefix) + value;
        data.SetProperty(UITableModelDefault::DataProperties::SortValue, value);
    }
}

void SwgCuiClusterSelection::updateTableRows()
{
    const bool wasRefreshing = m_refreshing;
    m_refreshing = true;
    if (!m_model)
        return;
    m_table->SetVisible(true);
    m_model->clearSortingHistory();
    const UITableModel::SortStateVector savedSortState = m_model->getSortStateVector();
    std::vector<CuiLoginManager::ClusterInfo> clusters;
    CuiLoginManager::getClusters(clusters);
    setIgnoreDataChanges(*m_table, true);

    const int maxPlayers = SwgCuiLoginConfig::get().maxPlayersPerCluster;
    const uint32_t lightLimit = static_cast<uint32_t>((maxPlayers * 0x32) / 100);
    const uint32_t mediumLimit = static_cast<uint32_t>((maxPlayers * 0x55) / 100);
    const uint32_t heavyLimit = static_cast<uint32_t>(maxPlayers);

    for (size_t i = 0; i < clusters.size(); ++i)
    {
        const CuiLoginManager::ClusterInfo &cluster = clusters[i];
        const int row = static_cast<int>(i);
        const int visualRow = m_model->GetVisualDataRowIndex(row);
        if (!m_model->GetCellDataLogical(row, COL_NAME))
            continue;

        // status column: text + the sort key / icon digit
        UIString statusText;
        UIString statusKey;
        if (!cluster.online)
        {
            statusText = SwgCuiLoginUtil::uiTextUI("server_offline");
            statusKey = SwgCuiLoginUtil::narrowToUI("4");
        }
        else if (!cluster.loading)
        {
            if (!cluster.locked)
            {
                statusText = SwgCuiLoginUtil::uiTextUI("server_online");
                statusKey = SwgCuiLoginUtil::narrowToUI(cluster.dontRecommend ? "1" : "0");
            }
            else
            {
                statusText = SwgCuiLoginUtil::uiTextUI("server_locked");
                statusKey = SwgCuiLoginUtil::narrowToUI("3");
            }
        }
        else
        {
            statusText = SwgCuiLoginUtil::uiTextUI("server_loading");
            statusKey = SwgCuiLoginUtil::narrowToUI("2");
        }
        m_model->SetValueAtText(visualRow, COL_STATUS, statusText);          // vtable +0x8c
        m_model->SetSortKeyAtString(visualRow, COL_STATUS, statusKey);
        m_model->SetValueAtInteger(visualRow, COL_TIME_ZONE, timeZoneHours(cluster.timeZone));    // vtable +0x9c

        // population column
        UIString populationKey;
        if (!cluster.online)
        {
            populationKey = SwgCuiLoginUtil::narrowToUI("4");
            m_model->SetValueAtText(visualRow, COL_POPULATION, UIString());
        }
        else
        {
            UIString populationText;
            if (!s_debugPopulationNumbers)
            {
                const uint32_t population = cluster.populationOnline;
                if (population < lightLimit)
                {
                    populationText = SwgCuiLoginUtil::uiTextUI("server_cluster_table_population_light");
                    populationKey = SwgCuiLoginUtil::narrowToUI("0");
                }
                else if (population < mediumLimit)
                {
                    populationText = SwgCuiLoginUtil::uiTextUI("server_cluster_table_population_medium");
                    populationKey = SwgCuiLoginUtil::narrowToUI("1");
                }
                else if (population < heavyLimit)
                {
                    populationText = SwgCuiLoginUtil::uiTextUI("server_cluster_table_population_heavy");
                    populationKey = SwgCuiLoginUtil::narrowToUI("2");
                }
                else
                {
                    populationText = SwgCuiLoginUtil::uiTextUI("server_cluster_table_population_full");
                    populationKey = SwgCuiLoginUtil::narrowToUI("3");
                }
            }
            else
            {
                char text[64];
                std::snprintf(text, sizeof(text), "%6d", static_cast<int>(cluster.populationOnline));
                populationText = SwgCuiLoginUtil::narrowToUI(text);
                std::snprintf(text, sizeof(text), "%06d", static_cast<int>(cluster.populationOnline));
                populationKey = SwgCuiLoginUtil::narrowToUI(text);
            }
            m_model->SetValueAtText(visualRow, COL_POPULATION, populationText);
        }
        m_model->SetSortKeyAtString(visualRow, COL_POPULATION, populationKey);
    }

    if (!wasRefreshing && m_refreshing)
    {
        // the first fill: default sort (time zone, population, status) and the recommended clusters
        m_model->sortOnColumn(COL_TIME_ZONE, UITableModel::SD_up);
        m_model->sortOnColumn(COL_POPULATION, UITableModel::SD_up);
        m_model->sortOnColumn(COL_STATUS, UITableModel::SD_up);
        const int rowCount = m_model->GetRowCount();
        int recommended = 0;
        int firstRecommended = -1;
        for (int row = 0; row < rowCount; ++row)
        {
            UIData *const data = m_model->GetCellDataVisual(row, COL_NAME);
            if (!data)
                continue;
            bool picked = false;
            if (recommended < 5)
            {
                long clusterId = 0;
                data->GetPropertyLong(clusterIdProperty, clusterId);
                CuiLoginManager::ClusterInfo *const ci = CuiLoginManager::findClusterInfo(static_cast<uint32_t>(clusterId));
                if (ci && ci->online && !ci->dontRecommend && !ci->loading && !ci->locked)
                {
                    const float score = ci->ping.getScore();
                    if (score <= 0.75f || lightLimit <= ci->populationOnline)
                    {
                        if (row == 0 && ci->populationOnline < mediumLimit)
                            picked = true;
                    }
                    else
                    {
                        const int r = randomValue();
                        if ((r % 2) != 0)
                            picked = true;
                    }
                    if (picked)
                    {
                        if (firstRecommended < 0)
                            firstRecommended = row;
                        ++recommended;
                    }
                }
            }
            markRecommended(*data, picked);
        }
        selectRow(*m_table, firstRecommended > 0 ? firstRecommended : 0);
    }
    else
    {
        setIgnoreSortingChanges(*m_table, true);
        m_model->setSortStateVector(savedSortState);
        setIgnoreSortingChanges(*m_table, false);
    }
    setIgnoreDataChanges(*m_table, false);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiClusterSelection::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonNext)
    {
        if (!m_model)
            return;
        const int row = getLastSelectedRow(*m_table);
        UIData *const data = m_model->GetCellDataVisual(row, COL_NAME);
        if (!data)
        {
            infoBox("server_err_no_cluster_selected");
            return;
        }
        long clusterId = 0;
        if (!data->GetPropertyLong(clusterIdProperty, clusterId))
            Warning("No clusterid");
        CuiLoginManager::ClusterInfo *const cluster = CuiLoginManager::findClusterInfo(static_cast<uint32_t>(clusterId));
        if (!cluster)
        {
            Warning("no clusterinfo");
            return;
        }
        if (!cluster->online)
        {
            infoBox("server_connection_unavailable");
            return;
        }
        if (cluster->loading)
        {
            infoBox("server_connection_loading");
            return;
        }
        if (cluster->locked)
        {
            infoBox("server_connection_locked");
            return;
        }
        if (!cluster->address.empty() && cluster->port != 0)
        {
            if (static_cast<uint32_t>(SwgCuiLoginConfig::get().maxPlayersPerCluster) <= cluster->populationOnline)
            {
                infoBox("server_cluster_full");
                return;
            }
            const uint32_t connected = CuiLoginManager::getConnectedClusterId();
            if (connected != 0)
            {
                if (connected == cluster->id)
                {
                    m_connectionReady = true;
                    return;
                }
                Warning("SwgCuiClusterSelection::requestAvatarSelection already connected to [%d], wants [%d], dropping", static_cast<int>(connected),
                        static_cast<int>(cluster->id));
                CuiLoginManager::disconnectFromCluster();
            }
            m_connectionPending = true;
            m_requestedClusterId = cluster->id;
            CuiLoginManager::connectToCluster(*cluster);
            if (m_box)
                SwgCuiLoginHost::killBox(m_box);
            m_box = SwgCuiLoginHost::createOkCancelBox(SwgCuiLoginUtil::uiText("server_connecting_central"));
            SwgCuiLoginHost::setBoxButtonsEnabled(m_box, true);
            SwgCuiLoginHost::connectBoxMessages(m_box, m_receiver);
            return;
        }
        infoBox("server_cluster_address_missing");
        return;
    }
    if (context == m_buttonPrev)
    {
        if (CuiLoginManager::getAvatarCount() == 0)
        {
            SwgCuiLoginHost::startTransition("ClusterSelection", "AvatarSelection");
            return;
        }
        if (host().disconnectConnectionServer)
            host().disconnectConnectionServer();
        else
            SwgCuiLoginHost::reportUnimplemented("GameNetwork::disconnectConnectionServer (hook not installed)");
        SwgCuiLoginHost::startTransition("ClusterSelection", "AvatarSelection");
    }
}

bool SwgCuiClusterSelection::OnMessage(UIWidget *context, const UIMessage &message)
{
    if (context == m_table && message.Type == UIMessage::LeftMouseDoubleClick)
    {
        if (m_model && m_model->GetCellDataVisual(getLastSelectedRow(*m_table), COL_NAME))
            m_buttonNext->Press();
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiClusterSelection::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    m_elapsed += deltaTimeSecs;
    if (m_dropConnection)
    {
        Warning("SwgCuiClusterSelection dropping cluster connection");
        CuiLoginManager::disconnectFromCluster();
        m_dropConnection = false;
        return;
    }
    if (!m_connectionReady)
    {
        const float now = elapsedTime();
        if (s_nextRefreshTime < now)
        {
            updateTableRows();
            s_nextRefreshTime = now + 2.0f;
        }
        return;
    }
    const uint32_t clusterId = CuiLoginManager::getConnectedClusterId();
    if (!CuiLoginManager::findClusterInfo(clusterId))
        Warning("no cluster [%d]", static_cast<int>(clusterId));
    else if (!CuiLoginManager::canCreateCharacter())
    {
        infoBox("server_character_creation_max_chars");
        m_dropConnection = true;
        m_connectionReady = false;
        return;
    }
    SwgCuiLoginHost::startTransition("ClusterSelection", "AvatarCreation");
    if (host().disconnectLoginServer)
        host().disconnectLoginServer();
    else
        SwgCuiLoginHost::reportUnimplemented("GameNetwork::disconnectLoginServer (hook not installed)");
    if (clusterId != 0)
        CuiLoginManager::setPingEnabled(clusterId, true);
    m_connectionReady = false;
}

void SwgCuiClusterSelection::onClusterConnection(bool canLogin)
{
    if (m_box)
        SwgCuiLoginHost::killBox(m_box);
    if (!canLogin)
    {
        infoBox("server_cluster_login_failed");
        return;
    }
    if (!m_connectionPending)
    {
        Warning("SwgCuiClusterSelection received unexpected cluster connection, dropping.");
        m_dropConnection = true;
        return;
    }
    m_connectionPending = false;
    const uint32_t connected = CuiLoginManager::getConnectedClusterId();
    if (connected != m_requestedClusterId)
    {
        Warning("SwgCuiClusterSelection received cluster connection to the wrong cluster [%d], wanted [%d], dropping.", static_cast<int>(connected),
                static_cast<int>(m_requestedClusterId));
        m_dropConnection = true;
        return;
    }
    const bool jedi = CuiLoginManager::canCreateJediCharacter();
    const bool regular = CuiLoginManager::canCreateRegularCharacter();
    SwgCuiLoginHost::setJediOnlyCharacterCreation(jedi && !regular);
    m_connectionReady = true;
}

void SwgCuiClusterSelection::receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message)
{
    if (!message.isType("ConnectionClosed") || (host().isTransitionActive && host().isTransitionActive()))
    {
        // a CuiMessageBox message: when the connecting box closed, forget it
        if (host().boxOfMessage && host().boxMessageKind && host().boxMessageKind(message) != SwgCuiLoginHost::BMK_notABoxMessage &&
            message.isType("CuiMessageBox::Messages::cLOSED") && host().boxOfMessage(message) == m_box)
            m_box = nullptr;
        return;
    }
    // the ConnectionClosed of the LOGIN connection (dynamic_cast<LoginConnection *>(emitter)) sends the user back to the avatar list
    if (!host().isLoginConnection || !host().isLoginConnection(source))
        return;
    SwgCuiLoginHost::startTransition("ClusterSelection", "AvatarSelection");
}
