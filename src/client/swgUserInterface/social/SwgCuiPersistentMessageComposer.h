// SwgCuiPersistentMessageComposer.h -- the mail composition window: recipient and subject text boxes, a body text, the attachment strip (waypoints dragged onto it) and
// the Send / Cancel buttons.
//
//
// Original layout (sizeof 0xa8): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 buttonOk (Send) | +0x8c buttonCancel | +0x90 UITextbox *textboxRecepient (sic) | +0x94 UITextbox
//   *textboxSubject | +0x98 UIText *textBody (editable, at most 4000 characters) | +0x9c UIText *textmaxreached | +0xa0 UIPage *volumeAttach | +0xa4 attachment list.
// Process-wide state (not members): the open composers (a vector, in activation order), the AttachObject callback (alive while a
// composer is open), and the defaults the next composer starts with: recipients (std::string), subject, body and out of band
// (Unicode::String), set by setDefaults (called from the window manager when CuiPersistentMessageManager::StartComposing is emitted).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SOCIAL_SWGCUIPERSISTENTMESSAGECOMPOSER_H
#define SWG_CLIENT_SWGUSERINTERFACE_SOCIAL_SWGCUIPERSISTENTMESSAGECOMPOSER_H

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "Unicode.h"

#include <string>
#include <vector>

class AttachmentData;
class ClientObject;
class MailAttachmentList;
class Object;
class UIPage;
class UIText;
class UITextbox;
class UIWidget;

class SwgCuiPersistentMessageComposer : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiPersistentMessageComposer(UIPage &page);

    // UIEventCallback -
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnPopupMenuSelection(UIWidget *context);

    // ---- the window ---------------------------------------------------------------------------------------------------------------------------------------------------
    void send();                                                          // validates the recipients, sends the mail to all of them and closes the window
    bool addAttachment(const AttachmentData &attachment);                 // false: refused, a Warning for an invalid one
    bool addAttachmentFromObject(Object &object);                         // the attachment of a dragged waypoint object, then addAttachment
    void createAttachmentWidget(int index);
    void removeAttachment(int index);
    void clearAttachmentWidgets();                                        // unregisters the icons of the page and empties the volume page
    void restoreAttachments(const Unicode::String &outOfBand);            // the waypoint attachments (position -3) of an out of band string

    UIWidget *getButtonOk() const { return m_buttonOk; }
    UIWidget *getButtonCancel() const { return m_buttonCancel; }
    UITextbox *getTextboxRecipient() const { return m_textboxRecipient; }
    UITextbox *getTextboxSubject() const { return m_textboxSubject; }
    UIText *getTextBody() const { return m_textBody; }
    UIText *getTextMaxReached() const { return m_textMaxReached; }
    UIPage *getVolumeAttach() const { return m_volumeAttach; }
    MailAttachmentList &getAttachments() const { return *m_attachments; }

    // ---- process-wide state -------------------------------------------------------------------------------------------------------------------------------------------
    // what the next composer starts with
    static void setDefaults(const std::string &recipients, const Unicode::String &subject, const Unicode::String &body, const Unicode::String &outOfBand);
    static const std::string &getDefaultRecipients();
    static const Unicode::String &getDefaultSubject();
    static const Unicode::String &getDefaultBody();
    static const Unicode::String &getDefaultOutOfBand();
    // the AttachObject message goes to the most recently opened composer
    static void onAttachObject(const ClientObject &object);
    static size_t getOpenComposerCount();
    static bool hasAttachCallback();

    static const char *const PopupDelete;                                 // "popup_del"

protected:
    virtual ~SwgCuiPersistentMessageComposer();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiPersistentMessageComposer();
    SwgCuiPersistentMessageComposer(const SwgCuiPersistentMessageComposer &);
    SwgCuiPersistentMessageComposer &operator=(const SwgCuiPersistentMessageComposer &);

    UIWidget *m_buttonOk;                                                 // +0x88 "buttonOk"
    UIWidget *m_buttonCancel;                                             // +0x8c "buttonCancel"
    UITextbox *m_textboxRecipient;                                        // +0x90 "textboxRecepient"
    UITextbox *m_textboxSubject;                                          // +0x94 "textboxSubject"
    UIText *m_textBody;                                                   // +0x98 "textBody"
    UIText *m_textMaxReached;                                             // +0x9c "textmaxreached"
    UIPage *m_volumeAttach;                                               // +0xa0 "volumeAttach" (UIVolumePage)
    MailAttachmentList *m_attachments;                                    // +0xa4
};

#endif
