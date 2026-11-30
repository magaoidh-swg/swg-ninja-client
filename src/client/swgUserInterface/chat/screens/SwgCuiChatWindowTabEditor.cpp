// SwgCuiChatWindowTabEditor.cpp -- see SwgCuiChatWindowTabEditor.h.
#include "SwgCuiChatWindowTabEditor.h"

#include "CuiChatRoomDataNode.h"
#include "CuiChatRoomManager.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "Fatal.h"
#include "SwgCuiChatRoomsHost.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UILowerString.h"
#include "UIList.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UnicodeUtils.h"

#include <set>
#include <vector>

namespace
{
    const UILowerString &propChannelName() { static const UILowerString p("ChannelName"); return p; }
    const UILowerString &propChannelType() { static const UILowerString p("ChannelType"); return p; }
}

SwgCuiChatWindowTabEditor::ChangeCompletedTransceiver &SwgCuiChatWindowTabEditor::getChangeCompletedTransceiver()
{
    static ChangeCompletedTransceiver transceiver;
    return transceiver;
}

bool SwgCuiChatWindowTabEditor::getChannelIdFromList(UIList &list, ChannelId &id)
{
    const long indexAvailable = list.GetLastSelectedRow();
    if (indexAvailable < 0)
        return false;

    const UIData *const data = list.GetDataAtRow(indexAvailable);
    if (!data)
    {
        Warning("Bad index");
        return false;
    }

    int type = 0;
    if (!data->GetPropertyInteger(propChannelType(), type))
    {
        Warning("No type");
        return false;
    }
    id.type = static_cast<SwgCuiChatWindow::ChannelType>(type);

    if (type == SwgCuiChatWindow::CT_chatRoom)
    {
        std::string name;
        if (!data->GetPropertyNarrow(propChannelName(), name))
        {
            Warning("Channel with no name");
            return false;
        }
        id.setName(name);
    }
    else
        id.updateDefaultName();
    return true;
}

UIData *SwgCuiChatWindowTabEditor::createDataFromChannelId(const ChannelId &id)
{
    UIData *const data = new UIData;
    data->SetProperty(UIList::DataProperties::TEXT, id.getDisplayName());                  // vtable +0x2c
    data->SetPropertyNarrow(propChannelName(), id.getName());
    data->SetPropertyInteger(propChannelType(), static_cast<int>(id.type));
    return data;
}

SwgCuiChatWindowTabEditor::SwgCuiChatWindowTabEditor(UIPage &page) :
    CuiMediator("SwgCuiChatWindow::TabEditor", page),
    UIEventCallback(),
    m_tab(new Tab),
    m_buttonOk(nullptr),
    m_buttonCancel(nullptr),
    m_buttonAdd(nullptr),
    m_buttonRemove(nullptr),
    m_buttonJoin(nullptr),
    m_buttonDefault(nullptr),
    m_listAvailable(nullptr),
    m_listCurrent(nullptr),
    m_textDefault(nullptr),
    m_textboxSetName(nullptr),
    m_ignoreListChange(false)
{
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    getCodeDataObject(TUIButton, m_buttonAdd, "buttonAdd", false);
    getCodeDataObject(TUIButton, m_buttonRemove, "buttonRemove", false);
    getCodeDataObject(TUIButton, m_buttonJoin, "buttonJoin", false);
    getCodeDataObject(TUIButton, m_buttonDefault, "buttonDefault", false);
    getCodeDataObject(TUIList, m_listAvailable, "listAvailable", false);
    getCodeDataObject(TUIList, m_listCurrent, "listCurrent", false);
    getCodeDataObject(TUIText, m_textDefault, "textDefault", false);
    getCodeDataObject(TUITextbox, m_textboxSetName, "textboxSetName", false);

    setState(MS_closeable);
    m_listAvailable->GetDataSource()->Clear();                                              // vtable +0x74
    m_listCurrent->GetDataSource()->Clear();

    registerMediatorObject(*m_buttonOk, true);
    registerMediatorObject(*m_buttonCancel, true);
    registerMediatorObject(*m_buttonAdd, true);
    registerMediatorObject(*m_buttonRemove, true);
    registerMediatorObject(*m_buttonJoin, true);
    registerMediatorObject(*m_buttonDefault, true);
    registerMediatorObject(*m_listAvailable, true);
    registerMediatorObject(*m_listCurrent, true);

    m_textDefault->SetPreLocalized(true);
}

SwgCuiChatWindowTabEditor::~SwgCuiChatWindowTabEditor()
{
    m_buttonOk = nullptr;
    m_buttonCancel = nullptr;
    m_buttonAdd = nullptr;
    m_buttonRemove = nullptr;
    m_buttonJoin = nullptr;
    m_buttonDefault = nullptr;
    m_listAvailable = nullptr;
    m_listCurrent = nullptr;
    m_textDefault = nullptr;
    m_textboxSetName = nullptr;
    delete m_tab;
    m_tab = nullptr;
}

void SwgCuiChatWindowTabEditor::performActivate()
{
    CuiManager::requestPointer(true);
    m_textboxSetName->SetFocus();
}

void SwgCuiChatWindowTabEditor::performDeactivate()
{
    m_tab->setTabId(-1);
    CuiManager::requestPointer(false);
}

void SwgCuiChatWindowTabEditor::OnGenericSelectionChanged(UIWidget *context)
{
    if (m_ignoreListChange)
        return;

    UIList *other = nullptr;
    if (context == m_listCurrent)
        other = m_listAvailable;
    else if (context == m_listAvailable)
        other = m_listCurrent;
    else
        return;

    m_ignoreListChange = true;
    other->SelectRow(-1);
    updateFromListState();
    m_ignoreListChange = false;
}

bool SwgCuiChatWindowTabEditor::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (msg.Type == UIMessage::LeftMouseDoubleClick)
    {
        if (context == m_listCurrent)
        {
            removeChannel();
            return false;
        }
        if (context == m_listAvailable)
        {
            addChannel();
            return false;
        }
    }
    return true;
}

void SwgCuiChatWindowTabEditor::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
    {
        const Unicode::String &newUserAssignedName = m_textboxSetName->GetLocalText();
        if (newUserAssignedName != m_tab->getName())
            m_tab->setUserAssignedName(newUserAssignedName);
        getChangeCompletedTransceiver().emitMessage(*m_tab);                                // the chat window updates the real tab
        closeThroughWorkspace();
    }
    else if (context == m_buttonCancel)
        closeThroughWorkspace();
    else if (context == m_buttonAdd)
        addChannel();
    else if (context == m_buttonRemove)
        removeChannel();
    else if (context == m_buttonJoin)
        joinChannel();
    else if (context == m_buttonDefault)
        setDefaultChannel();
}

SwgCuiChatWindowTabEditor *SwgCuiChatWindowTabEditor::createInto(UIPage &parent)
{
    UIPage *const dupe = CuiMediatorFactory::duplicateInto(parent, "/pda.ChatTabEditor");
    if (!dupe)
        return nullptr;
    dupe->Center();
    return new SwgCuiChatWindowTabEditor(*dupe);
}

void SwgCuiChatWindowTabEditor::updateFromListState()
{
    const long indexAvailable = m_listAvailable->GetLastSelectedRow();
    const long indexCurrent = m_listCurrent->GetLastSelectedRow();

    m_buttonAdd->SetEnabled(indexAvailable >= 0);
    m_buttonRemove->SetEnabled(indexCurrent >= 0);
    m_buttonDefault->SetEnabled(true);

    if (m_tab->channelsEmpty())
        m_textDefault->SetLocalText(UIString());
    else
        m_textDefault->SetLocalText(m_tab->getDefaultChannel().getDisplayName());
}

void SwgCuiChatWindowTabEditor::setTab(const Tab &tab)
{
    m_tab->copy(tab, false);
    m_tab->setTabId(tab.getTabId());
    reset();
    updateFromListState();
}

int SwgCuiChatWindowTabEditor::getTabId() const { return m_tab->getTabId(); }

void SwgCuiChatWindowTabEditor::reset()
{
    m_ignoreListChange = true;

    UIDataSource *const dsAvailable = m_listAvailable->GetDataSource();
    dsAvailable->Clear();
    UIDataSource *const dsCurrent = m_listCurrent->GetDataSource();
    dsCurrent->Clear();

    // the channels of the tab
    Tab::ChannelVector cv;
    m_tab->getChannels(cv);
    for (Tab::ChannelVector::const_iterator it = cv.begin(); it != cv.end(); ++it)
        dsCurrent->AddChild(createDataFromChannelId(*it));                                  // vtable +0x40

    // the fixed channels the tab lacks, sorted (the set orders them)
    typedef std::set<ChannelId> ChannelSet;
    ChannelSet cs;
    for (int i = static_cast<int>(SwgCuiChatWindow::CT_chatRoom) + 1; i < static_cast<int>(SwgCuiChatWindow::CT_numTypes); ++i)
    {
        const ChannelId id(static_cast<SwgCuiChatWindow::ChannelType>(i));
        if (!m_tab->hasChannel(id))
            cs.insert(id);
    }
    for (ChannelSet::const_iterator it = cs.begin(); it != cs.end(); ++it)
        dsAvailable->AddChild(createDataFromChannelId(*it));

    // the chat rooms the player has entered
    CuiChatRoomManager::ChatRoomsEnteredVector rv;
    CuiChatRoomManager::getEnteredRooms(rv);
    for (CuiChatRoomManager::ChatRoomsEnteredVector::const_iterator it = rv.begin(); it != rv.end(); ++it)
    {
        const CuiChatRoomDataNode *const roomNode = CuiChatRoomManager::findRoomNode(*it);
        if (!roomNode)
            continue;
        const ChannelId chatRoomChannel(SwgCuiChatWindow::CT_chatRoom, roomNode->getFullPath());
        if (!m_tab->hasChannel(chatRoomChannel))
            dsAvailable->AddChild(createDataFromChannelId(chatRoomChannel));
    }

    m_ignoreListChange = false;
    m_textboxSetName->SetLocalText(m_tab->getName());
}

void SwgCuiChatWindowTabEditor::addChannel()
{
    ChannelId id;
    if (!getChannelIdFromList(*m_listAvailable, id))
        return;
    const long selectedIndex = m_listAvailable->GetLastSelectedRow();
    m_tab->addChannel(id);
    reset();
    m_listAvailable->SelectRow(selectedIndex);
    updateFromListState();
}

void SwgCuiChatWindowTabEditor::removeChannel()
{
    ChannelId id;
    if (!getChannelIdFromList(*m_listCurrent, id))
        return;
    const long selectedIndex = m_listCurrent->GetLastSelectedRow();
    m_tab->removeChannel(id);
    reset();
    m_listCurrent->SelectRow(selectedIndex);
    updateFromListState();
}

// the chat room browser (the action name, the empty parameter)
void SwgCuiChatWindowTabEditor::joinChannel()
{
    SwgCuiChatRoomsHost::get().performAction("chatRoomBrowser", Unicode::String());
}

void SwgCuiChatWindowTabEditor::setDefaultChannel()
{
    ChannelId id;
    if (!getChannelIdFromList(*m_listCurrent, id))
        return;
    m_tab->setDefaultChannel(id);
    m_textboxSetName->SetLocalText(m_tab->getName());
    updateFromListState();
}

bool SwgCuiChatWindowTabEditor::handleChatRoomJoin(const CuiChatRoomDataNode &roomNode)
{
    m_tab->addChannel(ChannelId(SwgCuiChatWindow::CT_chatRoom, roomNode.getFullPath()));
    reset();
    return true;
}

void SwgCuiChatWindowTabEditor::handleChatRoomLeave(const CuiChatRoomDataNode &roomNode)
{
    m_tab->removeChannel(ChannelId(SwgCuiChatWindow::CT_chatRoom, roomNode.getFullPath()));
    reset();
}
