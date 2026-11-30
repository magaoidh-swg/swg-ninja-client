// SwgCuiCommunity_Ignore.cpp -- see SwgCuiCommunity_Ignore.h.
#include "SwgCuiCommunity_Ignore.h"

#include "CommunityManager.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIList.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UITextbox.h"
#include "UnicodeUtils.h"

SwgCuiCommunity::Ignore::Ignore(UIPage &page, const SwgCuiCommunity &communityMediator)
: CuiMediator("SwgCuiCommunity_Ignore", page),                                                  // name
  UIEventCallback(),
  m_communityMediator(communityMediator),
  m_removeButton(nullptr),
  m_addButton(nullptr),
  m_nameTextBox(nullptr),
  m_ignoreList(nullptr),
  m_callBack(new MessageDispatch::Callback),
  m_ignoreListPopulated(false)
{
    m_callBack->connect(*this, &SwgCuiCommunity::Ignore::onIgnoreListChanged, static_cast<CommunityManager::Messages::IgnoreListChanged *>(nullptr));

    getCodeDataObject(TUIButton, m_removeButton, "buttonRemove", false);
    registerMediatorObject(*m_removeButton, true);

    getCodeDataObject(TUIButton, m_addButton, "buttonAdd", false);
    registerMediatorObject(*m_addButton, true);

    getCodeDataObject(TUITextbox, m_nameTextBox, "textboxName", false);                           // type 0x24
    registerMediatorObject(*m_nameTextBox, true);
    m_nameTextBox->SetEditable(true);
    m_nameTextBox->SetLocalText(Unicode::String());                                               // the empty string

    getCodeDataObject(TUIList, m_ignoreList, "listIgnore", false);                                // type 0x17
    registerMediatorObject(*m_ignoreList, true);
    m_ignoreList->SetSelectionAllowedMultiRow(true);
}

SwgCuiCommunity::Ignore::~Ignore()
{
    delete m_callBack;                                                                            // virtual deleting destructor
    m_callBack = nullptr;
    m_removeButton = nullptr;
    m_addButton = nullptr;
    m_nameTextBox = nullptr;
    m_ignoreList = nullptr;
}

void SwgCuiCommunity::Ignore::performActivate()
{
    // the list is built once: the community window can be opened before the ignore list is synchronized
    if (!m_ignoreListPopulated)
        buildIgnoreList();
}

void SwgCuiCommunity::Ignore::performDeactivate()
{
}

void SwgCuiCommunity::Ignore::OnButtonPressed(UIWidget *context)
{
    if (context == m_removeButton)
        removeSelectedItems();
    else if (context == m_addButton)
        addIgnoreName();
}

bool SwgCuiCommunity::Ignore::OnMessage(UIWidget *context, const UIMessage &message)
{
    bool result = true;
    if (context == m_nameTextBox && message.Keystroke == UIMessage::Enter && message.Type == UIMessage::KeyDown)
    {
        addIgnoreName();
        result = false;
    }
    return result;
}

void SwgCuiCommunity::Ignore::addIgnoreName() const
{
    Unicode::String name;
    m_nameTextBox->GetLocalText(name);
    CommunityManager::addIgnore(name);
    m_nameTextBox->SetLocalText(Unicode::String());
}

void SwgCuiCommunity::Ignore::removeSelectedItems()
{
    SwgCuiCommunity::UnicodeStringVector removedItems;
    m_communityMediator.removeSelectedItemsFromList(*m_ignoreList, removedItems);
    for (SwgCuiCommunity::UnicodeStringVector::const_iterator i = removedItems.begin(); i != removedItems.end(); ++i)
        CommunityManager::removeIgnore(*i);
}

void SwgCuiCommunity::Ignore::onIgnoreListChanged(const CommunityManager::Messages::IgnoreListChanged::Status &)
{
    buildIgnoreList();
}

void SwgCuiCommunity::Ignore::buildIgnoreList()
{
    const CommunityManager::IgnoreList &ignoreList = CommunityManager::getIgnoreList();

    m_ignoreListPopulated = true;                                                                 // +0xa0
    m_ignoreList->Clear();

    for (CommunityManager::IgnoreList::const_iterator i = ignoreList.begin(); i != ignoreList.end(); ++i)
    {
        const Unicode::String &name = i->second;                                                  // node +0x1c
        if (!name.empty())
            m_communityMediator.addItemToSortedList(*m_ignoreList, name, Unicode::wideToNarrow(name));
    }
}
