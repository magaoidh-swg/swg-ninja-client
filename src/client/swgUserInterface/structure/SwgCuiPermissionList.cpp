// SwgCuiPermissionList.cpp -- see SwgCuiPermissionList.h.
#include "SwgCuiPermissionList.h"

#include "CuiManager.h"
#include "CuiManagersHost.h"
#include "CuiMediatorFactory.h"
#include "CuiStringIdsDialogs.h"
#include "SurveyConsentMessages.h"
#include "UIButton.h"
#include "UIComboBox.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIList.h"
#include "UIPage.h"
#include "UIText.h"
#include "UnicodeUtils.h"

const char *const SwgCuiPermissionList::PagePath = "/PDA.PermissionList";
const char *const SwgCuiPermissionList::CommandName = "permissionListModify";

namespace
{
    const Unicode::String &emptyString()
    {
        static const Unicode::String s_empty;
        return s_empty;
    }

    Unicode::String fromU16(const std::u16string &s) { return Unicode::String(s.begin(), s.end()); }
}

SwgCuiPermissionList::SwgCuiPermissionList(UIPage &page)
: CuiMediator("SwgCuiPermissionList", page),
  UIEventCallback(),
  UINotification(),
  MessageDispatch::Receiver(),
  m_titleText(nullptr),
  m_memberList(nullptr),
  m_currentName(),
  m_listName(),
  m_addButton(nullptr),
  m_removeButton(nullptr),
  m_closeButton(nullptr),
  m_addPage(nullptr),
  m_addOk(nullptr),
  m_addCancel(nullptr),
  m_addCombo(nullptr),
  m_nearbyPeople()
{
    setState(MS_closeable);
    setState(MS_closeDeactivates);
    removeState(MS_iconifiable);

    getCodeDataObject(TUIText, m_titleText, "titleText", false);
    getCodeDataObject(TUIList, m_memberList, "userList", false);
    getCodeDataObject(TUIButton, m_addButton, "buttonAdd", false);
    getCodeDataObject(TUIButton, m_removeButton, "buttonRemove", false);
    getCodeDataObject(TUIButton, m_closeButton, "closebutton", false);
    getCodeDataObject(TUIPage, m_addPage, "addPg", false);
    getCodeDataObject(TUIButton, m_addOk, "addOk", false);
    getCodeDataObject(TUIButton, m_addCancel, "addCancel", false);
    getCodeDataObject(TUIComboBox, m_addCombo, "addInput", false);

    m_memberList->GetDataSource()->Clear();                                     // [list + 0x120] vtable +0x74
    m_addCombo->GetDataSource()->Clear();                                       // vtable +0x74

    m_titleText->SetLocalText(CuiStringIdsDialogs::permissionlist_title().localize());
}

// the pointers to the widgets are cleared (the widgets belong to the page)
SwgCuiPermissionList::~SwgCuiPermissionList()
{
    m_memberList = nullptr;
    m_addButton = nullptr;
    m_removeButton = nullptr;
    m_closeButton = nullptr;
}

SwgCuiPermissionList *SwgCuiPermissionList::createInto(UIPage &parent)
{
    UIPage *const duplicate = CuiMediatorFactory::duplicateInto(parent, PagePath);
    if (!duplicate)
        return nullptr;
    return new SwgCuiPermissionList(*duplicate);                                // operator new(0xe0)
}

// the pointer is requested and the callbacks of the four widgets attached (add, remove, close, list)
void SwgCuiPermissionList::performActivate()
{
    CuiManager::requestPointer(true);
    m_addButton->AddCallback(this);
    m_removeButton->AddCallback(this);
    m_closeButton->AddCallback(this);
    m_memberList->AddCallback(this);
}

void SwgCuiPermissionList::performDeactivate()
{
    CuiManager::requestPointer(false);
    m_addButton->RemoveCallback(this);
    m_removeButton->RemoveCallback(this);
    m_closeButton->RemoveCallback(this);
    m_memberList->RemoveCallback(this);
}

bool SwgCuiPermissionList::close()
{
    deactivate();
    return true;
}

Unicode::String SwgCuiPermissionList::makeModifyParameters(const Unicode::String &name, const Unicode::String &listName, const char *action)
{
    Unicode::String params;
    params += name;
    params += Unicode::narrowToWide(" ");
    params += listName;
    params += Unicode::narrowToWide(" ");
    params += Unicode::narrowToWide(action);                                    // "remove" / "add"
    return params;
}

void SwgCuiPermissionList::OnButtonPressed(UIWidget *context)
{
    if (context == m_addButton)
    {
        // the add page: the combo box starts empty, the page is shown and gets the callbacks of its two buttons
        m_addCombo->SetProperty(UILowerString("SelectedText"), emptyString());          // vtable +0x2c
        m_addPage->SetProperty(UILowerString("visible"), Unicode::narrowToWide("true"));
        m_addOk->AddCallback(this);
        m_addCancel->AddCallback(this);
    }
    else if (context == m_removeButton)
    {
        if (m_currentName == emptyString())
            return;

        NetworkId playerId = CuiManagersHost::get().getPlayerNetworkId();       // Game::getPlayer
        CuiManagersHost::get().enqueueCommand(std::string(CommandName), playerId, makeModifyParameters(m_currentName, m_listName, "remove"));
        close();
    }
    else if (context == m_closeButton)
    {
        close();
    }
    else if (context == m_addOk)
    {
        m_addPage->SetProperty(UILowerString("visible"), Unicode::narrowToWide("false"));
        m_addOk->RemoveCallback(this);
        m_addCancel->RemoveCallback(this);

        Unicode::String name;
        m_addCombo->GetProperty(UILowerString("SelectedText"), name);                    // vtable +0x34

        NetworkId playerId = CuiManagersHost::get().getPlayerNetworkId();
        CuiManagersHost::get().enqueueCommand(std::string(CommandName), playerId, makeModifyParameters(name, m_listName, "add"));
        close();
    }
    else if (context == m_addCancel)
    {
        m_addPage->SetProperty(UILowerString("visible"), Unicode::narrowToWide("false"));
        m_addOk->RemoveCallback(this);
        m_addCancel->RemoveCallback(this);
    }
}

// the name of the selected member
void SwgCuiPermissionList::OnGenericSelectionChanged(UIWidget *context)
{
    if (context != m_memberList)
        return;

    const UIData *const data = m_memberList->GetDataAtRow(m_memberList->GetLastSelectedRow());
    if (data)
        data->GetProperty(UIList::DataProperties::TEXT, m_currentName);                 // vtable +0x34 with "Text"
}

// ret 0xc
void SwgCuiPermissionList::Notify(UINotificationServer *, UIBaseObject *, Code)
{
}

void SwgCuiPermissionList::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &)
{
}

void SwgCuiPermissionList::setData(const PermissionListCreateMessage &msg)
{
    // the current members: the rows of the list
    UIDataSource *dataSource = m_memberList->GetDataSource();
    dataSource->Clear();
    const std::vector<std::u16string> &members = msg.getCurrentMembers();
    for (std::vector<std::u16string>::const_iterator i = members.begin(); i != members.end(); ++i)
    {
        UIData *const data = new UIData;
        data->SetProperty(UIList::DataProperties::TEXT, fromU16(*i));                  // vtable +0x2c
        dataSource->AddChild(data);                                                    // vtable +0x40
    }

    // the people nearby: the rows of the combo box
    dataSource = m_addCombo->GetDataSource();
    dataSource->Clear();
    m_nearbyPeople.clear();
    const std::vector<std::u16string> &nearby = msg.getNearbyPeople();
    for (std::vector<std::u16string>::const_iterator i = nearby.begin(); i != nearby.end(); ++i)
        m_nearbyPeople.push_back(fromU16(*i));
    for (std::vector<Unicode::String>::const_iterator i = m_nearbyPeople.begin(); i != m_nearbyPeople.end(); ++i)
    {
        UIData *const data = new UIData;
        data->SetProperty(UIList::DataProperties::TEXT, *i);
        dataSource->AddChild(data);
    }

    m_listName = fromU16(msg.getListName());

    m_titleText->SetLocalText(CuiStringIdsDialogs::permissionlist_title().localize() + m_listName);
}
