// SwgCuiCredits.h -- the "Credits" screen of the game menu: the lines of datatables/player/credits.iff (SwgCuiCreditsData) laid out in a composite from seven
// sample widgets, scrolled upward at 60 pixels a second and wrapped around; a key press closes it and brings the HUD back.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CORE_SWGCUICREDITS_H
#define SWG_CLIENT_SWGUSERINTERFACE_CORE_SWGCUICREDITS_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

class UIComposite;
class UIPage;
class UIText;

class SwgCuiCredits : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;      // "Credits"
    static const char *const PagePath;          // "/Credits"

    explicit SwgCuiCredits(UIPage &page);

    virtual void update(float deltaTimeSecs);
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);

    void build();
    UIComposite *getComposite() const { return m_composite; }
    float getScrollTime() const { return m_scrollTime; }

protected:
    virtual ~SwgCuiCredits();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiCredits();
    SwgCuiCredits(const SwgCuiCredits &);
    SwgCuiCredits &operator=(const SwgCuiCredits &);

    UIComposite *m_composite;                                    // +0x88 "comp"
    UIText *m_sampleHeader;                                      // +0x8c column 2
    UIText *m_sampleNames;                                       // +0x90 column 4 (consecutive rows share one text)
    UIText *m_sampleMain;                                        // +0x94 column 0
    UIText *m_sampleCompany;                                     // +0x98 column 1
    UIText *m_sampleTitle;                                       // +0x9c column 3
    UIText *m_sampleText;                                        // +0xa0 column 5
    UIPage *m_sampleSpacer;                                      // +0xa4 an empty row (column 7) and the page-high spacer before and after
    float m_scrollTime;                                          // +0xa8
};

#endif
