// CuiMessageBox.h -- modal / non-modal dialog boxes built from the "/MsgBox" page of the UI tree.
//
// The class keeps a process-wide box list: install / remove, update, the modal count, ensureFocus, setModal and setCallbackFunc.
// A box is built by the constructor (it duplicates the "/MsgBox" page and resolves its widgets) and the factories createMessageBox,
// createInfoBox, createWaitingBox, the one button box, the box without buttons, createDialogBox and createYesNoBox.  The rest is the
// button info, setText, addButton, setButtons, layout, setProgressbar, OnButtonPressed, closeMessageBox, the message connection, the
// closed transceiver and setRunner, with the BoxMessage / CompletedMessage classes.
// The progress bar pointer at +0x1c is never set by the original either.
//
// Original layout:  +4 bool killme  +5 bool modal  +8 UIPage *mainPage  +c UIPage *innerPage  +10 UIText *text  +14 UIScrollbar *scrollbar  +18 UIButton *sampleButton
//   +1c UIProgressbar *progressbar  +20 vector<UIButton *> *buttons  +24 const char *transitionTarget  +28 Emitter *  +2c GenericButtonType completedButtonType
//   +30 Transceiver<Closed> *  +34 UIButton *closeButton  +38 CallbackFunc  +3c UIRunner *  +40 UIComposite *  +44 UIComposite *buttons  +48 UIRect *compositeMargins
#ifndef SWG_CLIENT_USERINTERFACE_CUIMESSAGEBOX_H
#define SWG_CLIENT_USERINTERFACE_CUIMESSAGEBOX_H

#include "Message.h"
#include "UIEventCallback.h"
#include "UIString.h"
#include "UITypes.h"

#include <string>
#include <vector>

class UIButton;
class UIComposite;
class UIPage;
class UIScrollbar;
class UIText;
class UIWidget;
namespace MessageDispatch
{
    class Emitter;
    class Receiver;
    template <typename MessageType, typename IdentifierType> class Transceiver;
}

class CuiMessageBox : public UIEventCallback
{
public:
    typedef void (*CallbackFunc)(const CuiMessageBox &);

    enum GenericButtonType { GBT_None, GBT_Ok, GBT_Cancel, GBT_No, GBT_Yes, GBT_Abort, GBT_Close, GBT_Max };

    struct Messages
    {
        static const char *const CLOSED;               // "CuiMessageBox::Messages::cLOSED"
        static const char *const COMPLETED;
        static const char *const PROGRESS_FINISHED;
        struct Closed
        {
            typedef CuiMessageBox Payload;
        };
    };
    // the instantiation of the shared Transceiver template the box keeps at +0x30: its constructor is (the TransceiverBase, empty receiver lists, vtable)
    // its destructor (every receiver is told, the instance leaves the TransceiverBase registry, the lists are freed); both are the template's own code here
    typedef MessageDispatch::Transceiver<const CuiMessageBox &, Messages::Closed> ClosedTransceiver;

    // a message that carries the box; COMPLETED with the button that ended the box
    struct BoxMessage : public MessageDispatch::MessageBase
    {
        BoxMessage(CuiMessageBox *box, const char *type);
        virtual ~BoxMessage();
        const CuiMessageBox *getMessageBox() const { return m_box; }
    private:
        CuiMessageBox *m_box;                          // +8
    };
    struct CompletedMessage : public BoxMessage
    {
        CompletedMessage(CuiMessageBox *box, GenericButtonType type) : BoxMessage(box, Messages::COMPLETED), m_buttonType(type) {}
        GenericButtonType getButtonType() const { return m_buttonType; }
    private:
        GenericButtonType m_buttonType;                // +0xc
    };

    // 0x20 bytes: the label (localized StringId ("ui", ok / cancel / no / yes / abort)), the widget name (OkButton, CancelButton, ...), the flags and the type
    struct ButtonInfo
    {
        ButtonInfo(GenericButtonType type, bool isDefault, bool isCancel);
        ButtonInfo();
        UIString labelText;                            // +0
        std::string name;                              // +0xc
        bool isDefault;                                // +0x18
        bool isCancel;                                 // +0x19
        GenericButtonType type;                        // +0x1c
    };

    static void install();
    static void remove();
    static void update();
    static int getModalMessageBoxCount();
    static void ensureFocus();

    // Test / integration support: the registry accepts a box created elsewhere through this entry (the end: push_back + the modal flag).
    static CuiMessageBox *registerBox(CuiMessageBox *box);

    // the factories (they return null when the "/MsgBox" page does not exist: a build without the UI tree has no boxes)
    static CuiMessageBox *createMessageBox(CallbackFunc callbackFunc = nullptr, bool modal = true, bool runner = false, bool doLayout = true);
    static CuiMessageBox *createMessageBox(const UIString &text, CallbackFunc callbackFunc = nullptr, bool modal = true, bool runner = false);
    static CuiMessageBox *createMessageBox(const UIString &text, GenericButtonType type, CallbackFunc callbackFunc = nullptr, bool modal = true, bool runner = false);
    static CuiMessageBox *createInfoBox(const UIString &text, CallbackFunc callbackFunc = nullptr, bool modal = true);
    static CuiMessageBox *createWaitingBox(const UIString &text, CallbackFunc callbackFunc = nullptr, bool modal = true);    // a Cancel button and the runner
    static CuiMessageBox *createDialogBox(const UIString &text, GenericButtonType buttonDefault, GenericButtonType buttonCancel, CallbackFunc callbackFunc = nullptr, bool modal = true);
    static CuiMessageBox *createOkCancelBox(const UIString &text, CallbackFunc callbackFunc = nullptr, bool modal = true);
    static CuiMessageBox *createYesNoBox(const UIString &text, CallbackFunc callbackFunc = nullptr, bool modal = true);

    bool pleaseKillMe() const { return m_killme; }
    void setModal(bool b);
    void setCallbackFunc(CallbackFunc func) { m_callbackFunc = func; }
    void setTransitionTarget(const char *target) { m_transitionTarget = target; }
    void killMe() { m_killme = true; }
    bool isModal() const { return m_modal; }

    void setText(const UIString &text, bool doLayout = true);
    void addButton(const ButtonInfo &info, bool doLayout = false);
    void addButton(GenericButtonType type, bool isDefault, bool isCancel, bool doLayout = false);
    void setButtons(const ButtonInfo *buttons, int numButtons, bool doLayout = true);
    void setProgressbar(bool b);
    void setRunner(bool b, bool doLayout = true);
    void layout();
    void closeMessageBox();                                                              // hides the page, emits CLOSED, runs the callback and the transition
    void connectToMessages(MessageDispatch::Receiver &receiver) const;
    void disconnectFromMessages(MessageDispatch::Receiver &receiver) const;
    ClosedTransceiver &getTransceiverClosed();
    MessageDispatch::Emitter &getEmitter() { return *m_emitter; }
    GenericButtonType getCompletedButtonType() const { return m_completedButtonType; }  // +0x2c
    bool completedAffirmative() const { return m_completedButtonType == GBT_Yes || m_completedButtonType == GBT_Ok; }
    UIText *getUIText() const { return m_text; }
    UIPage *getMainPage() const { return m_mainPage; }
    UIPage *getInnerPage() const { return m_innerPage; }
    bool hasWidgets() const { return m_text != nullptr; }

    virtual void OnButtonPressed(UIWidget *context);

    // the widgets ensureFocus touches; the creating code fills them in (tests fill them by hand)
    void setWidgets(UIPage *mainPage, UIWidget *innerPage, UIWidget *closeButton);
    void addButtonWidget(UIWidget *button);

    // the "is this button the default button" test makes on UIButton (bit 2 of the byte at +0x120)
    typedef bool (*DefaultButtonTest)(const UIWidget &button);
    static void setDefaultButtonTest(DefaultButtonTest test);

    virtual ~CuiMessageBox();

protected:
    // Without a root page or without a "/MsgBox" page (unit tests of the registry, a client without the UI tree) the box has no widgets (hasWidgets is
    // false): the original would fail on the missing page.
    CuiMessageBox(bool modal, CallbackFunc callbackFunc);

private:
    CuiMessageBox(const CuiMessageBox &);
    CuiMessageBox &operator=(const CuiMessageBox &);

    bool m_killme;                          // +4
    bool m_modal;                           // +5
    UIPage *m_mainPage;                     // +8
    UIPage *m_innerPage;                    // +c
    UIText *m_text;                         // +10
    UIScrollbar *m_scrollbar;               // +14
    UIButton *m_sampleButton;               // +18
    std::vector<UIWidget *> m_buttons;      // +20 (the original keeps a pointer to the vector)
    const char *m_transitionTarget;         // +24
    MessageDispatch::Emitter *m_emitter;    // +28
    GenericButtonType m_completedButtonType;   // +2c
    ClosedTransceiver *m_transceiverClosed; // +30
    UIWidget *m_closeButton;                // +34
    CallbackFunc m_callbackFunc;            // +38
    UIWidget *m_runner;                     // +3c (a UIRunner from the message-box page)
    UIComposite *m_composite;               // +40
    UIComposite *m_compositeButtons;        // +44
    UIRect m_compositeMargins;              // +48
};

#endif
