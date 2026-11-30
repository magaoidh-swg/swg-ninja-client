// CuiInputBox.h -- the generic "question + text box + Yes / No" dialog, and CuiSetName (its subclass that renames an object with the server command "setName").
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 UIText question | +0x8c UITextbox text | +0x90 UIButton buttonYes | +0x94 UIButton buttonNo
//   | +0x98 bool callbackCalled | +0x9c Callback | +0xa0 CachedNetworkId target (8 bytes) | +0xa8 MessageDispatch::Emitter * (0x10 bytes, created and deleted, never used)
#ifndef SWG_CLIENT_CUIGAME_DIALOGS_CUIINPUTBOX_H
#define SWG_CLIENT_CUIGAME_DIALOGS_CUIINPUTBOX_H

#include "CuiMediator.h"
#include "NetworkId.h"
#include "Unicode.h"

class UIButton;
class UIPage;
class UIText;
class UITextbox;

class CuiInputBox : public CuiMediator, public UIEventCallback
{
public:
    // calls this with (answered yes, the text of the text box, the target of the box)
    typedef void (*Callback)(bool yes, const Unicode::String &text, const NetworkId &target);

    explicit CuiInputBox(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual bool close();

    void setQuestion(const Unicode::String &text);
    void setText(const Unicode::String &text);
    void setCallback(Callback callback) { m_callback = callback; }
    void setTarget(const NetworkId &target) { m_target = target; }
    const NetworkId &getTarget() const { return m_target; }
    bool wasCallbackCalled() const { return m_callbackCalled; }

    // slot 12: calls the callback (when set) with the answer and the target and remembers that it did
    virtual void onResult(bool yes, const Unicode::String &text);

    UIText *getQuestionText() const { return m_question; }
    UITextbox *getTextbox() const { return m_text; }
    UIButton *getButtonYes() const { return m_buttonYes; }
    UIButton *getButtonNo() const { return m_buttonNo; }

protected:
    virtual ~CuiInputBox();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    CuiInputBox();
    CuiInputBox(const CuiInputBox &);
    CuiInputBox &operator=(const CuiInputBox &);

    UIText *m_question;              // +0x88  "question"
    UITextbox *m_text;               // +0x8c  "text"
    UIButton *m_buttonYes;           // +0x90  "buttonYes"
    UIButton *m_buttonNo;            // +0x94  "buttonNo"
    bool m_callbackCalled;           // +0x98
    Callback m_callback;             // +0x9c
    NetworkId m_target;              // +0xa0
};

class CuiSetName : public CuiInputBox
{
public:
    explicit CuiSetName(UIPage &page);

    // the answer goes through CuiInputBox::onResult, then a yes on a waypoint object sends the command "setName" with the text
    virtual void onResult(bool yes, const Unicode::String &text);

    // a console command handler: "<networkId> <question>" activates the "SetName" window (CuiMediatorFactory::activateInWorkspace), points it at the
    // object, writes the question and puts the object's name into the text box
    static void openFromCommand(const Unicode::String &parameters);

protected:
    virtual ~CuiSetName();
};

#endif
