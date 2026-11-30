// SwgCuiChatRoomsWho.cpp -- see SwgCuiChatRoomsWho.h.
#include "SwgCuiChatRoomsWho.h"

#include "CuiChatManager.h"
#include "CuiChatRoomDataNode.h"
#include "CuiChatRoomManager.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "Fatal.h"
#include "StringId.h"
#include "SwgCuiChatRoomsBan.h"
#include "SwgCuiChatRoomsHost.h"
#include "SwgCuiChatRoomsInvite.h"
#include "SwgCuiChatRoomsNodeQueries.h"
#include "UIButton.h"
#include "UIImageStyle.h"
#include "UIPage.h"
#include "UITable.h"
#include "UITableModelDefault.h"
#include "UIText.h"
#include "UIUtils.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <vector>

namespace
{
    std::vector<SwgCuiChatRoomsWho *> s_mediators;

    Unicode::String localizeUi(const char *name) { return CuiChatRoomManager::getHost().localize(StringId("ui", name)); }

    // the CuiWorkspace the window lives in (nullptr when it is not in one)
    CuiWorkspaceHost *workspaceOf(SwgCuiChatRoomsWho &who) { return who.getContainingWorkspace(); }
}

void SwgCuiChatRoomsWho::insertMembers(MemberMap &members, const CuiChatRoomDataNode::AvatarVector &av, uint32_t flag)
{
    for (std::vector<CuiChatAvatarId>::const_iterator it = av.begin(); it != av.end(); ++it)
    {
        const Unicode::String shortName = CuiChatRoomManager::getHost().getShortName(it->chatId);
        members.insert(std::make_pair(shortName, static_cast<uint32_t>(0)));
        members[shortName] |= flag;
    }
}

SwgCuiChatRoomsWho::SwgCuiChatRoomsWho(UIPage &page) :
    CuiMediator("SwgCuiChatRoomsWho", page),
    UIEventCallback(),
    m_buttonChatRoom(nullptr),
    m_buttonDeOp(nullptr),
    m_buttonInvite(nullptr),
    m_buttonKick(nullptr),
    m_buttonOk(nullptr),
    m_buttonOp(nullptr),
    m_buttonUninvite(nullptr),
    m_buttonBan(nullptr),
    m_buttonUnban(nullptr),
    m_table(nullptr),
    m_textName(nullptr),
    m_textCreator(nullptr),
    m_textModerated(nullptr),
    m_textOwner(nullptr),
    m_textPrivate(nullptr),
    m_textTitle(nullptr),
    m_roomId(0),
    m_pathIconPresent(),
    m_pathIconInvited(),
    m_pathIconModerator(),
    m_pathIconBanned(),
    m_pathIconInvitedBanned(),
    m_callback(new MessageDispatch::Callback)
{
    getCodeDataObject(TUIButton, m_buttonChatRoom, "buttonChatRoom", false);
    getCodeDataObject(TUIButton, m_buttonDeOp, "buttonDeOp", false);
    getCodeDataObject(TUIButton, m_buttonInvite, "buttonInvite", false);
    getCodeDataObject(TUIButton, m_buttonKick, "buttonKick", false);
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIButton, m_buttonOp, "buttonOp", false);
    getCodeDataObject(TUIButton, m_buttonUninvite, "buttonUninvite", false);
    getCodeDataObject(TUIButton, m_buttonBan, "buttonBan", false);
    getCodeDataObject(TUIButton, m_buttonUnban, "buttonUnban", false);
    getCodeDataObject(TUITable, m_table, "table", false);
    getCodeDataObject(TUIText, m_textName, "textName", false);
    getCodeDataObject(TUIText, m_textCreator, "textCreator", false);
    getCodeDataObject(TUIText, m_textModerated, "textModerated", false);
    getCodeDataObject(TUIText, m_textOwner, "textOwner", false);
    getCodeDataObject(TUIText, m_textPrivate, "textPrivate", false);
    getCodeDataObject(TUIText, m_textTitle, "textTitle", false);

    UIImageStyle *imageStyle = nullptr;
    getCodeDataObject(TUIImageStyle, imageStyle, "iconPresent", false);
    m_pathIconPresent = Unicode::narrowToWide(imageStyle->GetFullPath());
    getCodeDataObject(TUIImageStyle, imageStyle, "iconInvited", false);
    m_pathIconInvited = Unicode::narrowToWide(imageStyle->GetFullPath());
    getCodeDataObject(TUIImageStyle, imageStyle, "iconModerator", false);
    m_pathIconModerator = Unicode::narrowToWide(imageStyle->GetFullPath());
    getCodeDataObject(TUIImageStyle, imageStyle, "iconBanned", false);
    m_pathIconBanned = Unicode::narrowToWide(imageStyle->GetFullPath());
    getCodeDataObject(TUIImageStyle, imageStyle, "iconInvitedBanned", false);
    m_pathIconInvitedBanned = Unicode::narrowToWide(imageStyle->GetFullPath());

    m_textName->SetPreLocalized(true);
    m_textCreator->SetPreLocalized(true);
    m_textModerated->SetPreLocalized(true);
    m_textOwner->SetPreLocalized(true);
    m_textPrivate->SetPreLocalized(true);
    m_textTitle->SetPreLocalized(true);

    m_textName->SetLocalText(UIString());
    m_textTitle->SetLocalText(UIString());
    m_textCreator->SetLocalText(UIString());
    m_textOwner->SetLocalText(UIString());
    m_textPrivate->SetLocalText(UIString());
    m_textModerated->SetLocalText(UIString());

    registerMediatorObject(*m_buttonChatRoom, true);
    registerMediatorObject(*m_buttonDeOp, true);
    registerMediatorObject(*m_buttonInvite, true);
    registerMediatorObject(*m_buttonKick, true);
    registerMediatorObject(*m_buttonOk, true);
    registerMediatorObject(*m_buttonOp, true);
    registerMediatorObject(*m_buttonUninvite, true);
    registerMediatorObject(*m_buttonBan, true);
    registerMediatorObject(*m_buttonUnban, true);
    registerMediatorObject(*m_table, true);

    setState(MS_closeable);
    setState(MS_closeDeactivates);

    s_mediators.push_back(this);
}

SwgCuiChatRoomsWho::~SwgCuiChatRoomsWho()
{
    s_mediators.erase(std::remove(s_mediators.begin(), s_mediators.end(), this), s_mediators.end());
    delete m_callback;
    m_callback = nullptr;
}

SwgCuiChatRoomsWho *SwgCuiChatRoomsWho::createInto(UIPage &parent)
{
    UIPage *const dupe = CuiMediatorFactory::duplicateInto(parent, "/pda.chatroomWho");
    if (!dupe)
        return nullptr;
    return new SwgCuiChatRoomsWho(*dupe);
}

size_t SwgCuiChatRoomsWho::getMediatorCount() { return s_mediators.size(); }

void SwgCuiChatRoomsWho::performActivate()
{
    CuiManager::requestPointer(true);
    m_callback->connect(CuiChatRoomManager::getTransceiver<CuiChatRoomManager::Messages::Modified>(), *this, &SwgCuiChatRoomsWho::onRoomModified);
    onRoomModified(m_roomId);
    OnGenericSelectionChanged(m_table);                                                     // vtable +0x6c
}

void SwgCuiChatRoomsWho::performDeactivate()
{
    CuiManager::requestPointer(false);
    m_callback->disconnect(CuiChatRoomManager::getTransceiver<CuiChatRoomManager::Messages::Modified>(), *this, &SwgCuiChatRoomsWho::onRoomModified);

    // the invite / ban windows of this room close with the list
    if (CuiWorkspaceHost *const workspace = workspaceOf(*this))
    {
        SwgCuiChatRoomsInvite *const inviteMediator = SwgCuiChatRoomsInvite::findMediatorForRoom(*workspace, m_roomId);
        SwgCuiChatRoomsBan *const banMediator = SwgCuiChatRoomsBan::findMediatorForRoom(*workspace, m_roomId);
        if (inviteMediator)
            inviteMediator->deactivate();
        if (banMediator)
            banMediator->deactivate();
    }
}

void SwgCuiChatRoomsWho::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonChatRoom)
    {
        Unicode::String param;
        UIUtils::FormatInteger(param, static_cast<int>(m_roomId));
        SwgCuiChatRoomsHost::get().performAction("chatRoomBrowser", param);
    }
    else if (context == m_buttonDeOp)
        op(false);
    else if (context == m_buttonInvite)
        invite();
    else if (context == m_buttonKick)
        kick();
    else if (context == m_buttonOk)
        deactivate();
    else if (context == m_buttonOp)
        op(true);
    else if (context == m_buttonUninvite)
        uninvite();
    else if (context == m_buttonBan)
        ban();
    else if (context == m_buttonUnban)
        unban();
}

void SwgCuiChatRoomsWho::OnGenericSelectionChanged(UIWidget *context)
{
    if (context != m_table)
        return;

    const CuiChatRoomDataNode *const node = CuiChatRoomManager::findRoomNode(m_roomId);
    if (!node)
    {
        Warning("SwgCuiChatRoomsWho for unknown room [%d] closing", static_cast<int>(m_roomId));
        return;
    }

    UITableModelDefault *const model = dynamic_cast<UITableModelDefault *>(m_table->GetTableModel());
    Unicode::String selectedAvatar;
    if (model)
        model->GetValueAtText(static_cast<int>(m_table->GetLastSelectedRow()), 0, selectedAvatar);       // vtable +0x74

    const ChatAvatarId selfId = CuiChatRoomManager::getHost().getSelfAvatarId();
    const bool playerIsOperator = CuiChatRoomAvatar::equals(node->data.owner, selfId) || CuiChatRoomAvatar::equals(node->data.creator, selfId)
                                  || SwgCuiChatRoomsNodeQueries::isModerator(*node, CuiChatRoomAvatar::getFullName(selfId));

    if (selectedAvatar.empty())
    {
        m_buttonDeOp->SetVisible(false);
        m_buttonOp->SetVisible(false);
        m_buttonKick->SetVisible(false);
        m_buttonUninvite->SetVisible(false);
        m_buttonUnban->SetVisible(false);
    }
    else
    {
        const std::string shortName = Unicode::wideToNarrow(selectedAvatar);
        const bool isMember = SwgCuiChatRoomsNodeQueries::isMember(*node, shortName);
        const bool isInvited = SwgCuiChatRoomsNodeQueries::isInvitee(*node, shortName);
        const bool isModerator = SwgCuiChatRoomsNodeQueries::isModerator(*node, shortName);
        const bool isBanned = SwgCuiChatRoomsNodeQueries::isBanned(*node, shortName);

        m_buttonDeOp->SetVisible(playerIsOperator && isModerator);
        m_buttonOp->SetVisible(playerIsOperator && !isModerator);
        m_buttonKick->SetVisible(playerIsOperator && isMember);
        m_buttonUninvite->SetVisible(playerIsOperator && isInvited && !isMember);
        m_buttonBan->SetVisible(!isBanned && playerIsOperator);
        m_buttonUnban->SetVisible(isBanned && playerIsOperator);
    }
    m_buttonInvite->SetVisible(playerIsOperator);
}

// the avatar of the selected row (the short name in column 0 completed to a full avatar id)
ChatAvatarId SwgCuiChatRoomsWho::getSelectedAvatar() const
{
    UITableModelDefault *const model = dynamic_cast<UITableModelDefault *>(m_table->GetTableModel());
    Unicode::String selectedAvatarName;
    if (model)
        model->GetValueAtText(static_cast<int>(m_table->GetLastSelectedRow()), 0, selectedAvatarName);

    ChatAvatarId chatAvatarId = CuiChatRoomAvatar::empty();
    CuiChatRoomManager::getHost().constructChatAvatarId(Unicode::wideToNarrow(selectedAvatarName), chatAvatarId);
    return chatAvatarId;
}

void SwgCuiChatRoomsWho::resetTable()
{
    const CuiChatRoomDataNode *const node = CuiChatRoomManager::findRoomNode(m_roomId);
    if (!node)
    {
        Warning("SwgCuiChatRoomsWho::resetTable for unknown room [%d] closing", static_cast<int>(m_roomId));
        return;
    }

    UITableModelDefault *const model = dynamic_cast<UITableModelDefault *>(m_table->GetTableModel());
    if (!model)
        return;

    const long oldSelectedRow = m_table->GetLastSelectedRow();
    Unicode::String oldSelectedAvatar;
    model->GetValueAtText(static_cast<int>(oldSelectedRow), 0, oldSelectedAvatar);
    long newSelectedRow = 0;                                                                // mov [ebp-0x20], 0 -- row 0 when the old name is gone

    model->Attach(nullptr);                                                                 // vtable +0x10
    m_table->SetTableModel(nullptr);
    model->ClearData();

    MemberMap members;
    insertMembers(members, node->getMembers(), B_present);
    insertMembers(members, node->getInvitees(), B_invited);
    insertMembers(members, node->getModerators(), B_moderator);
    insertMembers(members, node->getBanned(), B_banned);

    int index = 0;
    for (MemberMap::const_iterator it = members.begin(); it != members.end(); ++it, ++index)
    {
        const Unicode::String &shortName = it->first;
        const uint32_t flags = it->second;

        model->AppendCell(0, Unicode::wideToNarrow(shortName).c_str(), shortName);

        const bool isPresent = (flags & B_present) != 0;
        const bool isInvited = (flags & B_invited) != 0;
        const bool isModerator = (flags & B_moderator) != 0;
        const bool isBanned = (flags & B_banned) != 0;

        model->AppendCell(1, nullptr, isPresent ? m_pathIconPresent : Unicode::String());

        Unicode::String inviteIconPath;
        if (isBanned)
            inviteIconPath = isInvited ? m_pathIconInvitedBanned : m_pathIconBanned;        // banned and invited is an error state
        else if (isInvited)
            inviteIconPath = m_pathIconInvited;
        model->AppendCell(2, nullptr, inviteIconPath);
        model->AppendCell(3, nullptr, isModerator ? m_pathIconModerator : Unicode::String());

        if (oldSelectedAvatar == shortName)
            newSelectedRow = index;
    }

    m_table->SetTableModel(model);
    model->Detach(nullptr);                                                                 // vtable +0x14
    m_table->SelectRow(newSelectedRow);
}

void SwgCuiChatRoomsWho::resetInfo()
{
    const CuiChatRoomDataNode *const node = CuiChatRoomManager::findRoomNode(m_roomId);
    if (!node)
    {
        Warning("SwgCuiChatRoomsWho::resetInfo for unknown room [%d] closing", static_cast<int>(m_roomId));
        return;
    }
    m_textName->SetLocalText(Unicode::narrowToWide(node->data.path));
    m_textTitle->SetLocalText(node->data.title);
    m_textCreator->SetLocalText(CuiChatRoomManager::getHost().getShortName(node->data.creator));
    m_textOwner->SetLocalText(CuiChatRoomManager::getHost().getShortName(node->data.creator));
    m_textPrivate->SetLocalText(localizeUi(node->data.flags == 1 ? "yes" : "no"));          // the room type CHAT_ROOM_PRIVATE
    m_textModerated->SetLocalText(localizeUi(node->data.moderated != 0 ? "yes" : "no"));
}

void SwgCuiChatRoomsWho::onRoomModified(const uint32_t &roomId)
{
    if (roomId != m_roomId)
        return;
    if (!CuiChatRoomManager::isRoomEntered(roomId))
    {
        Warning("SwgCuiChatRoomsWho::onRoomModified for room [%d] not entered closing", static_cast<int>(m_roomId));
        return;
    }
    resetInfo();
    resetTable();
}

SwgCuiChatRoomsWho *SwgCuiChatRoomsWho::getMediatorForRoom(uint32_t roomId)
{
    for (std::vector<SwgCuiChatRoomsWho *>::const_iterator it = s_mediators.begin(); it != s_mediators.end(); ++it)
        if ((*it)->m_roomId == roomId)
            return *it;
    return nullptr;
}

void SwgCuiChatRoomsWho::setRoomId(uint32_t roomId)
{
    m_roomId = roomId;
    if (isActive())
        onRoomModified(m_roomId);
}

void SwgCuiChatRoomsWho::op(bool b)
{
    const ChatAvatarId avatar = getSelectedAvatar();
    if (avatar.name.empty())
        return;
    Unicode::String result;
    if (!CuiChatRoomManager::setModerator(m_roomId, CuiChatRoomAvatar::getFullName(avatar), b, result))
        CuiMessageBox::createInfoBox(result);
}

void SwgCuiChatRoomsWho::uninvite()
{
    const ChatAvatarId avatar = getSelectedAvatar();
    if (avatar.name.empty())
        return;
    Unicode::String result;
    if (!CuiChatRoomManager::setInvited(m_roomId, CuiChatRoomAvatar::getFullName(avatar), false, result))
        CuiMessageBox::createInfoBox(result);
}

void SwgCuiChatRoomsWho::kick()
{
    const ChatAvatarId avatar = getSelectedAvatar();
    if (avatar.name.empty())
        return;
    Unicode::String result;
    if (!CuiChatRoomManager::kick(m_roomId, CuiChatRoomAvatar::getFullName(avatar), result))
        CuiMessageBox::createInfoBox(result);
}

void SwgCuiChatRoomsWho::invite()
{
    if (CuiWorkspaceHost *const workspace = workspaceOf(*this))
        SwgCuiChatRoomsInvite::getMediatorForRoom(*workspace, m_roomId);
}

void SwgCuiChatRoomsWho::ban()
{
    CuiWorkspaceHost *const workspace = workspaceOf(*this);
    if (!workspace)
        return;
    const ChatAvatarId avatar = getSelectedAvatar();
    if (avatar.name.empty())
        SwgCuiChatRoomsBan::getMediatorForRoom(*workspace, m_roomId, std::string());
    else
        SwgCuiChatRoomsBan::getMediatorForRoom(*workspace, m_roomId, Unicode::wideToNarrow(CuiChatRoomManager::getHost().getShortName(avatar)));
}

void SwgCuiChatRoomsWho::unban()
{
    const ChatAvatarId avatar = getSelectedAvatar();
    if (avatar.name.empty())
        return;
    Unicode::String result;
    if (!CuiChatRoomManager::setBanned(m_roomId, CuiChatRoomAvatar::getFullName(avatar), false, result))
        CuiMessageBox::createInfoBox(result);
}
