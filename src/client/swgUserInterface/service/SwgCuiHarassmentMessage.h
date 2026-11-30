// SwgCuiHarassmentMessage.h -- the notice that comes before a harassment report: a short text about what the report is for and Cancel / Continue buttons.  Continue opens the
// harassment report ("WS_HarassmentReport") or, when the notice was started from a knowledge base search, the ticket submission window; the notice closes itself either way.
//
//
// Original layout (sizeof 0x94): CuiMediator (0x84) | UIEventCallback at +0x84 | +0x88 buttonCancel | +0x8c buttonContinue | +0x90 bool started from a knowledge base search.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SERVICE_SWGCUIHARASSMENTMESSAGE_H
#define SWG_CLIENT_SWGUSERINTERFACE_SERVICE_SWGCUIHARASSMENTMESSAGE_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

class UIButton;
class UIPage;

class SwgCuiHarassmentMessage : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiHarassmentMessage(UIPage &page);

    // a copy of the page "/PDA.Service.harassmentMessage" below `root`, made the top window of the root, and the window on it; null without the page
    static SwgCuiHarassmentMessage *create(UIPage &root);

    virtual void OnButtonPressed(UIWidget *context);

    void setFromKnowledgeBaseSearch(bool fromSearch) { m_fromKnowledgeBaseSearch = fromSearch; }
    bool isFromKnowledgeBaseSearch() const { return m_fromKnowledgeBaseSearch; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UIButton *getButtonContinue() const { return m_buttonContinue; }

protected:
    virtual ~SwgCuiHarassmentMessage();

private:
    SwgCuiHarassmentMessage();
    SwgCuiHarassmentMessage(const SwgCuiHarassmentMessage &);
    SwgCuiHarassmentMessage &operator=(const SwgCuiHarassmentMessage &);

    UIButton *m_buttonCancel;                                                               // +0x88 "buttonCancel"
    UIButton *m_buttonContinue;                                                             // +0x8c "buttonContinue"
    bool m_fromKnowledgeBaseSearch;                                                         // +0x90
};

#endif
