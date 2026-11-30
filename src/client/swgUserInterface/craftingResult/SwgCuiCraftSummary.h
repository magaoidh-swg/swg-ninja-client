// SwgCuiCraftSummary.h -- the assembly summary window of a crafting session ("WS_CraftSummary", page /Craft.Summary): the outcome text of the assembly and a table with
// one row per experimentation attribute (name, percent, a bar widget) next to the info pane of the prototype.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_SWGCUICRAFTSUMMARY_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_SWGCUICRAFTSUMMARY_H

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "UINotification.h"

#include <vector>

class SwgCuiInventoryInfo;
class UIButton;
class UIPage;
class UIText;
class UITable;

namespace MessageDispatch
{
    class Callback;
}

class SwgCuiCraftSummary : public CuiMediator, public UIEventCallback, public UINotification
{
public:
    static const char *const MediatorName;      // "WS_CraftSummary"
    static const char *const PagePath;          // "/Craft.Summary"

    explicit SwgCuiCraftSummary(UIPage &page);

    virtual void performActivate();
    virtual void performDeactivate();
    virtual bool close();

    virtual void OnButtonPressed(UIWidget *context);
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, Code notificationCode);

    // ---- views for the tests ------------------------------------------------------------------------------------------------------------------
    UIButton *getButtonNext() const { return m_buttonNext; }
    UITable *getTable() const { return m_table; }
    UIPage *getPageSampleBar() const { return m_pageSampleBar; }
    UIText *getTextSuccess() const { return m_textSuccess; }
    SwgCuiInventoryInfo *getMediatorInfo() const { return m_mediatorInfo; }
    const std::vector<UIPage *> &getBars() const { return *m_bars; }
    bool getTransition() const { return m_transition; }
    void setTransition(bool b) { m_transition = b; }
    bool getSessionEnded() const { return m_sessionEnded; }

    void onSessionEnded(const bool &normalExit);

protected:
    virtual ~SwgCuiCraftSummary();

private:
    SwgCuiCraftSummary(const SwgCuiCraftSummary &);
    SwgCuiCraftSummary &operator=(const SwgCuiCraftSummary &);

    UIButton *m_buttonNext;                              // +8c ("buttonNext")
    bool m_transition;                                   // +90
    SwgCuiInventoryInfo *m_mediatorInfo;                 // +94 (the child page "pageMediatorInfo")
    UITable *m_table;                                    // +98 ("table")
    UIPage *m_pageSampleBar;                             // +9c ("pageSampleBar")
    std::vector<UIPage *> *m_bars;                       // +a0
    MessageDispatch::Callback *m_callback;               // +a4
    UIText *m_textSuccess;                               // +a8 ("textSuccess")
    bool m_sessionEnded;                                 // +ac
};

#endif
