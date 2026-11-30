// SwgCuiButtonBar.h -- the HUD button strip (community, mail, inventory, journal): flashes the mail button for new mail, the inventory button while the inventory is
// over its volume limit and the journal button after a quest update, and lets the player flip the strip between a horizontal and a vertical layout from its
// context menu.
//
// Original layout (0xac bytes): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 buttonCommunity | +0x8c buttonMail | +0x90 buttoninventory | +0x94 buttonJournal |
//   +0x98 effectorNewMail | +0x9c effectorInventoryFull | +0xa0 effectorJournalMissionUpdate | +0xa4 bool effectingNewMail | +0xa5 bool effectingInventoryFull |
//   +0xa6 bool journalMissionUpdate | +0xa8 int journalMissionCount.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_SWGCUIBUTTONBAR_H
#define SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_SWGCUIBUTTONBAR_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

class UIBaseObject;
class UIButton;
class UIPage;

class SwgCuiButtonBar : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiButtonBar(UIPage &page);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);      // a context request on the bar's own page opens the layout popup
    virtual void OnPopupMenuSelection(UIWidget *context);                 // "horizontal" / "vertical" resizes the page, plays "increment_big"
    virtual void update(float deltaTimeSecs);

    void turnOffInventoryEffector();
    void enableJournalEffector(bool enable);
    void updateJournalEffector();

    UIButton *getCommunityButton() const { return m_communityButton; }
    UIButton *getMailButton() const { return m_mailButton; }
    UIButton *getInventoryButton() const { return m_inventoryButton; }
    UIButton *getJournalButton() const { return m_journalButton; }
    bool isEffectingNewMail() const { return m_effectingNewMail; }
    bool isEffectingInventoryFull() const { return m_effectingInventoryFull; }
    bool isJournalMissionUpdate() const { return m_journalMissionUpdate; }
    int getJournalMissionCount() const { return m_journalMissionCount; }

protected:
    // vtable slots 9 / 10: without them the bar never sets MS_updating and its mail / inventory / journal effectors never run
    virtual void performActivate();
    virtual void performDeactivate();

    virtual ~SwgCuiButtonBar();

private:
    SwgCuiButtonBar();
    SwgCuiButtonBar(const SwgCuiButtonBar &);
    SwgCuiButtonBar &operator=(const SwgCuiButtonBar &);

    UIButton *m_communityButton;                // +0x88  "buttonCommunity"
    UIButton *m_mailButton;                     // +0x8c  "buttonMail"
    UIButton *m_inventoryButton;                // +0x90  "buttoninventory"
    UIButton *m_journalButton;                  // +0x94  "buttonJournal"
    UIBaseObject *m_effectorNewMail;            // +0x98  "effectorNewMail"
    UIBaseObject *m_effectorInventoryFull;      // +0x9c  "effectorInventoryFull"
    UIBaseObject *m_effectorJournalMissionUpdate;   // +0xa0  "effectorJournalMissionUpdate"
    bool m_effectingNewMail;                    // +0xa4
    bool m_effectingInventoryFull;              // +0xa5
    bool m_journalMissionUpdate;                // +0xa6
    int m_journalMissionCount;                  // +0xa8
};

#endif
