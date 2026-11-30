// CuiConsent.h -- the yes / no window of a consent request ("/PDA.Consent": a question text and the buttons buttonYes / buttonNo).
//
#ifndef SWG_CLIENT_CUIGAME_OVERLAYS_CUICONSENT_H
#define SWG_CLIENT_CUIGAME_OVERLAYS_CUICONSENT_H

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "Unicode.h"

class UIButton;
class UIPage;
class UIText;
namespace MessageDispatch { class Callback; }

class CuiConsent : public CuiMediator, public UIEventCallback
{
public:
    explicit CuiConsent(UIPage &page);

    virtual bool close();
    virtual void OnButtonPressed(UIWidget *context);

    // a copy of the page "/PDA.Consent" below `parent` on top, and a CuiConsent for it
    static CuiConsent *createInto(UIPage &parent);

    void setQuestion(const Unicode::String &question);
    int getId() const { return m_id; }
    void setId(int id) { m_id = id; }
    void setClientOnly(bool clientOnly) { m_clientOnly = clientOnly; }
    bool getResponseSent() const { return m_responseSent; }
    bool getClientOnly() const { return m_clientOnly; }
    const Unicode::String &getQuestion() const { return m_question; }
    UIText *getQuestionText() const { return m_questionText; }
    UIButton *getYesButton() const { return m_yesButton; }
    UIButton *getNoButton() const { return m_noButton; }

protected:
    virtual ~CuiConsent();
    virtual void performActivate();                                     // the callback is added to both buttons
    virtual void performDeactivate();

private:
    CuiConsent();
    CuiConsent(const CuiConsent &);
    CuiConsent &operator=(const CuiConsent &);

    void respond(bool accepted);

    UIText *m_questionText;                    // +0x88  "text"
    UIButton *m_yesButton;                     // +0x8c  "buttonYes"
    UIButton *m_noButton;                      // +0x90  "buttonNo"
    MessageDispatch::Callback *m_callback;     // +0x94
    Unicode::String m_question;                // +0x98
    int m_id;                                  // +0xa4
    bool m_responseSent;                       // +0xa8
    bool m_clientOnly;                         // +0xa9
};

#endif
