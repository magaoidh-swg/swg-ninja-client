// SwgCuiHarassmentReport.h -- the harassment report window ("WS_HarassmentReport", page "/pda.Service.harassment"): the player types the name of the player who harassed
// him, verifies it with the server (CommunityManager::requestVerifyPlayerName), describes what happened and submits a trouble ticket in the category "community standard" /
// "harassment" (CustomerServiceManager::requestTicketCreation).
//
//
// Original layout (sizeof 0xc8): CuiMediator (0x84) | UIEventCallback at +0x84 | +0x88 Callback * | +0x8c buttonSubmit | +0x90 buttonCancel | +0x94 buttonVerifyName |
//   +0x98 textVerifyName (UIText) | +0x9c textBoxPlayerName (UITextbox) | +0xa0 textComments (UIText) | +0xa4 wstring the verified name | +0xb0 bool waiting for the answer |
//   +0xb4 float seconds to the next dot | +0xb8 wstring the dots | +0xc4 float seconds since the request.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SERVICE_SWGCUIHARASSMENTREPORT_H
#define SWG_CLIENT_SWGUSERINTERFACE_SERVICE_SWGCUIHARASSMENTREPORT_H

#include "CommunityManager.h"
#include "CuiMediator.h"
#include "UIEventCallback.h"

#include <utility>

namespace MessageDispatch { class Callback; }
class UIButton;
class UIPage;
class UIText;
class UITextbox;

class SwgCuiHarassmentReport : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiHarassmentReport(UIPage &page);

    // UIEventCallback -
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);                        // slot 0: Enter in the name box verifies the name
    virtual void OnButtonPressed(UIWidget *context);

    virtual void update(float deltaTimeSecs);                                               // slot 4: the dots of the waiting text, the 30 second time out

    // the answer of the server to the verification (the message of CommunityManager::requestVerifyPlayerNameResponse); ignored when none is awaited
    void onVerifyResponse(const CommunityManager::Messages::RequestVerifyPlayerNameResponse::Response &response);

    // the ids of the category "community standard" and of its sub category "harassment" in the service category list (0 where the lists do not have them)
    static void findHarassmentCategory(unsigned int &categoryId, unsigned int &subCategoryId);

    // ---- state read-outs (tests) ---------------------------------------------------------------------------------------------------------------------------
    const Unicode::String &getVerifiedName() const { return m_verifiedName; }
    bool isWaitingForVerification() const { return m_verifying; }
    float getSecondsSinceRequest() const { return m_elapsed; }
    const Unicode::String &getDots() const { return m_dots; }
    UIText *getTextVerifyName() const { return m_textVerifyName; }
    UITextbox *getTextBoxPlayerName() const { return m_textBoxPlayerName; }
    UIText *getTextComments() const { return m_textComments; }
    UIWidget *getButtonSubmit() const;
    UIWidget *getButtonCancel() const;
    UIWidget *getButtonVerifyName() const;

protected:
    virtual ~SwgCuiHarassmentReport();
    virtual void performActivate();                                                         // slot 9: the name box takes the keyboard focus

private:
    SwgCuiHarassmentReport();
    SwgCuiHarassmentReport(const SwgCuiHarassmentReport &);
    SwgCuiHarassmentReport &operator=(const SwgCuiHarassmentReport &);

    void verifyName();

    MessageDispatch::Callback *m_callback;                                                  // +0x88
    UIButton *m_buttonSubmit;                                                               // +0x8c "buttonSubmit"
    UIButton *m_buttonCancel;                                                               // +0x90 "buttonCancel"
    UIButton *m_buttonVerifyName;                                                           // +0x94 "buttonVerifyName"
    UIText *m_textVerifyName;                                                               // +0x98 "textVerifyName"
    UITextbox *m_textBoxPlayerName;                                                         // +0x9c "textBoxPlayerName"
    UIText *m_textComments;                                                                 // +0xa0 "textComments"
    Unicode::String m_verifiedName;                                                         // +0xa4
    bool m_verifying;                                                                       // +0xb0
    float m_dotTimer;                                                                       // +0xb4
    Unicode::String m_dots;                                                                 // +0xb8
    float m_elapsed;                                                                        // +0xc4
};

#endif
