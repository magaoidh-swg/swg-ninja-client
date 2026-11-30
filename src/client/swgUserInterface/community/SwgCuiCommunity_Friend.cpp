// SwgCuiCommunity_Friend.cpp -- see SwgCuiCommunity_Friend.h.
#include "SwgCuiCommunity_Friend.h"

#include "ClientTextManager.h"
#include "CommunityManager.h"
#include "CreatureObject.h"
#include "CuiManagersHost.h"
#include "CuiMessageBox.h"
#include "CuiStringIdsCommunity.h"
#include "CuiStringVariablesData.h"
#include "CuiStringVariablesManager.h"
#include "Game.h"
#include "GuildObject.h"
#include "LocalMachineOptionManager.h"
#include "SwgCuiPersistentMessageComposer.h"
#include "TextIterator.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComboBox.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UITable.h"
#include "UITableModelDefault.h"
#include "UITextbox.h"
#include "UnicodeUtils.h"

#include <set>

// the out-of-line definitions below name the class through this alias
using Page = SwgCuiCommunity::Friend;

namespace
{
    bool s_confirmRemoval = false;

    // the friend table's model: dynamic_cast of the table's +0x120 model to UITableModelDefault
    UITableModelDefault *tableModel(UITable &table)
    {
        return dynamic_cast<UITableModelDefault *>(table.GetTableModel());
    }

    // a cell's text without its colour codes (TextIterator, getPrintableText)
    Unicode::String withoutCodes(Unicode::String const &cell)
    {
        return TextIterator(cell).getPrintableText();
    }

    // wraps text in the online status colour (ClientTextManager)
    void appendOnlineColoured(Unicode::String &out, Unicode::String const &text)
    {
        out += ClientTextManager::getColorCode(ClientTextManager::TT_onlineStatus);
        out += text;
        out += ClientTextManager::getResetTagCode();
    }

    // the name column: coloured while the friend is online
    Unicode::String nameCell(Unicode::String const &name, bool online)
    {
        Unicode::String cell;
        if (online)
            appendOnlineColoured(cell, name);
        else
            cell += name;
        return cell;
    }

    // the status column: "online" (coloured) or "offline", with a '*' when the online status is announced
    Unicode::String statusCell(bool online, bool notify)
    {
        Unicode::String cell;
        if (online)
            appendOnlineColoured(cell, CuiStringIdsCommunity::friend_status_online().localize());
        else
            cell += CuiStringIdsCommunity::friend_status_offline().localize();
        if (notify)
            cell.push_back(static_cast<Unicode::unicode_char_t>('*'));
        return cell;
    }

    // calls `visit` with the printable name of every selected row that has one, in row order (GetRowCount, IsRowSelected,
    // GetValueAtText vtable +0x74)
    template <typename Visit>
    void forSelectedNames(UITable &table, Visit visit)
    {
        UITableModelDefault *const model = tableModel(table);
        if (model == nullptr)
            return;
        for (int row = 0; row < table.GetRowCount(); ++row)
        {
            if (!table.IsRowSelected(row))
                continue;
            Unicode::String cell;
            if (model->GetValueAtText(row, Page::C_name, cell))
                visit(withoutCodes(cell));
        }
    }
}

bool Page::getFriendRemovalConfirmation() { return s_confirmRemoval; }
void Page::setFriendRemovalConfirmation(bool on) { s_confirmRemoval = on; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

// mediator name: the two community connections, the controls in the order the original fetches them, an empty table, then the
// removal confirmation option
Page::Friend(UIPage &tabPage, SwgCuiCommunity const &owner)
    : CuiMediator("SwgCuiCommunity_Friend", tabPage),
      UIEventCallback(),
      m_communityMediator(owner),
      m_removeButton(nullptr),
      m_mailButton(nullptr),
      m_selectAllButton(nullptr),
      m_addButton(nullptr),
      m_clearButton(nullptr),
      m_nameTextBox(nullptr),
      m_groupTextBox(nullptr),
      m_groupComboBox(nullptr),
      m_commentTextBox(nullptr),
      m_notifyOnlineStatusCheckBox(nullptr),
      m_hideOfflineCheckBox(nullptr),
      m_removalConfirmationCheckBox(nullptr),
      m_friendTable(nullptr),
      m_callBack(new MessageDispatch::Callback),
      m_friendListPopulated(false)
{
    m_callBack->connect(*this, &Friend::onFriendListChanged, static_cast<CommunityManager::Messages::FriendListChanged *>(nullptr));
    m_callBack->connect(*this, &Friend::onFriendOnlineStatusChanged, static_cast<CommunityManager::Messages::FriendOnlineStatusChanged *>(nullptr));

    // every control is registered for callbacks right after it is fetched
    auto bind = [this](UITypeID type, auto *&control, char const *name)
    {
        getCodeDataObject(type, control, name, false);
        registerMediatorObject(*control, true);
    };
    // an editable, empty text box with a length limit
    auto prepareEntry = [](UITextbox &box, int limit)
    {
        box.SetEditable(true);
        box.SetLocalText(Unicode::String());
        box.SetMaximumCharacters(limit);
    };

    bind(TUIButton, m_removeButton, "buttonRemove");          // type 0xe
    bind(TUIButton, m_mailButton, "buttonMailGroup");
    bind(TUIButton, m_selectAllButton, "buttonSelectAll");
    bind(TUIButton, m_addButton, "buttonAdd");
    bind(TUIButton, m_clearButton, "buttonClear");

    bind(TUITextbox, m_nameTextBox, "textboxName");           // type 0x24
    prepareEntry(*m_nameTextBox, 32);
    bind(TUITextbox, m_groupTextBox, "textboxGroup");
    prepareEntry(*m_groupTextBox, 16);
    bind(TUIComboBox, m_groupComboBox, "comboGroup");         // type 0x10
    bind(TUITextbox, m_commentTextBox, "textboxComment");
    prepareEntry(*m_commentTextBox, 32);

    bind(TUICheckbox, m_notifyOnlineStatusCheckBox, "checkNotify");               // type 0xf
    bind(TUICheckbox, m_hideOfflineCheckBox, "checkHideOffline");
    bind(TUICheckbox, m_removalConfirmationCheckBox, "checkRemoveConfirmation");

    bind(TUITable, m_friendTable, "tableFriends");            // type 0x55
    m_friendTable->SetPropertyBoolean(UITable::PropertyName::SelectionAllowedMultiRow, true);

    // whatever the UI builder left in the table goes
    if (UITableModelDefault *const model = tableModel(*m_friendTable))
        model->ClearTable();

    CurrentUserOptionManager::registerOption(s_confirmRemoval, "SwgClientUserInterface", "FriendRemovalConfirmation");
}

Page::~Friend()
{
    delete m_callBack;
    m_callBack = nullptr;

    m_removeButton = m_mailButton = m_selectAllButton = m_addButton = m_clearButton = nullptr;
    m_nameTextBox = m_groupTextBox = m_commentTextBox = nullptr;
    m_groupComboBox = nullptr;
    m_notifyOnlineStatusCheckBox = m_hideOfflineCheckBox = m_removalConfirmationCheckBox = nullptr;
    m_friendTable = nullptr;
}

// the table is built on the first activation only (the window may open before the friend list arrives); no selection, remove disabled,
// the two option boxes show the current settings
void Page::performActivate()
{
    if (!m_friendListPopulated)
        buildFriendList();

    m_friendTable->SelectRow(-1);
    m_removeButton->SetEnabled(false);
    m_hideOfflineCheckBox->SetChecked(CommunityManager::isHideOfflineFriends(), true);
    m_removalConfirmationCheckBox->SetChecked(s_confirmRemoval, true);
}

// empty in the original
void Page::performDeactivate()
{
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

void Page::removeSelectedFriends()
{
    forSelectedNames(*m_friendTable, [this](Unicode::String const &name) { removeFriendFromServer(name); });
}

void Page::OnButtonPressed(UIWidget *widget)
{
    if (widget == m_removeButton)
    {
        if (!m_removalConfirmationCheckBox->IsChecked())
        {
            removeSelectedFriends();
            return;
        }

        // "a, b, c": the selected friends; nothing selected asks nothing
        Unicode::String names;
        forSelectedNames(*m_friendTable, [&names](Unicode::String const &name) {
            if (!names.empty())
            {
                names.push_back(static_cast<Unicode::unicode_char_t>(','));
                names.push_back(static_cast<Unicode::unicode_char_t>(' '));
            }
            names += name;
        });
        if (names.empty())
            return;

        CuiStringVariablesData variables;
        variables.sourceName = names;
        Unicode::String question;
        CuiStringVariablesManager::process(CuiStringIdsCommunity::friend_remove_confirmation(), variables, question);
        if (CuiMessageBox *const box = CuiMessageBox::createYesNoBox(question))
            m_callBack->connect(box->getTransceiverClosed(), *this, &Friend::onRemoveSelectedFriends);
        return;
    }

    if (widget == m_mailButton)
    {
        // "a; b; c" as the recipients of a new mail, then the composer action
        std::string recipients;
        forSelectedNames(*m_friendTable, [&recipients](Unicode::String const &name) {
            if (!recipients.empty())
            {
                recipients.push_back(';');
                recipients.push_back(' ');
            }
            recipients += Unicode::wideToNarrow(name);
        });
        Unicode::String const nothing;
        SwgCuiPersistentMessageComposer::setDefaults(recipients, nothing, nothing, nothing);
        CuiManagersHost::get().performAction("persistentMessageComposer", Unicode::String());
        return;
    }

    if (widget == m_selectAllButton)
    {
        for (int row = 0; row < m_friendTable->GetRowCount(); ++row)
            m_friendTable->AddRowSelection(row);
        return;
    }

    if (widget == m_addButton)
    {
        addFriend();
        return;
    }

    if (widget == m_clearButton)
    {
        m_nameTextBox->SetLocalText(Unicode::String());
        OnTextboxChanged(m_nameTextBox);   // slot 20
        m_groupTextBox->SetLocalText(Unicode::String());
        m_commentTextBox->SetLocalText(Unicode::String());
        m_notifyOnlineStatusCheckBox->SetChecked(true, true);
    }
}

// name, group, comment and the notify box (+0x108) go to CommunityManager::addFriend
void Page::addFriend() const
{
    Unicode::String name;
    Unicode::String group;
    Unicode::String comment;
    m_nameTextBox->GetLocalText(name);
    m_groupTextBox->GetLocalText(group);
    m_commentTextBox->GetLocalText(comment);
    CommunityManager::addFriend(name, group, comment, m_notifyOnlineStatusCheckBox->IsChecked());
}

void Page::removeFriendFromServer(Unicode::String const &friendName) const
{
    CommunityManager::removeFriend(friendName);
}

// refills the table from CommunityManager::getFriendList, keeping the selected name selected; offline friends are counted instead
// of listed while they are hidden.  The group combo box gets "", the player's "<guild>" and every friend group (sorted, without empties); the hide box
// shows the hidden count.
void Page::buildFriendList()
{
    CommunityManager::FriendList const &friends = CommunityManager::getFriendList();
    int hidden = 0;
    m_friendListPopulated = true;   // +0xc4

    std::set<Unicode::String> groups;
    CreatureObject *const player = Game::getPlayerCreature();
    if (player != nullptr && player->getGuildId() != 0)        // +0x874
    {
        Unicode::String guildTag;
        guildTag.push_back(static_cast<Unicode::unicode_char_t>('<'));
        guildTag += GuildObject::getGuildAbbrevUnicode(player->getGuildId());
        guildTag.push_back(static_cast<Unicode::unicode_char_t>('>'));
        groups.insert(guildTag);
    }

    if (UITableModelDefault *const model = tableModel(*m_friendTable))
    {
        Unicode::String previouslySelected;
        model->GetValueAtText(m_friendTable->GetLastSelectedRow(), C_name, previouslySelected);
        previouslySelected = withoutCodes(previouslySelected);
        m_friendTable->SelectRow(-1);
        model->ClearTable();

        for (auto const &entry : friends)
        {
            CommunityManager::FriendData const &data = entry.second;   // node +0x1c
            bool const online = data.isOnline();
            if (CommunityManager::isHideOfflineFriends() && !online)
            {
                ++hidden;
                continue;
            }

            // the cells of a row, left to right (AppendCell)
            model->AppendCell(C_name, nullptr, nameCell(data.getName(), online));
            if (data.getName() == previouslySelected)
                m_friendTable->SelectRow(m_friendTable->GetRowCount() - 1);
            model->AppendCell(C_onlineStatus, nullptr, statusCell(online, data.isNotifyOnlineStatus()));
            model->AppendCell(C_group, nullptr, data.getGroup());
            groups.insert(data.getGroup());
            model->AppendCell(C_comment, nullptr, data.getComment());
        }
    }

    m_groupComboBox->SetSelectedIndex(-1, true);
    m_groupComboBox->Clear();                      // vtable +0xf0
    m_groupComboBox->AddItem(Unicode::String(), "");
    for (Unicode::String const &group : groups)
    {
        if (!group.empty())
            m_groupComboBox->AddItem(group, "");
    }

    CuiStringVariablesData variables;
    variables.digit_i = hidden;
    Unicode::String label;
    CuiStringVariablesManager::process(CuiStringIdsCommunity::friend_list_hide_offline(), variables, label);
    m_hideOfflineCheckBox->SetLocalText(label);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

// Enter (key down) in one of the three text boxes adds the friend and swallows the key
bool Page::OnMessage(UIWidget *widget, UIMessage const &event)
{
    bool const isEntry = widget == m_nameTextBox || widget == m_groupTextBox || widget == m_commentTextBox;
    if (!isEntry || event.Keystroke != UIMessage::Enter || event.Type != UIMessage::KeyDown)
        return true;
    addFriend();
    return false;
}

void Page::onFriendListChanged(CommunityManager::Messages::FriendListChanged::Status const &)
{
    buildFriendList();
}

// the first row showing `name` gets its name and status cells rewritten (SetValueAtText vtable +0x8c)
void Page::onFriendOnlineStatusChanged(CommunityManager::Messages::FriendOnlineStatusChanged::Name const &name)
{
    UITableModelDefault *const model = tableModel(*m_friendTable);
    if (model == nullptr)
        return;

    for (int row = 0; row < m_friendTable->GetRowCount(); ++row)
    {
        Unicode::String shown;
        if (!model->GetValueAtText(row, C_name, shown))
            continue;
        shown = withoutCodes(shown);
        if (shown != name)
            continue;

        bool const online = CommunityManager::isFriendOnline(name);
        model->SetValueAtText(row, C_name, nameCell(online ? name : shown, online));
        model->SetValueAtText(row, C_onlineStatus, statusCell(online, CommunityManager::isNotifyOnlineStatus(name)));
        return;
    }
}

// a table selection fills the edit controls from the selected friend; a group pick copies the group into its text box
void Page::OnGenericSelectionChanged(UIWidget *widget)
{
    if (widget == m_groupComboBox)
    {
        Unicode::String group;
        m_groupComboBox->GetSelectedIndexLocalText(group);
        m_groupTextBox->SetLocalText(group);
        return;
    }
    if (widget != m_friendTable)
        return;

    int const selected = static_cast<int>(m_friendTable->GetLastSelectedRow());
    if (selected < 0 || selected >= m_friendTable->GetRowCount())
    {
        m_removeButton->SetEnabled(false);
        return;
    }

    m_removeButton->SetEnabled(true);
    m_groupComboBox->SetSelectedIndex(-1, true);   // nothing picked
    UITableModelDefault *const model = tableModel(*m_friendTable);
    if (model == nullptr)
        return;

    Unicode::String name;
    if (!model->GetValueAtText(selected, C_name, name))
        return;
    name = withoutCodes(name);
    m_nameTextBox->SetLocalText(name);
    OnTextboxChanged(m_nameTextBox);   // slot 20

    // the stored group / comment, or empty text when there is none
    Unicode::String group;
    m_groupTextBox->SetLocalText(CommunityManager::getFriendGroup(name, group) ? group : Unicode::String());
    Unicode::String comment;
    m_commentTextBox->SetLocalText(CommunityManager::getFriendComment(name, comment) ? comment : Unicode::String());
    m_notifyOnlineStatusCheckBox->SetChecked(CommunityManager::isNotifyOnlineStatus(name), true);
}

// share this body: the hide box rebuilds the table, the confirmation box sets the option
namespace
{
    template <typename Rebuild>
    void optionToggled(UIWidget *widget, UICheckbox *hideOffline, UICheckbox *confirmRemoval, Rebuild rebuild)
    {
        if (widget == hideOffline)
        {
            CommunityManager::setHideOfflineFriends(hideOffline->IsChecked());
            rebuild();
        }
        else if (widget == confirmRemoval)
        {
            s_confirmRemoval = confirmRemoval->IsChecked();
        }
    }
}

void Page::OnCheckboxSet(UIWidget *widget)
{
    optionToggled(widget, m_hideOfflineCheckBox, m_removalConfirmationCheckBox, [this] { buildFriendList(); });
}

void Page::OnCheckboxUnset(UIWidget *widget)
{
    optionToggled(widget, m_hideOfflineCheckBox, m_removalConfirmationCheckBox, [this] { buildFriendList(); });
}

// "yes" (button type 4) or "ok" (1)
void Page::onRemoveSelectedFriends(CuiMessageBox const &box)
{
    if (box.completedAffirmative())
        removeSelectedFriends();
}

// the add button reads "modify" for a name that already is a friend (on the text box's +0x114 text)
void Page::OnTextboxChanged(UIWidget *widget)
{
    if (widget != m_nameTextBox)
        return;
    bool const known = CommunityManager::isFriend(m_nameTextBox->GetLocalText());
    m_addButton->SetLocalText((known ? CuiStringIdsCommunity::friend_list_modify() : CuiStringIdsCommunity::friend_list_add()).localize());
}
