// SwgCuiPersistentMessageBrowser.cpp -- see SwgCuiPersistentMessageBrowser.h.
#include "SwgCuiPersistentMessageBrowser.h"

#include "AttachmentData.h"
#include "CuiChatManager.h"
#include "CuiIconManager.h"
#include "CuiManager.h"
#include "CuiManagersHost.h"
#include "CuiPersistentMessageManager.h"
#include "CuiStringIdsPersistentMessage.h"
#include "CuiUtils.h"
#include "Fatal.h"
#include "MailAttachmentList.h"
#include "SocialHost.h"
#include "SocialMailText.h"
#include "StringId.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIManager.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIPopupMenu.h"
#include "UIPopupMenuStyle.h"
#include "UITable.h"
#include "UITableModelDefault.h"
#include "UIText.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"
#include "WaypointData.h"

#include <cstdlib>

namespace
{
    typedef CuiPersistentMessageManager CPMM;

    const UILowerString &popupChildIndex()
    {
        static const UILowerString name("PopupChildIndex");
        return name;
    }

    // UIWidget::FindPopupStyle: the popup style of the widget or of its nearest parent widget that names one
    UIPopupMenuStyle *findPopupStyle(UIWidget &widget)
    {
        UIBaseObject *style = nullptr;
        for (const UIWidget *w = &widget; w && !style; w = w->GetParentWidget())
            style = w->GetPopupStyle();
        return static_cast<UIPopupMenuStyle *>(style);
    }

    // ChatAvatarId(game, galaxy, name) of the mail's sender
    ChatAvatarId avatarOf(const PersistentMailData &data)
    {
        ChatAvatarId id;
        id.game = data.game;
        id.galaxy = data.galaxy;
        id.name = data.senderName;
        return id;
    }
}

const char *const SwgCuiPersistentMessageBrowser::PopupSave = "popup_save";
const char *const SwgCuiPersistentMessageBrowser::PopupSaveAll = "popup_saveAll";

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiPersistentMessageBrowser::SwgCuiPersistentMessageBrowser(UIPage &page)
: CuiMediator("SwgCuiPersistentMessageBrowser", page),
  UIEventCallback(),
  m_table(nullptr),
  m_buttonOk(nullptr),
  m_buttonNew(nullptr),
  m_buttonDelete(nullptr),
  m_buttonReply(nullptr),
  m_buttonForward(nullptr),
  m_textBody(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_tableModel(nullptr),
  m_volumeAttach(nullptr),
  m_attachments(new MailAttachmentList),
  m_savedRow(0),
  m_savedScroll(0)
{
    getCodeDataObject(TUITable, m_table, "table", false);
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIButton, m_buttonNew, "buttonNew", false);
    getCodeDataObject(TUIButton, m_buttonDelete, "buttonDelete", false);
    getCodeDataObject(TUIButton, m_buttonReply, "buttonReply", false);
    getCodeDataObject(TUIButton, m_buttonForward, "buttonForward", false);
    getCodeDataObject(TUIText, m_textBody, "textBody", false);
    getCodeDataObject(TUIVolumePage, m_volumeAttach, "volumeAttach", false);

    m_textBody->SetPreLocalized(true);
    m_tableModel = dynamic_cast<UITableModelDefault *>(m_table->GetTableModel());   // *(table + 0x120)
    m_tableModel->Attach(nullptr);                                                  // vtable +0x10

    setState(MS_closeable);                                                         // states |= 4
    setState(MS_closeDeactivates);                                                  // states |= 0x4000

    registerMediatorObject(*m_table, true);
    registerMediatorObject(*m_buttonNew, true);
    registerMediatorObject(*m_buttonDelete, true);
    registerMediatorObject(*m_buttonOk, true);
    registerMediatorObject(*m_buttonReply, true);
    registerMediatorObject(*m_buttonForward, true);
    registerMediatorObject(*m_volumeAttach, true);
}

SwgCuiPersistentMessageBrowser::~SwgCuiPersistentMessageBrowser()
{
    delete m_callback;                                                              // virtual deleting destructor
    m_callback = nullptr;
    delete m_attachments;                                                           // free
    m_attachments = nullptr;
    m_table = nullptr;
    m_buttonOk = nullptr;
    m_buttonNew = nullptr;
    m_buttonDelete = nullptr;
    m_buttonReply = nullptr;
    m_buttonForward = nullptr;
    m_textBody = nullptr;
    if (m_tableModel)
        m_tableModel->Detach(nullptr);                                              // vtable +0x14
    m_tableModel = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiPersistentMessageBrowser::performActivate()
{
    CuiManager::requestPointer(true);
    refreshList();
    m_callback->connect(*this, &SwgCuiPersistentMessageBrowser::onHeaderReceived, static_cast<CPMM::Messages::HeaderReceived *>(nullptr));
    m_callback->connect(*this, &SwgCuiPersistentMessageBrowser::onBodyReceived, static_cast<CPMM::Messages::BodyReceived *>(nullptr));
    m_callback->connect(*this, &SwgCuiPersistentMessageBrowser::onEmailListChanged, static_cast<CPMM::Messages::EmailListChanged *>(nullptr));
    m_volumeAttach->SetVisible(false);                                              // vtable +0xb4
    m_table->SelectRow(m_savedRow);
    m_table->ScrollToPoint(UIPoint(0, m_savedScroll));
    m_table->ScrollToRow(m_savedRow);
    m_savedRow = 0;
    OnGenericSelectionChanged(m_table);                                             // callback vtable +0x6c
}

void SwgCuiPersistentMessageBrowser::performDeactivate()
{
    CuiManager::requestPointer(false);
    m_callback->disconnect(*this, &SwgCuiPersistentMessageBrowser::onHeaderReceived, static_cast<CPMM::Messages::HeaderReceived *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiPersistentMessageBrowser::onBodyReceived, static_cast<CPMM::Messages::BodyReceived *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiPersistentMessageBrowser::onEmailListChanged, static_cast<CPMM::Messages::EmailListChanged *>(nullptr));
    CuiIconManager::unregisterIconsForPage(*m_volumeAttach);
    SocialHost::get().releaseAttachmentWidgets(*m_volumeAttach);                    // the host frees the waypoint objects its icons showed
    m_attachments->clear();
    m_volumeAttach->Clear();                                                        // vtable +0xf0
    m_savedRow = static_cast<int>(m_table->GetLastSelectedRow());
    m_savedScroll = static_cast<int>(m_table->GetScrollLocation().y);               // table + 0x40
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiPersistentMessageBrowser::onHeaderReceived(const Data &data) { addRow(data); }

void SwgCuiPersistentMessageBrowser::onBodyReceived(const Data &data)
{
    updateRow(data);
    const Data *const current = getCurrentMessage();
    if (current && current->mailId == data.mailId)
    {
        updateBody();
        updateAttachments();
    }
}

void SwgCuiPersistentMessageBrowser::onEmailListChanged(const bool &) { refreshList(); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiPersistentMessageBrowser::refreshList()
{
    m_tableModel->Attach(nullptr);
    m_table->SetTableModel(nullptr);                                                // detach while the cells change
    m_tableModel->ClearData();

    CPMM::DataVector dv;
    CPMM::getDataVector(dv);
    for (CPMM::DataVector::const_iterator i = dv.begin(); i != dv.end(); ++i)
        addRow(*i);

    m_table->SetTableModel(m_tableModel);
    m_tableModel->Detach(nullptr);
    updateBody();
    updateAttachments();
}

void SwgCuiPersistentMessageBrowser::addRow(const Data &data)
{
    const std::string idText = SocialMailText::rowName(data.mailId);                // _itoa
    const ChatAvatarId avatar = avatarOf(data);

    Unicode::String status;
    status.push_back(static_cast<Unicode::unicode_char_t>(static_cast<char>(data.status)));
    m_tableModel->AppendCell(0, idText.c_str(), status);                            // column 0, the status character

    Unicode::String sender;
    CuiChatManager::getShortName(avatar, sender);
    m_tableModel->AppendCell(1, idText.c_str(), sender);                            // column 1, the sender

    m_tableModel->AppendCell(2, nullptr, data.subject);                             // column 2, the subject

    Unicode::String date;
    CuiUtils::FormatDate(date, static_cast<time_t>(data.timestamp));
    UIData *const dateCell = m_tableModel->AppendCell(3, nullptr, date);            // column 3, the date
    if (dateCell)
        dateCell->SetPropertyNarrow(UITableModelDefault::DataProperties::SortValue, SocialMailText::dateSortValue(data.timestamp));   // "%020d"
}

int SwgCuiPersistentMessageBrowser::findRow(const Data &data) const
{
    UIDataSource *const column = m_tableModel->GetColumnDataSource(0);
    if (!column)
        return -1;
    const std::string idText = SocialMailText::rowName(data.mailId);
    int row = 0;
    const UIDataSource::UIDataList &list = column->GetDataList();
    for (UIDataSource::UIDataList::const_iterator i = list.begin(); i != list.end(); ++i, ++row)
    {
        if ((*i)->GetName() == idText)
            return row;
    }
    return -1;
}

void SwgCuiPersistentMessageBrowser::updateRow(const Data &data)
{
    const int row = findRow(data);
    if (row >= 0)
    {
        const int visualRow = m_tableModel->GetVisualDataRowIndex(row);
        Unicode::String status;
        status.push_back(static_cast<Unicode::unicode_char_t>(static_cast<char>(data.status)));
        m_tableModel->SetValueAtText(visualRow, 0, status);                         // vtable +0x8c
    }
    else
        addRow(data);
}

const SwgCuiPersistentMessageBrowser::Data *SwgCuiPersistentMessageBrowser::getRowMessage(int visualRow) const
{
    const UIData *const cell = m_tableModel->GetCellDataVisual(visualRow, 0, UITableTypes::CT_none);
    if (!cell)
        return nullptr;
    return CPMM::getData(static_cast<uint32_t>(std::atoi(cell->GetName().c_str())));
}

const SwgCuiPersistentMessageBrowser::Data *SwgCuiPersistentMessageBrowser::getCurrentMessage() const
{
    return getRowMessage(static_cast<int>(m_table->GetLastSelectedRow()));
}

void SwgCuiPersistentMessageBrowser::getSelectedMessages(std::vector<const Data *> &out) const
{
    out.clear();
    const UITable::LongVector &rows = m_table->GetSelectedRows();                   // *(table + 0x14c)
    for (UITable::LongVector::const_iterator i = rows.begin(); i != rows.end(); ++i)
        out.push_back(getRowMessage(static_cast<int>(*i)));
}

void SwgCuiPersistentMessageBrowser::updateBody()
{
    const Data *const current = getCurrentMessage();
    if (!current)
    {
        m_textBody->SetLocalText(UIString());                                       // UIText::Clear (pre-localized: SetLocalText)
        return;
    }
    if (current->headerOnly)
    {
        m_textBody->SetLocalText(CuiStringIdsPersistentMessage::loading_msg().localize());
        CPMM::requestMessageBody(current->mailId);
    }
    else
        m_textBody->SetLocalText(current->body);
}

void SwgCuiPersistentMessageBrowser::updateAttachments()
{
    const Data *const current = getCurrentMessage();
    CuiIconManager::unregisterIconsForPage(*m_volumeAttach);                        // the icons of the page
    SocialHost::get().releaseAttachmentWidgets(*m_volumeAttach);
    m_attachments->clear();
    m_volumeAttach->Clear();                                                        // vtable +0xf0
    if (current && !current->headerOnly)
    {
        const CPMM::Attachments *const attachments = CPMM::getAttachments(current->mailId);
        if (attachments)
            m_attachments->assign(*attachments);
    }
    if (m_attachments->empty())
    {
        m_volumeAttach->SetVisible(false);
        return;
    }
    m_volumeAttach->SetVisible(true);
    for (int i = 0; i < m_attachments->size(); ++i)
    {
        UIWidget *widget = SocialHost::get().createAttachmentWidget(*m_attachments->get(i), true);
        if (!widget)
            widget = new UIPage;                                                    // a 0x128 byte object
        widget->SetContextToParent(true);
        // the original passes (list size - 1) for EVERY widget (the call has `dec eax` before the push): the "Name" property of all attachment widgets
        // is the index of the LAST attachment.  Kept as it is.
        widget->SetPropertyInteger(UIBaseObject::PropertyName::Name, m_attachments->size() - 1);
        m_volumeAttach->AddChild(widget);                                           // vtable +0x40
    }
}

void SwgCuiPersistentMessageBrowser::deleteSelected()
{
    const int row = static_cast<int>(m_table->GetLastSelectedRow());
    const int scroll = static_cast<int>(m_table->GetScrollLocation().y);
    std::vector<const Data *> selected;
    getSelectedMessages(selected);
    if (selected.empty())
        return;
    for (std::vector<const Data *>::const_iterator i = selected.begin(); i != selected.end(); ++i)
    {
        if (*i)
            CPMM::deleteMessage((*i)->mailId);
    }
    refreshList();
    m_table->SelectRow(row);
    m_table->ScrollToPoint(UIPoint(0, scroll));
    m_table->ScrollToRow(row);
}

void SwgCuiPersistentMessageBrowser::reply(const StringId &prefix, const ChatAvatarId &replyTo)
{
    if (SocialMailText::isSystemSender(replyTo.name))
    {
        CuiManagersHost::get().createInfoBox(CuiStringIdsPersistentMessage::err_reply_system().localize());   // CuiMessageBox::createInfoBox
        return;
    }
    const Data *const current = getCurrentMessage();
    if (!current)
        return;

    const Unicode::String localizedPrefix = prefix.localize();
    const Unicode::String subject = SocialMailText::replySubject(localizedPrefix, current->subject, StringId::decodeString(current->subject));      // raw test

    Unicode::String shortName;
    if (!replyTo.name.empty())
        CuiChatManager::getShortName(replyTo, shortName);
    const std::string recipients = Unicode::wideToNarrow(shortName);

    const Unicode::String body = SocialMailText::quoteReplyBody(current->body);

    Unicode::String oob;
    m_attachments->appendToOutOfBand(oob);
    CPMM::startComposingNewMessage(recipients, subject, body, oob);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
UIPopupMenu *SwgCuiPersistentMessageBrowser::createContextMenu(int attachmentIndex)
{
    if (attachmentIndex >= 0 && !m_attachments->get(attachmentIndex))
    {
        Warning("SwgCuiPersistentMessageBrowser createContextMenu bad");
        return nullptr;
    }
    UIPage &page = getPage();
    UIPopupMenu *const menu = new UIPopupMenu(&page);                               // a 0x178 byte object
    menu->SetStyle(findPopupStyle(page));
    menu->AddItem(PopupSave, CuiStringIdsPersistentMessage::popup_save().localize());
    menu->AddItem(PopupSaveAll, CuiStringIdsPersistentMessage::popup_save_all().localize());
    menu->SetVisible(true);                                                         // vtable +0xb4
    menu->AddCallback(this);
    menu->SetPropertyInteger(popupChildIndex(), attachmentIndex);
    return menu;
}

void SwgCuiPersistentMessageBrowser::saveAttachment(int index)
{
    if (index < 0)
    {
        for (int i = 0; i < m_attachments->size(); ++i)
            saveAttachment(i);
        return;
    }
    if (index < m_attachments->size())
    {
        const AttachmentData *const attachment = m_attachments->get(index);
        // only a waypoint attachment (type 1) is saved, and only when the datapad has no waypoint that matches it
        if (attachment && attachment->getType() == AttachmentData::T_waypoint && attachment->getWaypointData())
        {
            if (CPMM::checkDatapadSaveOk(*attachment->getWaypointData()))
                SocialHost::get().createWaypointInDatapad(*attachment->getWaypointData());
        }
    }
}

void SwgCuiPersistentMessageBrowser::openAttachment(int index)
{
    if (!m_attachments->get(index))
        Warning("SwgCuiPersistentMessageBrowser createContextMenu bad");     // the original's message is the same string
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiPersistentMessageBrowser::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonNew)
    {
        CPMM::startComposingNewMessage(std::string(), Unicode::String(), Unicode::String(), Unicode::String());
        return;
    }
    if (context == m_buttonOk)
    {
        if (UIButton *const close = dynamic_cast<UIButton *>(getButtonClose()))
            close->Press();                                                         // *(this + 0x30) -> UIButton::Press
        return;
    }
    if (context == m_buttonDelete)
    {
        deleteSelected();
        return;
    }
    if (context == m_buttonReply)
    {
        const Data *const current = getCurrentMessage();
        if (!current)
            return;
        reply(CuiStringIdsPersistentMessage::reply_prefix(), avatarOf(*current));
        return;
    }
    if (context == m_buttonForward)
        reply(CuiStringIdsPersistentMessage::fwd_prefix(), CuiChatManager::emptyAvatarId());
}

void SwgCuiPersistentMessageBrowser::OnGenericSelectionChanged(UIWidget *context)
{
    if (context != m_table)
        return;
    updateBody();
    updateAttachments();
    const bool haveMessage = getCurrentMessage() != nullptr;
    m_buttonReply->SetEnabled(haveMessage);
    m_buttonForward->SetEnabled(haveMessage);
    m_buttonDelete->SetEnabled(haveMessage);
}

bool SwgCuiPersistentMessageBrowser::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context->GetParent() == m_volumeAttach)
    {
        // one of the attachment icons: its index is the position among the children of the volume page
        const UIBaseObject::UIObjectList &children = m_volumeAttach->GetChildrenRef();
        int index = 0;
        UIBaseObject::UIObjectList::const_iterator it = children.begin();
        for (; it != children.end() && *it != context; ++it)
            ++index;
        if (it == children.end())
        {
            Warning("SwgCuiPersistentMessageBrowser::OnMessage bad attachment");
            return false;
        }
        if (msg.Type == UIMessage::LeftMouseDoubleClick)                            // 0xb
        {
            openAttachment(index);
            return false;
        }
        if (msg.Type == UIMessage::ContextRequest)                                  // 0x16
        {
            // the index is read from the widget under the mouse (context->GetWidgetFromPoint(MouseCoords, true), vtable +0xa0), not from the context itself;
            // no widget there: -1 (a "save all" menu)
            int propertyIndex = -1;
            if (UIWidget *const hit = context->GetWidgetFromPoint(msg.MouseCoords, true))
                hit->GetPropertyInteger(UIBaseObject::PropertyName::Name, propertyIndex);
            UIPopupMenu *const menu = createContextMenu(propertyIndex);
            if (menu)
            {
                const UIPoint world = context->GetWorldLocation();
                menu->SetLocation(UIPoint(world.x + msg.MouseCoords.x, world.y + msg.MouseCoords.y), false);
                UIMenuContext::PushContextWidget(menu, 0, true);
            }
            return false;
        }
        return true;
    }
    if (context == m_table && msg.Type == UIMessage::KeyDown && msg.Keystroke == UIMessage::Delete)
    {
        deleteSelected();
        return false;
    }
    return true;
}

void SwgCuiPersistentMessageBrowser::OnPopupMenuSelection(UIWidget *context)
{
    UIPopupMenu *const menu = dynamic_cast<UIPopupMenu *>(context);
    if (!menu)
        return;
    const std::string &name = menu->GetSelectedName();                              // +0x13c
    if (name == PopupSaveAll)
    {
        saveAttachment(-1);
        return;
    }
    int index = 0;
    if (menu->GetPropertyInteger(popupChildIndex(), index) && name == PopupSave)
        saveAttachment(index);
}
