// SwgCuiPersistentMessageComposer.cpp -- see SwgCuiPersistentMessageComposer.h.
#include "SwgCuiPersistentMessageComposer.h"

#include "AttachmentData.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "CuiDragInfo.h"
#include "CuiIconManager.h"
#include "CuiManager.h"
#include "CuiManagersHost.h"
#include "CuiPersistentMessageManager.h"
#include "CuiStringIdsPersistentMessage.h"
#include "Fatal.h"
#include "MailAttachmentList.h"
#include "OutOfBand.h"
#include "OutOfBandPackager.h"
#include "SocialHost.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIManager.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIPopupMenu.h"
#include "UIPopupMenuStyle.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"

#include <algorithm>

namespace
{
    typedef CuiPersistentMessageManager CPMM;
    typedef SwgCuiPersistentMessageComposer Composer;

    // the process-wide state of the original
    std::vector<Composer *> s_composers;
    MessageDispatch::Callback *s_attachCallback = nullptr;
    std::string s_defaultRecipients;
    Unicode::String s_defaultSubject;
    Unicode::String s_defaultBody;
    Unicode::String s_defaultOutOfBand;

    const UILowerString &popupChildIndex()
    {
        static const UILowerString name("PopupChildIndex");
        return name;
    }

    // the receiver of the AttachObject message (the anonymous MyCallback class of the original: vtable, receiver vtable)
    struct AttachReceiver
    {
        void onAttachObject(const ClientObject &object) { Composer::onAttachObject(object); }       // through the receiver's slot 0x40/4
    };
    AttachReceiver s_attachReceiver;

    UIPopupMenuStyle *findPopupStyle(UIWidget &widget)
    {
        UIBaseObject *style = nullptr;
        for (const UIWidget *w = &widget; w && !style; w = w->GetParentWidget())
            style = w->GetPopupStyle();
        return static_cast<UIPopupMenuStyle *>(style);
    }
}

const char *const SwgCuiPersistentMessageComposer::PopupDelete = "popup_del";

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiPersistentMessageComposer::SwgCuiPersistentMessageComposer(UIPage &page)
: CuiMediator("SwgCuiPersistentMessageComposer", page),
  UIEventCallback(),
  m_buttonOk(nullptr),
  m_buttonCancel(nullptr),
  m_textboxRecipient(nullptr),
  m_textboxSubject(nullptr),
  m_textBody(nullptr),
  m_textMaxReached(nullptr),
  m_volumeAttach(nullptr),
  m_attachments(new MailAttachmentList)
{
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    getCodeDataObject(TUITextbox, m_textboxRecipient, "textboxRecepient", false);
    getCodeDataObject(TUITextbox, m_textboxSubject, "textboxSubject", false);
    getCodeDataObject(TUIText, m_textBody, "textBody", false);
    getCodeDataObject(TUIVolumePage, m_volumeAttach, "volumeAttach", false);
    getCodeDataObject(TUIText, m_textMaxReached, "textmaxreached", false);

    m_textBody->SetPreLocalized(true);
    m_textBody->SetEditable(true);
    m_textBody->SetEnabled(true);
    m_textBody->SetPreLocalized(true);
    m_textBody->SetMaxLength(4000);
    m_textBody->SetLocalText(UIString());                                           // UIText::Clear
    m_volumeAttach->Clear();                                                        // vtable +0xf0

    if (!s_defaultRecipients.empty())
        m_textboxRecipient->SetText(Unicode::narrowToWide(s_defaultRecipients));    // UITextbox::SetText
    if (!s_defaultSubject.empty())
        m_textboxSubject->SetText(s_defaultSubject);
    if (!s_defaultBody.empty())
        m_textBody->SetLocalText(s_defaultBody);
    if (!s_defaultOutOfBand.empty())
        restoreAttachments(s_defaultOutOfBand);

    m_textMaxReached->SetVisible(m_textBody->IsAtMaxLength());

    setState(MS_closeable);                                                         // states |= 4
    registerMediatorObject(*m_textBody, true);
    registerMediatorObject(*m_volumeAttach, true);
    registerMediatorObject(*m_buttonOk, true);
    registerMediatorObject(*m_buttonCancel, true);
    registerMediatorObject(getPage(), true);                                        // *(this + 0x10): the page itself (Control+Enter sends)
}

SwgCuiPersistentMessageComposer::~SwgCuiPersistentMessageComposer()
{
    m_buttonOk = nullptr;
    m_buttonCancel = nullptr;
    m_textboxRecipient = nullptr;
    m_textboxSubject = nullptr;
    m_textBody = nullptr;
    delete m_attachments;                                                           // free
    m_attachments = nullptr;
    clearAttachmentWidgets();                                                       // after the list is gone, as in the original; the page is left alone here
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiPersistentMessageComposer::performActivate()
{
    CuiManager::requestPointer(true);
    UIWidget *focus = m_textboxRecipient;                                           // the first empty field takes the focus
    if (!m_textboxRecipient->GetLocalText().empty())
    {
        focus = m_textboxSubject;
        if (!m_textboxSubject->GetLocalText().empty())
            focus = m_textBody;
    }
    focus->SetFocus();
    m_textBody->MoveCaretToStart();
    m_volumeAttach->SetVisible(true);                                               // vtable +0xb4

    if (!s_attachCallback)
    {
        s_attachCallback = new MessageDispatch::Callback;
        s_attachCallback->connect(s_attachReceiver, &AttachReceiver::onAttachObject, static_cast<CPMM::Messages::AttachObject *>(nullptr));
    }
    s_composers.push_back(this);
    CPMM::setCompositionWindowCount(static_cast<int>(s_composers.size()));
}

void SwgCuiPersistentMessageComposer::performDeactivate()
{
    CuiManager::requestPointer(false);
    s_composers.erase(std::remove(s_composers.begin(), s_composers.end(), this), s_composers.end());
    if (s_composers.empty())
    {
        delete s_attachCallback;                                                    // virtual deleting destructor
        s_attachCallback = nullptr;
    }
    CPMM::setCompositionWindowCount(static_cast<int>(s_composers.size()));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiPersistentMessageComposer::onAttachObject(const ClientObject &object)
{
    if (!s_composers.empty())
        s_composers.back()->addAttachmentFromObject(const_cast<ClientObject &>(object));
}

size_t SwgCuiPersistentMessageComposer::getOpenComposerCount() { return s_composers.size(); }
bool SwgCuiPersistentMessageComposer::hasAttachCallback() { return s_attachCallback != nullptr; }

void SwgCuiPersistentMessageComposer::setDefaults(const std::string &recipients, const Unicode::String &subject, const Unicode::String &body, const Unicode::String &outOfBand)
{
    s_defaultRecipients = recipients;
    s_defaultSubject = subject;
    s_defaultBody = body;
    s_defaultOutOfBand = outOfBand;
}

const std::string &SwgCuiPersistentMessageComposer::getDefaultRecipients() { return s_defaultRecipients; }
const Unicode::String &SwgCuiPersistentMessageComposer::getDefaultSubject() { return s_defaultSubject; }
const Unicode::String &SwgCuiPersistentMessageComposer::getDefaultBody() { return s_defaultBody; }
const Unicode::String &SwgCuiPersistentMessageComposer::getDefaultOutOfBand() { return s_defaultOutOfBand; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiPersistentMessageComposer::send()
{
    const UIString recipientsText = m_textboxRecipient->GetLocalText();            // +0x114 of the text box
    if (recipientsText.empty())
    {
        CuiManagersHost::get().createInfoBox(CuiStringIdsPersistentMessage::err_no_recipients().localize());
        return;
    }
    const std::string recipients = Unicode::wideToNarrow(recipientsText);
    if (CPMM::validateRecepientsString(recipients))
    {
        Unicode::String oob;
        m_attachments->appendToOutOfBand(oob);
        CPMM::sendMessageToMultiple(recipients, m_textboxSubject->GetLocalText(), m_textBody->GetLocalText(), oob);
        if (UIButton *const cancel = dynamic_cast<UIButton *>(m_buttonCancel))
            cancel->Press();                                                        // closes the window
    }
    else
        CuiManagersHost::get().createInfoBox(CuiStringIdsPersistentMessage::err_bad_recipients().localize());
}

bool SwgCuiPersistentMessageComposer::addAttachment(const AttachmentData &attachment)
{
    if (!attachment.isValid())
    {
        Warning("SwgCuiPersistentMessageComposer error adding object attachment");
        return false;
    }
    if (attachment.getType() != AttachmentData::T_waypoint)
        return false;
    m_attachments->add(attachment);
    createAttachmentWidget(m_attachments->size() - 1);
    return true;
}

bool SwgCuiPersistentMessageComposer::addAttachmentFromObject(Object &object)
{
    AttachmentData attachment;                                                      // the original constructs AttachmentData(Object *)
    if (!SocialHost::get().makeAttachmentFromObject(object, attachment))
        return false;
    return addAttachment(attachment);
}

void SwgCuiPersistentMessageComposer::createAttachmentWidget(int index)
{
    AttachmentData *const attachment = m_attachments->get(index);
    if (!attachment)
        return;
    UIWidget *widget = SocialHost::get().createAttachmentWidget(*attachment, true);
    if (!widget)
        return;
    // `dec eax; push eax`: the Name property is the index of the last attachment (the list size - 1), not `index`
    widget->SetPropertyInteger(UIBaseObject::PropertyName::Name, m_attachments->size() - 1);
    widget->SetDropToParent(true);
    m_volumeAttach->AddChild(widget);                                               // vtable +0x40
}

void SwgCuiPersistentMessageComposer::clearAttachmentWidgets()
{
    CuiIconManager::unregisterIconsForPage(*m_volumeAttach);                        // the icons of the page
    SocialHost::get().releaseAttachmentWidgets(*m_volumeAttach);                    // the host frees the waypoint objects its icons showed
    m_volumeAttach->Clear();                                                        // vtable +0xf0
}

void SwgCuiPersistentMessageComposer::removeAttachment(int index)
{
    if (index < 0 || index >= m_attachments->size())
        return;
    clearAttachmentWidgets();
    m_attachments->erase(index);
    clearAttachmentWidgets();
    for (int i = 0; i < m_attachments->size(); ++i)
        createAttachmentWidget(i);
}

void SwgCuiPersistentMessageComposer::restoreAttachments(const Unicode::String &outOfBand)
{
    OutOfBandPackager::OutOfBandBaseVector oobs = OutOfBandPackager::unpack(outOfBand, OutOfBandPackager::OT_waypointData, -1);
    for (OutOfBandPackager::OutOfBandBaseVector::iterator i = oobs.begin(); i != oobs.end(); ++i)
    {
        OutOfBandBase *const oob = *i;
        if (oob->getPosition() == -3 && oob->getTypeId() == OutOfBandPackager::OT_waypointData)
        {
            AttachmentData attachment;
            attachment.set(*oob);
            addAttachment(attachment);
        }
        // deviation: the original never deletes the unpacked entries (frees only the vector storage, a leak); deleting them is safe: AttachmentData::set takes the payload, which OutOfBand<T>'s destructor leaves alone
        delete oob;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiPersistentMessageComposer::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
        send();
    else if (context == m_buttonCancel)
    {
        if (UIButton *const close = dynamic_cast<UIButton *>(getButtonClose()))
            close->Press();                                                         // *(this - 0x54) = the mediator's close button, UIButton::Press
    }
}

bool SwgCuiPersistentMessageComposer::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context == &getPage())
    {
        if (msg.Type == UIMessage::KeyDown && msg.Keystroke == UIMessage::Enter && (msg.Modifiers.LeftControl || msg.Modifiers.RightControl))
        {
            send();                                                                 // Control+Enter
            return false;
        }
        return true;
    }
    if (context == m_textBody)
    {
        if (msg.Type == UIMessage::Character)
            m_textMaxReached->SetVisible(m_textBody->IsAtMaxLength());
        return true;
    }
    if (context != m_volumeAttach)
    {
        if (context->GetParent() == m_volumeAttach && msg.Type == UIMessage::ContextRequest)     // 0x16: the context menu of one attachment
        {
            int index = 0;
            context->GetPropertyInteger(UIBaseObject::PropertyName::Name, index);
            UIPage &page = getPage();
            UIPopupMenu *const menu = new UIPopupMenu(&page);
            menu->AddCallback(this);
            menu->SetStyle(findPopupStyle(*context));                               // on the attachment widget, not the page
            menu->AddItem(PopupDelete, CuiStringIdsPersistentMessage::popup_delete().localize());
            menu->SetVisible(true);
            menu->SetPropertyInteger(popupChildIndex(), index);
            const UIPoint world = context->GetWorldLocation();
            menu->SetLocation(UIPoint(world.x + msg.MouseCoords.x, world.y + msg.MouseCoords.y), false);
            UIMenuContext::PushContextWidget(menu, 0, true);
            return false;
        }
        return true;
    }

    // the attachment strip itself: it accepts waypoint objects and attachments dragged from elsewhere
    if (msg.Type == UIMessage::DragOver)                                            // 0x1c
    {
        m_volumeAttach->SetDropFlagOk(false);
        if (msg.DragSource && msg.DragSource->GetParent() == m_volumeAttach)
            return false;                                                           // dragged out of the strip itself
        if (!msg.DragObject)
            return false;
        const CuiDragInfo info(*msg.DragObject);
        if (info.type == CuiDragInfoTypes::CDIT_object)
        {
            if (dynamic_cast<ClientWaypointObject *>(info.getClientObject()))
                m_volumeAttach->SetDropFlagOk(true);
        }
        else if (info.type == CuiDragInfoTypes::CDIT_attachmentData)
            m_volumeAttach->SetDropFlagOk(true);
        return false;
    }
    if (msg.Type != UIMessage::DragEnd)                                             // 0x1a
        return true;
    if (msg.DragSource && msg.DragSource->GetParent() == m_volumeAttach)
        return true;
    if (!msg.DragObject)
        return false;
    const CuiDragInfo info(*msg.DragObject);
    if (info.type == CuiDragInfoTypes::CDIT_object)
    {
        if (ClientObject *const object = info.getClientObject())
            addAttachmentFromObject(*object);
    }
    else if (info.type == CuiDragInfoTypes::CDIT_attachmentData)
    {
        if (const AttachmentData *const attachment = info.getAttachmentData())
            addAttachment(*attachment);
    }
    return false;
}

void SwgCuiPersistentMessageComposer::OnPopupMenuSelection(UIWidget *context)
{
    UIPopupMenu *const menu = dynamic_cast<UIPopupMenu *>(context);
    if (!menu)
        return;
    int index = 0;
    if (menu->GetPropertyInteger(popupChildIndex(), index) && menu->GetSelectedName() == PopupDelete)
        removeAttachment(index);
}
