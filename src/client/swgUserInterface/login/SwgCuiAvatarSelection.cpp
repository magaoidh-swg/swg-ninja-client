// SwgCuiAvatarSelection.cpp -- see SwgCuiAvatarSelection.h.
#include "SwgCuiAvatarSelection.h"

#include "CharacterMessages.h"
#include "CuiCachedAvatarManager.h"
#include "CuiLoadingManager.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "Fatal.h"
#include "LoginMessages.h"
#include "Message.h"
#include "SwgCuiDeleteAvatarConfirmation.h"
#include "SwgCuiLoginConfig.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginUtil.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITableModelDefault.h"

#include <algorithm>

namespace
{
    SwgCuiLoginHost::Services &host() { return SwgCuiLoginHost::services(); }

    CuiLoginManagerAvatarInfo s_deleteAvatar;
    bool s_firstTableFillDone = false;

    const UILowerString clusterIdProperty("ClusterId");
    const UILowerString avatarNetworkIdProperty("AvatarNetworkId");
    const UILowerString defaultViewerPitchProperty("DefaultViewerPitch");
    const UILowerString defaultViewerYawProperty("DefaultViewerYaw");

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

    void infoBox(const char *uiTextId) { SwgCuiLoginHost::createInfoBox(SwgCuiLoginUtil::uiText(uiTextId)); }

    // UIText::Clear -> the (pre-localized) text becomes empty
    void clearText(UIText &text)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }

    bool iequals(const std::string &a, const std::string &b)
    {
        if (a.size() != b.size())
            return false;
        for (size_t i = 0; i < a.size(); ++i)
        {
            const char ca = (a[i] >= 'A' && a[i] <= 'Z') ? static_cast<char>(a[i] + 32) : a[i];
            const char cb = (b[i] >= 'A' && b[i] <= 'Z') ? static_cast<char>(b[i] + 32) : b[i];
            if (ca != cb)
                return false;
        }
        return true;
    }

    void gameNetworkFlag(bool b)
    {
        if (host().setCharacterSelectedFlag)
            host().setCharacterSelectedFlag(b);
        else
            SwgCuiLoginHost::reportUnimplemented("GameNetwork +0x54 flag (hook not installed)");
    }
}

CuiLoginManagerAvatarInfo &SwgCuiAvatarSelection::deleteAvatar()
{
    return s_deleteAvatar;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiAvatarSelection::SwgCuiAvatarSelection(UIPage &page)
: CuiMediator("SwgCuiAvatarSelection", page),
  UIEventCallback(),
  m_receiver(*this, &SwgCuiAvatarSelection::receiveMessage),
  m_buttonNext(nullptr),
  m_buttonPrev(nullptr),
  m_buttonCreate(nullptr),
  m_buttonDelete(nullptr),
  m_textName(nullptr),
  m_table(nullptr),
  m_model(nullptr),
  m_viewer(nullptr),
  m_box0(nullptr),
  m_box1(nullptr),
  m_box2(nullptr),
  m_deletePendingAfterReconnect(false),
  m_loginConnectionWanted(false),
  m_nextPendingAfterReconnect(false),
  m_createPendingAfterReconnect(false),
  m_autoActionsDone(false),
  m_selectionRequestPending(false),
  m_callback(new MessageDispatch::Callback),
  m_deleteInFlight(false),
  m_selectionChangedCountdown(0),
  m_waitingForClusterConnection(false),
  m_dropClusterConnection(false),
  m_requestedClusterId(0),
  m_secondsSinceSelect(0.0f),
  m_waitingForScene(false),
  m_firstRefresh(true),
  m_deleteConfirmationPage(nullptr),
  m_deleteConfirmation(nullptr)
{
    getCodeDataObject(TUIWidget, m_viewer, "ViewerWidget", false);
    m_viewer->SetLocalTooltip(SwgCuiLoginUtil::uiTextUI("tooltip_viewer_3d_controls"));
    // the viewer's current camera pitch / yaw become the defaults performActivate restores
    if (host().viewerGetCameraPitch)
        m_viewer->SetPropertyFloat(defaultViewerPitchProperty, host().viewerGetCameraPitch(*m_viewer));
    if (host().viewerGetCameraYaw)
        m_viewer->SetPropertyFloat(defaultViewerYawProperty, host().viewerGetCameraYaw(*m_viewer));
    getCodeDataObject(TUIText, m_textName, "textName", false);
    getCodeDataObject(TUIButton, m_buttonNext, "buttonNext", false);
    getCodeDataObject(TUIButton, m_buttonPrev, "buttonPrev", false);
    getCodeDataObject(TUIButton, m_buttonCreate, "buttonCreate", false);
    getCodeDataObject(TUIButton, m_buttonDelete, "buttonDelete", false);
    getCodeDataObject(TUIPage, m_deleteConfirmationPage, "deleteConfirmation", false);
    m_deleteConfirmationPage->SetVisible(false);
    m_deleteConfirmation = new SwgCuiDeleteAvatarConfirmation(*m_deleteConfirmationPage);
    m_deleteConfirmation->fetch();
    getCodeDataObject(TUITable, m_table, "table", false);
    m_table->SetVisible(false);
    m_table->SetVisible(true);
    if (host().tableGetModel)
        m_model = host().tableGetModel(*m_table);
    else
        SwgCuiLoginHost::reportUnimplemented("UITable::GetTableModel (*(table + 0x120)) (hook not installed)");
    if (m_model)
        m_model->ClearData();
    selectRow(*m_table, -1);
}

SwgCuiAvatarSelection::~SwgCuiAvatarSelection()
{
    if (m_deleteConfirmation)
        m_deleteConfirmation->release();
    m_deleteConfirmation = nullptr;
    m_buttonNext = nullptr;
    m_buttonPrev = nullptr;
    m_buttonCreate = nullptr;
    m_buttonDelete = nullptr;
    m_table = nullptr;
    m_textName = nullptr;
    m_viewer = nullptr;
    m_receiver.disconnectAll();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarSelection::performActivate()
{
    SwgCuiLoginHost::setJediOnlyCharacterCreation(false);
    s_deleteAvatar.clear();
    m_waitingForScene = false;
    m_secondsSinceSelect = 0.0f;
    clearText(*m_textName);
    selectRow(*m_table, -1);
    gameNetworkFlag(false);
    m_dropClusterConnection = false;
    m_waitingForClusterConnection = false;
    m_selectionRequestPending = false;
    m_deleteInFlight = false;
    m_deletePendingAfterReconnect = false;
    m_nextPendingAfterReconnect = false;
    m_createPendingAfterReconnect = false;
    m_loginConnectionWanted = false;
    m_deleteTarget.clear();
    CuiLoginManager::disablePings();
    m_callback->connect(*this, &SwgCuiAvatarSelection::onClusterConnection, static_cast<CuiLoginManager::Messages::ClusterConnection *>(nullptr));
    m_callback->connect(*this, &SwgCuiAvatarSelection::onClusterStatusChanged, static_cast<CuiLoginManager::Messages::ClusterStatusChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiAvatarSelection::onAvatarListChanged, static_cast<CuiLoginManager::Messages::AvatarListChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiAvatarSelection::onDeleteConfirmed,
                        static_cast<SwgCuiDeleteAvatarConfirmation::Message::DeleteAvatarConfirmation *>(nullptr));
    setPointerInputActive(true);
    setKeyboardInputActive(true);
    m_buttonNext->AddCallback(this);
    m_buttonPrev->AddCallback(this);
    m_buttonCreate->AddCallback(this);
    m_buttonDelete->AddCallback(this);
    m_table->AddCallback(this);
    m_receiver.connectToMessage("GameConnectionOpened");
    m_receiver.connectToMessage("DeleteCharacterReplyMessage");
    m_receiver.connectToMessage("CuiLoadingManager::FullscreenLoadingDisabled");
    m_receiver.connectToMessage("Game::SCENE_CHANGED");
    float value = 0.0f;
    if (m_viewer->GetPropertyFloat(defaultViewerPitchProperty, value) && host().viewerSetCameraPitch)
        host().viewerSetCameraPitch(*m_viewer, value);
    if (m_viewer->GetPropertyFloat(defaultViewerYawProperty, value) && host().viewerSetCameraYaw)
        host().viewerSetCameraYaw(*m_viewer, value);
    m_buttonCreate->SetEnabled(true);
    if (host().viewerSetDisabled)
        host().viewerSetDisabled(*m_viewer, false);
    clearTableAndViewer();
    refresh(false);
    m_table->SetEnabled(true);
    m_table->SetFocus();
    setIsUpdating(true);
    SwgCuiLoginHost::signalTransitionReady("AvatarSelection");
}

void SwgCuiAvatarSelection::performDeactivate()
{
    m_receiver.disconnectFromMessage("GameConnectionOpened");
    m_receiver.disconnectFromMessage("DeleteCharacterReplyMessage");
    m_receiver.disconnectFromMessage("CuiLoadingManager::FullscreenLoadingDisabled");
    m_receiver.disconnectFromMessage("Game::SCENE_CHANGED");
    m_autoActionsDone = true;
    m_callback->disconnect(*this, &SwgCuiAvatarSelection::onClusterStatusChanged, static_cast<CuiLoginManager::Messages::ClusterStatusChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiAvatarSelection::onClusterConnection, static_cast<CuiLoginManager::Messages::ClusterConnection *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiAvatarSelection::onAvatarListChanged, static_cast<CuiLoginManager::Messages::AvatarListChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiAvatarSelection::onDeleteConfirmed,
                           static_cast<SwgCuiDeleteAvatarConfirmation::Message::DeleteAvatarConfirmation *>(nullptr));
    setIsUpdating(false);
    clearTableAndViewer();
    if (m_box0)
        SwgCuiLoginHost::killBox(m_box0);
    if (m_box1)
        SwgCuiLoginHost::killBox(m_box1);
    if (m_box2)
        SwgCuiLoginHost::killBox(m_box2);
    m_box0 = nullptr;
    m_box1 = nullptr;
    m_box2 = nullptr;
    if (host().viewerSetDisabled)
        host().viewerSetDisabled(*m_viewer, true);
    m_receiver.disconnectAll();
    m_buttonNext->RemoveCallback(this);
    m_buttonPrev->RemoveCallback(this);
    m_buttonCreate->RemoveCallback(this);
    m_buttonDelete->RemoveCallback(this);
    m_table->RemoveCallback(this);
    if (host().viewerClear)
        host().viewerClear(*m_viewer);
}

void SwgCuiAvatarSelection::clearTableAndViewer()
{
    if (m_model)
        m_model->ClearData();
    if (host().viewerClear)
        host().viewerClear(*m_viewer);
    else
        SwgCuiLoginHost::reportUnimplemented("CuiWidget3dObjectListViewer clear (hook not installed)");
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool SwgCuiAvatarSelection::isAutoSelect() const
{
    const SwgCuiLoginConfig &config = SwgCuiLoginConfig::get();
    if (config.nextAutoConnectToGameServer)
        return true;
    if (!m_autoActionsDone)
    {
        if (config.autoConnectToGameServer)
            return true;
        if (!config.launcherAvatarName.empty())
            return true;
    }
    return false;
}

void SwgCuiAvatarSelection::addRow(const CuiLoginManagerAvatarInfo &avatar)
{
    if (!m_model)
        return;
    const int rows = m_model->GetRowCount();
    for (int r = 0; r < rows; ++r)
    {
        UIData *const existing = m_model->GetCellDataLogical(r, COL_NAME);
        std::string idString;
        long existingCluster = 0;
        if (existing && existing->GetPropertyNarrow(avatarNetworkIdProperty, idString) && existing->GetPropertyLong(clusterIdProperty, existingCluster) &&
            avatar.clusterId == static_cast<uint32_t>(existingCluster) && NetworkId(idString) == avatar.networkId)
            return;                                                          // already listed
    }
    const std::string narrowName = Unicode::wideToNarrow(avatar.name);
    UIData *const nameCell = m_model->AppendCell(COL_NAME, narrowName.c_str(), SwgCuiLoginUtil::toUIString(avatar.name));
    if (nameCell)
    {
        nameCell->SetPropertyNarrow(avatarNetworkIdProperty, avatar.networkId.getValueString());
        nameCell->SetPropertyLong(clusterIdProperty, static_cast<long>(avatar.clusterId));
    }
    const CuiLoginManager::ClusterInfo *const cluster = CuiLoginManager::findClusterInfo(avatar.clusterId);
    if (!cluster)
        Warning("Unable to load cluster info for cluster %d, requested by avatar [%s], %s", static_cast<int>(avatar.clusterId), narrowName.c_str(),
                avatar.networkId.getValueString().c_str());
    m_model->AppendCell(COL_CLUSTER, narrowName.c_str(), cluster ? SwgCuiLoginUtil::narrowToUI(cluster->name) : UIString());     // 0x11 branch
    UIString planetText;
    if (!avatar.planet.empty())
        planetText = SwgCuiLoginUtil::toUIString(StringId("planet_n", avatar.planet).localize());
    m_model->AppendCell(COL_PLANET, narrowName.c_str(), planetText);
    UIString statusText;
    if (cluster)
    {
        if (!cluster->online)
            statusText = SwgCuiLoginUtil::uiTextUI("server_offline");
        else if (cluster->loading)
            statusText = SwgCuiLoginUtil::uiTextUI("server_loading");
        else if (cluster->locked)
            statusText = SwgCuiLoginUtil::uiTextUI("server_locked");
        else
            statusText = SwgCuiLoginUtil::uiTextUI("server_online");
    }
    m_model->AppendCell(COL_STATUS, narrowName.c_str(), statusText);

    // the launcher (or the config) names the avatar to enter the world with
    const SwgCuiLoginConfig &config = SwgCuiLoginConfig::get();
    std::string wanted;
    uint32_t wantedCluster = 0;
    if (config.launcherAvatarName.empty())
    {
        wanted = config.avatarName;
        wantedCluster = CuiLoginManager::findClusterIdByName(config.centralServerName);
    }
    else
    {
        wanted = config.launcherAvatarName;
        const size_t paren = wanted.find(" (");
        if (paren != std::string::npos)
            wanted = wanted.substr(0, paren);
        wantedCluster = static_cast<uint32_t>(config.launcherClusterId);
    }
    if (!wanted.empty() && getLastSelectedRow(*m_table) < 0)
    {
        if (iequals(wanted, narrowName) && (wantedCluster == 0 || wantedCluster == avatar.clusterId))
        {
            if (isAutoSelect() || !s_firstTableFillDone)
                selectRow(*m_table, m_model->GetRowCount() - 1);
            if (isAutoSelect())
            {
                m_buttonNext->Press();
                SwgCuiLoginConfig::get().nextAutoConnectToGameServer = false;
            }
        }
        s_firstTableFillDone = true;
    }
}

void SwgCuiAvatarSelection::refresh(bool fixSelection)
{
    const int previousRow = getLastSelectedRow(*m_table);
    selectRow(*m_table, -1);
    if (m_model)
        m_model->ClearData();
    std::vector<CuiLoginManager::AvatarInfo> avatars;
    CuiLoginManager::getAvatars(avatars);
    for (size_t i = 0; i < avatars.size(); ++i)
    {
        addRow(avatars[i]);
        if (!isActive())                                                     // states & 0x800: an auto action may have left the screen
            break;
    }
    if (host().tableLink)
        host().tableLink(*m_table);                                          // vtable +0x68 (UIBaseObject::Link)
    if ((fixSelection || getLastSelectedRow(*m_table) < 0) && !isAutoSelect())
    {
        int row = 0;
        if (previousRow >= 0)
        {
            const int count = m_model ? m_model->GetRowCount() : 0;
            row = std::min(previousRow, count - 1);
        }
        selectRow(*m_table, row);
    }
    if (avatars.empty() && !m_autoActionsDone && host().hasLoginServerConnection && host().hasLoginServerConnection())
    {
        m_autoActionsDone = true;
        m_buttonCreate->Press();
    }
    else if (getLastSelectedRow(*m_table) < 0)
    {
        if (isAutoSelect() && SwgCuiLoginConfig::get().autoConnectToCentralServer)
            m_buttonCreate->Press();
        else if (fixSelection)
            selectRow(*m_table, 0);
    }
    CuiCachedAvatarManager::saveCharacterList();
    m_firstRefresh = false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarSelection::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonPrev)
    {
        const bool single = host().getSinglePlayer && host().getSinglePlayer();
        if (!single)
        {
            if (!CuiLoginManager::getSessionId().empty())                    // launched with a session id: nothing to go back to
            {
                deactivate();
                CuiManager::terminateIoWin();
                return;
            }
            SwgCuiLoginHost::startTransition("AvatarSelection", "LoginScreen");
            return;
        }
        SwgCuiLoginHost::startTransition("AvatarSelection", "SceneSelection");
        return;
    }
    if (context == m_buttonNext)
    {
        requestNext();
        return;
    }
    if (context == m_buttonCreate)
    {
        requestCreate();
        return;
    }
    if (context == m_buttonDelete)
        requestDelete();
}

void SwgCuiAvatarSelection::OnGenericSelectionChanged(UIWidget *context)
{
    if (context == m_table && !isAutoSelect())
        m_selectionChangedCountdown = 2;
}

void SwgCuiAvatarSelection::onSelectionChanged()
{
    if (host().viewerClear)
        host().viewerClear(*m_viewer);
    clearText(*m_textName);
    if (!m_model)
        return;
    const int row = getLastSelectedRow(*m_table);
    UIData *const data = m_model->GetCellDataVisual(row, COL_NAME);
    if (row < 0 || !data)
        return;
    UIString name;
    data->GetProperty(UITableModelDefault::DataProperties::Value, name);     // vtable +0x34
    if (name.empty())
        Warning("Empty selection name");
    m_textName->SetLocalText(name);
    std::string idString;
    if (!data->GetPropertyNarrow(avatarNetworkIdProperty, idString))
        Warning("Can't get networkid");
    const NetworkId networkId(idString);
    long clusterId = 0;
    if (!data->GetPropertyLong(clusterIdProperty, clusterId))
        Warning("Can't get clusterid");
    void *const creature = CuiLoginManager::getCreature(static_cast<uint32_t>(clusterId), networkId);
    if (!creature)
    {
        Warning("no avatar?");
        infoBox("server_err_avatar_not_found");
        selectRow(*m_table, -1);
    }
    else
    {
        // the planet cell: the avatar info found by the creature's object name (Object::getObjectName; the row's own name when no hook is installed)
        const Unicode::String creatureName = host().getCreatureName ? host().getCreatureName(creature) : SwgCuiLoginUtil::toUnicodeString(name);
        if (CuiLoginManager::AvatarInfo *const info = CuiLoginManager::findAvatarInfo(static_cast<uint32_t>(clusterId), creatureName))
        {
            if (UIData *const planetCell = m_model->GetCellDataVisual(row, COL_PLANET))
            {
                if (info->planet.empty())
                    planetCell->SetProperty(UITableModelDefault::DataProperties::Value, UIString());
                else
                    planetCell->SetProperty(UITableModelDefault::DataProperties::Value,
                                            SwgCuiLoginUtil::toUIString(StringId("planet_n", info->planet).localize()));
            }
        }
        if (host().viewerSetObject)
        {
            host().viewerSetObject(*m_viewer, creature);
            if (host().viewerSetPaused)
                host().viewerSetPaused(*m_viewer, true);
            if (host().viewerUpdateOnce)
                host().viewerUpdateOnce(*m_viewer);
            if (host().viewerSetPaused)
                host().viewerSetPaused(*m_viewer, false);
        }
        else
            SwgCuiLoginHost::reportUnimplemented("CuiWidget3dObjectListViewer::setObject (hook not installed)");
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool SwgCuiAvatarSelection::prepareSelection(bool checkCluster)
{
    if (!m_model)
        return false;
    const int row = getLastSelectedRow(*m_table);
    UIString name;
    if (m_model->GetValueAtText(row, COL_NAME, name) && !name.empty())       // vtable +0x74
    {
        UIData *const data = m_model->GetCellDataVisual(row, COL_NAME);
        if (!data)
        {
            infoBox("server_err_no_character_selected");
            return false;
        }
        long clusterId = 0;
        if (!data->GetPropertyLong(clusterIdProperty, clusterId))
            Warning("No clusterid");
        if (checkCluster)
        {
            CuiLoginManager::ClusterInfo *const cluster = CuiLoginManager::findClusterInfo(static_cast<uint32_t>(clusterId));
            if (!cluster)
                Warning("no clusterinfo");
            else
            {
                if (!cluster->online)
                {
                    infoBox("server_connection_unavailable");
                    return false;
                }
                if (cluster->loading)
                {
                    infoBox("server_connection_loading");
                    return false;
                }
                if (cluster->locked)
                {
                    infoBox("server_connection_locked");
                    return false;
                }
                if (cluster->address.empty() || cluster->port == 0)
                {
                    infoBox("server_cluster_address_missing");
                    return false;
                }
            }
        }
        if (CuiLoginManager::AvatarInfo *const avatar = CuiLoginManager::findAvatarInfo(static_cast<uint32_t>(clusterId), SwgCuiLoginUtil::toUnicodeString(name)))
        {
            m_selectedAvatar = *avatar;                                      // ids / planet
            return true;
        }
        Warning("No avatar info");
    }
    infoBox("server_err_no_character_selected");
    return false;
}

void SwgCuiAvatarSelection::requestNext()
{
    if (!prepareSelection(true))
        return;
    SwgCuiLoginConfig::get().nextAutoConnectToGameServer = false;
    m_autoActionsDone = true;
    CuiLoginManager::ClusterInfo *const cluster = CuiLoginManager::findClusterInfo(m_selectedAvatar.clusterId);
    if (!cluster)
    {
        Warning("no cluster");
        return;
    }
    if (m_createPendingAfterReconnect || m_deletePendingAfterReconnect)
        return;
    if (m_loginConnectionWanted)
    {
        m_nextPendingAfterReconnect = true;
        return;
    }
    m_nextPendingAfterReconnect = false;
    const uint32_t connected = CuiLoginManager::getConnectedClusterId();
    if (connected != 0)
    {
        if (connected == cluster->id)
        {
            m_selectionRequestPending = true;
            m_table->SetEnabled(false);
            m_waitingForScene = false;
            return;
        }
        Warning("SwgCuiAvatarSelection::requestAvatarSelection already connected to [%d], wants [%d], dropping", static_cast<int>(connected),
                static_cast<int>(cluster->id));
        CuiLoginManager::disconnectFromCluster();
    }
    if (!(host().hasLoginServerConnection && host().hasLoginServerConnection()))
    {
        promptReconnect(false);
        m_nextPendingAfterReconnect = true;
        return;
    }
    CuiLoginManager::connectToCluster(*cluster);
    if (m_box0)
        SwgCuiLoginHost::killBox(m_box0);
    m_box0 = SwgCuiLoginHost::createPlainBox(SwgCuiLoginUtil::uiText("server_connecting_central"));
    SwgCuiLoginHost::setBoxButtonsEnabled(m_box0, true);
    SwgCuiLoginHost::connectBoxMessages(m_box0, m_receiver);
    m_waitingForClusterConnection = true;
    m_requestedClusterId = cluster->id;
}

void SwgCuiAvatarSelection::requestDelete()
{
    if (!prepareSelection(false))
        return;
    if (m_box0)
        SwgCuiLoginHost::killBox(m_box0);
    s_deleteAvatar = m_selectedAvatar;
    if (CuiLoginManager::findClusterInfo(s_deleteAvatar.clusterId))
    {
        m_waitingForScene = false;
        m_deleteConfirmation->setAvatar(s_deleteAvatar);
        m_deleteConfirmation->activate(nullptr);
    }
}

void SwgCuiAvatarSelection::onDeleteConfirmed(const CuiLoginManagerAvatarInfo &avatar)
{
    s_deleteAvatar = avatar;
    sendDelete();
}

void SwgCuiAvatarSelection::sendDelete()
{
    m_deleteInFlight = false;
    if (s_deleteAvatar.clusterId == 0 || s_deleteAvatar.networkId == NetworkId::cms_invalid)
    {
        infoBox("server_err_no_character_selected");
        return;
    }
    if (!(host().hasLoginServerConnection && host().hasLoginServerConnection()))
    {
        promptReconnect(true);
        return;
    }
    const DeleteCharacterMessage message(s_deleteAvatar.clusterId, s_deleteAvatar.networkId.getValue());
    if (host().send)
        host().send(message, true);
    else
        SwgCuiLoginHost::reportUnimplemented("GameNetwork::send (hook not installed)");
    if (m_box1)
        SwgCuiLoginHost::killBox(m_box1);
    m_box1 = SwgCuiLoginHost::createPlainBox(SwgCuiLoginUtil::uiText("server_wait_avatar_delete"));
    SwgCuiLoginHost::setBoxButtonsEnabled(m_box1, true);
    SwgCuiLoginHost::connectBoxMessages(m_box1, m_receiver);
    m_deleteInFlight = true;
    m_deleteTarget = m_selectedAvatar;                                       // copied from +0xc8 into +0xd0
    m_buttonDelete->SetEnabled(false);
    s_deleteAvatar.clear();
}

void SwgCuiAvatarSelection::promptReconnect(bool forDelete)
{
    m_nextPendingAfterReconnect = false;
    m_createPendingAfterReconnect = false;
    if (host().disconnectConnectionServer)
        host().disconnectConnectionServer();
    if (host().disconnectLoginServer)
        host().disconnectLoginServer();
    if (m_box2)
        SwgCuiLoginHost::killBox(m_box2);
    const std::string sessionId = CuiLoginManager::getSessionId();
    SwgCuiLoginConfig &config = SwgCuiLoginConfig::get();
    if (!sessionId.empty() && host().setLoginPassword)
        host().setLoginPassword(sessionId);                                  // the session id is the password
    if (host().connectToLoginServer)
        host().connectToLoginServer(config.loginServerAddress, config.loginServerPort);
    else
        SwgCuiLoginHost::reportUnimplemented("GameNetwork::connectLoginServer (hook not installed)");
    m_box2 = SwgCuiLoginHost::createPlainBox(SwgCuiLoginUtil::uiText("server_connecting_login"));
    SwgCuiLoginHost::setBoxButtonsEnabled(m_box2, true);
    SwgCuiLoginHost::connectBoxMessages(m_box2, m_receiver);
    m_deletePendingAfterReconnect = forDelete;
    m_loginConnectionWanted = !forDelete;
}

void SwgCuiAvatarSelection::requestCreate()
{
    if (!m_nextPendingAfterReconnect && !m_deletePendingAfterReconnect)
    {
        if (m_loginConnectionWanted)
        {
            m_createPendingAfterReconnect = true;
            return;
        }
        m_createPendingAfterReconnect = false;
        if (!(host().hasLoginServerConnection && host().hasLoginServerConnection()))
        {
            promptReconnect(false);
            m_createPendingAfterReconnect = true;
            return;
        }
        SwgCuiLoginHost::startTransition("AvatarSelection", "ClusterSelection");
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarSelection::onClusterConnection(bool canLogin)
{
    if (m_box0)
        SwgCuiLoginHost::killBox(m_box0);
    if (m_box1)
        SwgCuiLoginHost::killBox(m_box1);
    if (!canLogin)
    {
        infoBox("server_cluster_login_failed");
        m_selectedAvatar.clear();
        onSelectionChanged();
        return;
    }
    if (!m_waitingForClusterConnection)
    {
        Warning("SwgCuiAvatarSelection received unexpected cluster connection, dropping.");
        m_dropClusterConnection = true;
        return;
    }
    m_waitingForClusterConnection = false;
    const uint32_t connected = CuiLoginManager::getConnectedClusterId();
    if (connected != m_requestedClusterId)
    {
        Warning("SwgCuiAvatarSelection received cluster connection to the wrong cluster [%d], wanted [%d], dropping.", static_cast<int>(connected),
                static_cast<int>(m_requestedClusterId));
        m_dropClusterConnection = true;
        return;
    }
    m_selectionRequestPending = true;
}

void SwgCuiAvatarSelection::onClusterStatusChanged(bool)
{
    if (m_loginConnectionWanted)
    {
        if (m_box2)
            SwgCuiLoginHost::killBox(m_box2);
        m_loginConnectionWanted = false;
    }
    if (m_deletePendingAfterReconnect)
    {
        if (m_box2)
            SwgCuiLoginHost::killBox(m_box2);
        m_nextPendingAfterReconnect = false;
        m_deletePendingAfterReconnect = false;
        m_createPendingAfterReconnect = false;
        sendDelete();
        return;
    }
    if (m_nextPendingAfterReconnect)
    {
        m_nextPendingAfterReconnect = false;
        m_createPendingAfterReconnect = false;
        m_deletePendingAfterReconnect = false;
        requestNext();
        return;
    }
    if (m_createPendingAfterReconnect)
    {
        m_nextPendingAfterReconnect = false;
        m_deletePendingAfterReconnect = false;
        m_createPendingAfterReconnect = false;
        requestCreate();
    }
}

void SwgCuiAvatarSelection::onAvatarListChanged(bool)
{
    refresh(false);
}

void SwgCuiAvatarSelection::onSceneChanged()
{
    if (host().hasScene && host().hasScene())
    {
        deactivate();
        CuiLoginManager::destroyCreatures();
        if (host().disconnectLoginServer)
            host().disconnectLoginServer();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarSelection::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    if (m_selectionChangedCountdown > 0 && --m_selectionChangedCountdown == 0)
        onSelectionChanged();
    if (m_dropClusterConnection)
    {
        Warning("SwgCuiAvatarSelection dropping cluster connection");
        CuiLoginManager::disconnectFromCluster();
        m_dropClusterConnection = false;
        return;
    }
    if (!m_waitingForScene)
    {
        if (!m_selectionRequestPending)
            return;
        UIString name;
        const int row = getLastSelectedRow(*m_table);
        if (!m_model || !m_model->GetValueAtText(row, COL_NAME, name) || name.empty())
        {
            infoBox("server_err_no_character_selected");
        }
        else
        {
            SwgCuiLoginConfig &config = SwgCuiLoginConfig::get();
            config.avatarName = SwgCuiLoginUtil::uiToNarrow(name);
            config.centralServerName = CuiLoginManager::getConnectedClusterName();
            if (host().saveMachineOptions)
                host().saveMachineOptions();                                                         // swgemu_machineoptions.iff
            else
                SwgCuiLoginHost::reportUnimplemented("ClientMachine options save (hook not installed)");
            config.nextAutoConnectToGameServer = false;
            std::string idString;
            if (UIData *const data = m_model->GetCellDataVisual(row, COL_NAME))
                data->GetPropertyNarrow(avatarNetworkIdProperty, idString);
            const SelectCharacter message(NetworkId(idString).getValue());
            if (host().send)
                host().send(message, true);
            else
                SwgCuiLoginHost::reportUnimplemented("GameNetwork::send (hook not installed)");
            CuiLoadingManager::setPlanetName(m_selectedAvatar.planet);
            CuiLoadingManager::setFullscreenLoadingEnabled(true);
            CuiLoadingManager::setFullscreenBackButtonEnabled(true);
            CuiLoadingManager::setFullscreenLoadingPercent(-1);
            CuiLoadingManager::setFullscreenLoadingString(SwgCuiLoginUtil::uiText("server_connecting_game"));
            m_secondsSinceSelect = 0.0f;
            m_waitingForScene = true;
            CuiLoginManager::disablePings();
            const uint32_t connected = CuiLoginManager::getConnectedClusterId();
            if (connected != 0)
                CuiLoginManager::setPingEnabled(connected, true);
            gameNetworkFlag(true);
            m_autoActionsDone = true;
        }
        m_selectionRequestPending = false;
        return;
    }
    // waiting for the scene: give up after [ClientGame] connectionTimeout seconds
    m_secondsSinceSelect += deltaTimeSecs;
    if (SwgCuiLoginConfig::get().connectionTimeout < m_secondsSinceSelect)
    {
        CuiLoadingManager::setFullscreenLoadingEnabled(false);
        infoBox("server_timeout_gameserver");
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarSelection::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    if (message.isType("GameConnectionOpened"))
    {
        CuiLoadingManager::setFullscreenLoadingString(SwgCuiLoginUtil::uiText("server_loading_scene"));
        return;
    }
    if (message.isType("DeleteCharacterReplyMessage"))
    {
        // the payload is the packed DeleteCharacterReplyMessage (MessageDispatch::Message<Archive::ByteStream>)
        typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
        const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message);
        int resultCode = -1;
        if (payload)
        {
            Archive::ReadIterator ri = payload->getValue().begin();
            const DeleteCharacterReplyMessage reply(ri);
            resultCode = reply.getResultCode();
        }
        if (m_deleteInFlight)
        {
            if (m_box1)
                SwgCuiLoginHost::killBox(m_box1);
            if (m_box2)
                SwgCuiLoginHost::killBox(m_box2);
            if (resultCode == 0)
            {
                infoBox("server_avatar_deleted");
                CuiLoginManager::removeAvatar(m_deleteTarget);
                refresh(true);
                CuiCachedAvatarManager::saveCharacterList();
            }
            else
                infoBox("server_avatar_deleted_failed");
            m_buttonDelete->SetEnabled(true);
            m_deleteTarget.clear();
            m_deleteInFlight = false;
        }
    }
    else if (message.isType("CuiLoadingManager::FullscreenLoadingDisabled"))
    {
        gameNetworkFlag(false);
        m_table->SetEnabled(true);
        m_table->SetFocus();
        m_waitingForScene = false;
        onSelectionChanged();
    }
    else if (message.isType("Game::SCENE_CHANGED"))
        onSceneChanged();

    // the CuiMessageBox messages of the three boxes
    if (!host().boxOfMessage || !host().boxMessageKind)
        return;
    const SwgCuiLoginHost::BoxMessageKind kind = host().boxMessageKind(message);
    if (kind == SwgCuiLoginHost::BMK_notABoxMessage)
        return;
    void *const box = host().boxOfMessage(message);
    if (box == m_box1)
    {
        m_box1 = nullptr;
        return;
    }
    if (box == m_box2)
    {
        m_box2 = nullptr;
        if (message.isType("CuiMessageBox::Messages::COMPLETED"))
        {
            if (host().boxResultIsOk && host().boxResultIsOk(box))
            {
                m_deletePendingAfterReconnect = false;
                m_loginConnectionWanted = false;
                m_nextPendingAfterReconnect = false;
                m_createPendingAfterReconnect = false;
                m_table->SetEnabled(true);
                m_table->SetFocus();
                m_waitingForScene = false;
                return;
            }
        }
    }
    else if (box == m_box0)
    {
        if (message.isType("CuiMessageBox::Messages::cLOSED"))
        {
            m_waitingForScene = false;
            m_table->SetEnabled(true);
            m_table->SetFocus();
            m_box0 = nullptr;
        }
    }
}
