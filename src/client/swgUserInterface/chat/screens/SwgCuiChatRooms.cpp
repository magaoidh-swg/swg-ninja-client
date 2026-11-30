// SwgCuiChatRooms.cpp -- see SwgCuiChatRooms.h.
#include "SwgCuiChatRooms.h"

#include "Fatal.h"
#include "CuiChatManager.h"
#include "CuiChatRoomDataNode.h"
#include "CuiChatRoomManager.h"
#include "CuiManager.h"
#include "CuiMediatorHost.h"
#include "CuiMessageBox.h"
#include "StringId.h"
#include "SwgCuiChatRoomsCreate.h"
#include "SwgCuiChatRoomsHost.h"
#include "SwgCuiChatRoomsNodeQueries.h"
#include "UIButton.h"
#include "UIDataSourceContainer.h"
#include "UILowerString.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "UIText.h"
#include "UIUtils.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstring>
#include <list>

#ifdef _MSC_VER
#define SWG_STRICMP _stricmp
#else
#define SWG_STRICMP strcasecmp
#endif

const char *const SwgCuiChatRooms::MediatorName = "WS_ChatRooms";
const char *const SwgCuiChatRooms::PagePath = "/pda.ChatRooms";

namespace
{
    // the avatar id of the player as updateTree last read it (empty until then)
    ChatAvatarId s_selfId = CuiChatRoomAvatar::empty();

    // UITreeView::DataProperties
    const UILowerString &propLocalText() { static const UILowerString p("LocalText"); return p; }
    const UILowerString &propIcon() { static const UILowerString p("Icon"); return p; }
    const UILowerString &propColorIndex() { static const UILowerString p("ColorIndex"); return p; }

    // the child object with exactly this (already lower case) name
    UIBaseObject *findObjectByLowerName(const UIBaseObject::UIObjectList &list, const std::string &lowerName)
    {
        for (UIBaseObject::UIObjectList::const_iterator it = list.begin(); it != list.end(); ++it)
            if ((*it)->GetName() == lowerName)
                return *it;
        return nullptr;
    }

    std::string toLowerAscii(std::string s)
    {
        for (size_t i = 0; i < s.size(); ++i)
            if (s[i] >= 'A' && s[i] <= 'Z')
                s[i] = static_cast<char>(s[i] + ('a' - 'A'));
        return s;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiChatRooms::setupDataSourceObject(UIDataSourceBase &obj, const CuiChatRoomDataNode &roomNode, const Unicode::String &iconJoinPath)
{
    obj.SetName(toLowerAscii(roomNode.name));

    Unicode::String str = Unicode::narrowToWide(roomNode.name);
    if (!roomNode.data.title.empty())
    {
        str.append(1, static_cast<Unicode::unicode_char_t>(' '));
        str.append(1, static_cast<Unicode::unicode_char_t>('-'));
        str.append(1, static_cast<Unicode::unicode_char_t>(' '));
        str.append(roomNode.data.title);
    }
    obj.SetProperty(propLocalText(), str);                                                 // vtable +0x2c

    if (!roomNode.data.roomId)
        obj.SetPropertyInteger(propColorIndex(), 2);
    else if (CuiChatRoomAvatar::equals(roomNode.data.owner, s_selfId) || CuiChatRoomAvatar::equals(roomNode.data.creator, s_selfId))
        obj.SetPropertyInteger(propColorIndex(), 1);
    else
        obj.RemoveProperty(propColorIndex());                                              // vtable +0x24

    if (CuiChatRoomManager::isRoomEntered(roomNode.data.roomId))
        obj.SetProperty(propIcon(), iconJoinPath);
    else
        obj.RemoveProperty(propIcon());
}

void SwgCuiChatRooms::populateDataSource(UIDataSourceContainer &container, const CuiChatRoomDataNode &room, const Unicode::String &iconJoinPath)
{
    setupDataSourceObject(container, room, iconJoinPath);

    UIBaseObject::UIObjectList containerChildrenCopy;
    container.GetChildren(containerChildrenCopy);
    for (UIBaseObject::UIObjectList::iterator it = containerChildrenCopy.begin(); it != containerChildrenCopy.end(); ++it)
        (*it)->Attach(nullptr);                                                            // vtable +0x10

    container.Clear();                                                                     // vtable +0x74

    const CuiChatRoomDataNode::NodeVector &roomChildren = room.getChildren();
    for (CuiChatRoomDataNode::NodeVector::const_iterator it = roomChildren.begin(); it != roomChildren.end(); ++it)
    {
        const CuiChatRoomDataNode *const childRoom = *it;

        // the system room and the planet room are not listed
        if (SWG_STRICMP(childRoom->name.c_str(), CuiChatRoomManager::getRoomTypeSystem().c_str()) == 0)
            continue;
        if (SWG_STRICMP(childRoom->name.c_str(), CuiChatRoomManager::getRoomTypePlanet().c_str()) == 0)
            continue;

        UIDataSourceContainer *subcontainer = dynamic_cast<UIDataSourceContainer *>(findObjectByLowerName(containerChildrenCopy, childRoom->getLowerName()));
        if (!subcontainer)
            subcontainer = new UIDataSourceContainer;
        container.AddChild(subcontainer);                                                  // vtable +0x40
        populateDataSource(*subcontainer, *childRoom, iconJoinPath);
    }

    for (UIBaseObject::UIObjectList::iterator it = containerChildrenCopy.begin(); it != containerChildrenCopy.end(); ++it)
        (*it)->Detach(nullptr);                                                            // vtable +0x14
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiChatRooms::SwgCuiChatRooms(UIPage &page) :
    CuiMediator("SwgCuiChatRooms", page),
    UIEventCallback(),
    m_buttonJoin(nullptr),
    m_buttonLeave(nullptr),
    m_buttonRefresh(nullptr),
    m_buttonDone(nullptr),
    m_buttonCreate(nullptr),
    m_buttonDelete(nullptr),
    m_buttonWho(nullptr),
    m_textPath(nullptr),
    m_textTitle(nullptr),
    m_textCreator(nullptr),
    m_textOwner(nullptr),
    m_textMembers(nullptr),
    m_tree(nullptr),
    m_slider(nullptr),
    m_callback(new MessageDispatch::Callback),
    m_sliderDirection(false),
    m_iconJoinPath(),
    m_roomIdToDestroy(0)
{
    getCodeDataObject(TUIButton, m_buttonJoin, "buttonJoin", false);
    getCodeDataObject(TUIButton, m_buttonLeave, "buttonLeave", false);
    getCodeDataObject(TUIButton, m_buttonRefresh, "buttonRefresh", false);
    getCodeDataObject(TUIButton, m_buttonDone, "buttonDone", false);
    getCodeDataObject(TUIButton, m_buttonCreate, "buttonCreate", false);
    getCodeDataObject(TUIButton, m_buttonDelete, "buttonDelete", false);
    getCodeDataObject(TUIButton, m_buttonWho, "buttonWho", false);

    getCodeDataObject(TUIText, m_textPath, "textPath", false);
    getCodeDataObject(TUIText, m_textTitle, "textTitle", false);
    getCodeDataObject(TUIText, m_textCreator, "textCreator", false);
    getCodeDataObject(TUIText, m_textOwner, "textOwner", false);
    getCodeDataObject(TUIText, m_textMembers, "textMembers", false);
    getCodeDataObject(TUITreeView, m_tree, "tree", false);
    getCodeDataObject(TUISliderbar, m_slider, "slider", false);

    getCodeDataString("iconJoined", m_iconJoinPath);

    m_textCreator->SetPreLocalized(true);
    m_textOwner->SetPreLocalized(true);
    m_textTitle->SetPreLocalized(true);
    m_textPath->SetPreLocalized(true);
    m_textMembers->SetPreLocalized(true);

    setState(MS_closeable);
    setState(MS_closeDeactivates);

    if (UIDataSourceContainer *const container = SwgCuiChatRoomsHost::get().treeGetContainer(*m_tree))
        container->Clear();                                                                 // vtable +0x74

    registerMediatorObject(*m_buttonJoin, true);
    registerMediatorObject(*m_buttonLeave, true);
    registerMediatorObject(*m_buttonRefresh, true);
    registerMediatorObject(*m_buttonDone, true);
    registerMediatorObject(*m_buttonCreate, true);
    registerMediatorObject(*m_buttonDelete, true);
    registerMediatorObject(*m_tree, true);
    registerMediatorObject(*m_buttonWho, true);
}

SwgCuiChatRooms::~SwgCuiChatRooms()
{
    m_buttonJoin = nullptr;
    m_buttonLeave = nullptr;
    m_buttonRefresh = nullptr;
    m_buttonDone = nullptr;
    m_buttonCreate = nullptr;
    m_buttonDelete = nullptr;
    m_buttonWho = nullptr;
    m_textPath = nullptr;
    m_textTitle = nullptr;
    m_textCreator = nullptr;
    m_textOwner = nullptr;
    m_textMembers = nullptr;
    m_tree = nullptr;
    m_slider = nullptr;
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiChatRooms::performActivate()
{
    CuiManager::requestPointer(true);
    updateTree();
    updateText();
    updateButtons();
    m_buttonRefresh->SetVisible(true);
    m_callback->connect(CuiChatRoomManager::getTransceiver<CuiChatRoomManager::Messages::Modified>(), *this, &SwgCuiChatRooms::onRoomsModified);
    refresh();
}

void SwgCuiChatRooms::performDeactivate()
{
    m_callback->disconnect(CuiChatRoomManager::getTransceiver<CuiChatRoomManager::Messages::Modified>(), *this, &SwgCuiChatRooms::onRoomsModified);
    CuiManager::requestPointer(false);
}

void SwgCuiChatRooms::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonJoin)
        join();
    else if (context == m_buttonDone)
    {
        if (getButtonClose())
            static_cast<UIButton *>(getButtonClose())->Press();
    }
    else if (context == m_buttonLeave)
        leave();
    else if (context == m_buttonCreate)
        create();
    else if (context == m_buttonDelete)
        destroy(0, false);
    else if (context == m_buttonRefresh)
        CuiChatRoomManager::requestRoomsRefresh();
    else if (context == m_buttonWho)
        who();
}

void SwgCuiChatRooms::OnGenericSelectionChanged(UIWidget *context)
{
    if (context == m_tree)
    {
        updateText();
        updateButtons();
    }
}

void SwgCuiChatRooms::updateTree()
{
    SwgCuiChatRoomsHost &host = SwgCuiChatRoomsHost::get();
    UIDataSourceContainer *const container = host.treeGetContainer(*m_tree);
    if (!container)
        return;

    s_selfId = CuiChatRoomManager::getHost().getSelfAvatarId();
    const CuiChatRoomDataNode *const rooms = CuiChatRoomManager::findRoomNode(s_selfId.game);       // the game code is the root of the room tree
    if (!rooms)
        return;

    container->Attach(nullptr);
    host.treeSetContainer(*m_tree, nullptr, false);
    populateDataSource(*container, *rooms, m_iconJoinPath);
    host.treeSetContainer(*m_tree, container, true);
    container->Detach(nullptr);
}

void SwgCuiChatRooms::updateText()
{
    const CuiChatRoomDataNode *const roomNode = getSelectedChatRoom();
    if (!roomNode)
        return;

    Unicode::String creatorName;
    creatorName = CuiChatRoomManager::getHost().getShortName(roomNode->data.creator);
    Unicode::String ownerName;
    ownerName = CuiChatRoomManager::getHost().getShortName(roomNode->data.owner);

    m_textCreator->SetLocalText(creatorName);
    if (ownerName == creatorName)
        m_textOwner->SetVisible(false);
    else
    {
        m_textOwner->SetLocalText(ownerName);
        m_textOwner->SetVisible(true);
    }

    m_textPath->SetLocalText(Unicode::narrowToWide(roomNode->data.path));

    if (roomNode->data.title.empty())
        m_textTitle->SetVisible(false);
    else
    {
        m_textTitle->SetVisible(true);
        m_textTitle->SetLocalText(roomNode->data.title);
    }

    m_textMembers->SetVisible(false);
    Unicode::String str;
    const CuiChatRoomDataNode::AvatarVector &roomMembers = roomNode->getMembers();
    for (CuiChatRoomDataNode::AvatarVector::const_iterator it = roomMembers.begin(); it != roomMembers.end(); ++it)
    {
        Unicode::String memberName;
        memberName = CuiChatRoomManager::getHost().getShortName(it->chatId);
        str += memberName;
        str.append(1, static_cast<Unicode::unicode_char_t>('\n'));
        m_textMembers->SetVisible(true);
    }
    m_textMembers->SetLocalText(str);

    // the members text sits in a page that has to pack again
    if (UIPage *const parent = dynamic_cast<UIPage *>(m_textMembers->GetParent()))
        parent->SetPackDirty(true);
}

void SwgCuiChatRooms::updateButtons()
{
    const CuiChatRoomDataNode *const roomNode = getSelectedChatRoom();
    if (!roomNode || roomNode->data.roomId == 0)
    {
        m_buttonLeave->SetEnabled(false);
        m_buttonJoin->SetEnabled(false);
        m_buttonDelete->SetEnabled(false);
        m_buttonCreate->SetEnabled(false);
        m_buttonWho->SetEnabled(false);
        return;
    }

    const ChatAvatarId selfId = CuiChatRoomManager::getHost().getSelfAvatarId();
    const bool playerIsOperator = CuiChatRoomAvatar::equals(roomNode->data.owner, selfId) || CuiChatRoomAvatar::equals(roomNode->data.creator, selfId)
                                  || SwgCuiChatRoomsNodeQueries::isModerator(*roomNode, CuiChatRoomAvatar::getFullName(selfId));
    const bool isRoomEntered = CuiChatRoomManager::isRoomEntered(roomNode->data.roomId);

    m_buttonLeave->SetEnabled(isRoomEntered);                                               // vtable +0xb4's neighbour: the enabled flag
    m_buttonJoin->SetEnabled(!isRoomEntered);
    m_buttonDelete->SetEnabled(playerIsOperator);
    m_buttonCreate->SetEnabled(true);
    m_buttonWho->SetEnabled(isRoomEntered);
}

void SwgCuiChatRooms::onRoomsModified(const uint32_t &roomId)
{
    if (roomId == 0)
    {
        updateTree();
        m_buttonRefresh->SetVisible(true);
        return;
    }
    const CuiChatRoomDataNode *const node = CuiChatRoomManager::findRoomNode(roomId);
    if (node)
        updateRoomNode(*node);
}

void SwgCuiChatRooms::updateRoomNode(const CuiChatRoomDataNode &node)
{
    const CuiChatRoomDataNode *const selectedNode = getSelectedChatRoom();
    if (selectedNode && selectedNode->data.roomId == node.data.roomId)
        updateText();
    updateButtons();

    SwgCuiChatRoomsHost &host = SwgCuiChatRoomsHost::get();
    UIDataSourceContainer *const container = host.treeGetContainer(*m_tree);
    if (!container)
        return;

    UIDataSourceBase *const dsb = dynamic_cast<UIDataSourceBase *>(container->GetObjectFromPath(node.data.path.c_str(), TUIDataSourceBase));
    if (!dsb)
    {
        Warning("Received a roomnode update but room does not exist in the data tree.");
        return;
    }
    setupDataSourceObject(*dsb, node, m_iconJoinPath);
    host.treeSetContainer(*m_tree, container, true);                                        // forces a re-cache
}

// the room of the selected row: the names of the tree nodes from the root down, below the player's game code
const CuiChatRoomDataNode *SwgCuiChatRooms::getSelectedChatRoom() const
{
    SwgCuiChatRoomsHost &host = SwgCuiChatRoomsHost::get();
    const int row = host.treeGetSelectedRow(*m_tree);
    const UIBaseObject *node = host.treeGetNodeAt(*m_tree, row);
    const UIBaseObject *const root = host.treeGetContainer(*m_tree);

    std::string path;
    for (; node && node != root; node = dynamic_cast<const UIDataSourceContainer *>(node->GetParent()))
    {
        if (!path.empty())
            path = node->GetName() + "." + path;
        else
            path = node->GetName();
    }
    path = s_selfId.game + "." + path;
    return CuiChatRoomManager::findRoomNode(path);
}

void SwgCuiChatRooms::join()
{
    const CuiChatRoomDataNode *const roomNode = getSelectedChatRoom();
    if (!roomNode)
        return;
    Unicode::String result;
    if (!CuiChatRoomManager::enterRoom(roomNode->data.roomId, roomNode, result))
        CuiMessageBox::createInfoBox(result);
}

void SwgCuiChatRooms::refresh() { CuiChatRoomManager::requestRoomsRefresh(); }

void SwgCuiChatRooms::leave()
{
    const CuiChatRoomDataNode *const roomNode = getSelectedChatRoom();
    if (!roomNode || !CuiChatRoomManager::isRoomEntered(roomNode->data.roomId))
        return;
    Unicode::String result;
    if (!CuiChatRoomManager::leaveRoom(roomNode->data.path, result))
        CuiMessageBox::createInfoBox(result);
}

void SwgCuiChatRooms::create()
{
    const CuiChatRoomDataNode *const roomNode = getSelectedChatRoom();
    if (!roomNode || roomNode->data.roomId == 0)
        return;
    CuiWorkspaceHost *const workspace = getContainingWorkspace();
    if (!workspace)
        return;

    SwgCuiChatRoomsCreate *mediator = dynamic_cast<SwgCuiChatRoomsCreate *>(workspace->findMediatorByType(typeid(SwgCuiChatRoomsCreate)));
    if (!mediator)
    {
        mediator = SwgCuiChatRoomsCreate::createInto(workspace->getPage());
        if (!mediator)
            return;
        workspace->addMediator(*mediator);
    }
    mediator->activate();
    workspace->focusMediator(*mediator, true);
    mediator->setRootPath(roomNode->data.path);
}

void SwgCuiChatRooms::destroy(uint32_t roomId, bool confirmed)
{
    const CuiChatRoomDataNode *const roomNode = roomId ? CuiChatRoomManager::findRoomNode(roomId) : getSelectedChatRoom();
    if (!roomNode)
        return;

    if (!confirmed)
    {
        m_roomIdToDestroy = roomNode->data.roomId;
        CuiMessageBox *const box = CuiMessageBox::createYesNoBox(CuiChatRoomManager::getHost().localize(StringId("ui_chatroom", "confirm_destroy_room")));
        if (box)
            m_callback->connect(box->getTransceiverClosed(), *this, &SwgCuiChatRooms::onMessageBoxClosedConfirmDestroy);
        return;
    }

    Unicode::String result;
    if (!CuiChatRoomManager::destroyRoom(roomNode->data.roomId, result))
        CuiMessageBox::createInfoBox(result);
}

void SwgCuiChatRooms::who()
{
    const CuiChatRoomDataNode *const roomNode = getSelectedChatRoom();
    if (!roomNode)
        return;
    Unicode::String param;
    UIUtils::FormatInteger(param, static_cast<int>(roomNode->data.roomId));
    SwgCuiChatRoomsHost::get().performAction("chatRoomWho", param);
}

// a yes (4) or ok (1) answer to the confirmation destroys the room
void SwgCuiChatRooms::onMessageBoxClosedConfirmDestroy(const CuiMessageBox &box)
{
    if (box.completedAffirmative())
        destroy(m_roomIdToDestroy, true);
}
