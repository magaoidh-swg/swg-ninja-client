// SwgCuiSkills2.h -- the skills window: a tabbed pane over the profession list, the "my stats" page and the selected profession's skill graph.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 SwgCuiSkills2ProfessionList * | +0x8c SwgCuiSkills2MyStats * | +0x90 SwgCuiSkills2Profession *
//   | +0x94 UITabbedPane * "tabs"  (sizeof 0x98)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUISKILLS2_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUISKILLS2_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

class SwgCuiSkills2MyStats;
class SwgCuiSkills2Profession;
class SwgCuiSkills2ProfessionList;
class UIPage;
class UITabbedPane;

class SwgCuiSkills2 : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiSkills2(UIPage &page);

    virtual void OnTabbedPaneChanged(UIWidget *context);               // the first tab shows the owned professions and the profession page, the others hide it

    SwgCuiSkills2ProfessionList *getProfessionList() const { return m_professionList; }
    SwgCuiSkills2MyStats *getMyStats() const { return m_myStats; }
    SwgCuiSkills2Profession *getProfession() const { return m_profession; }
    UITabbedPane *getTabs() const { return m_tabs; }

protected:
    virtual ~SwgCuiSkills2();
    virtual void performActivate();                                    // slot 9: CuiManager::requestPointer(true), list and profession page activated, then the tab pane's SetActive
    virtual void performDeactivate();                                  // slot 10: requestPointer(false), the three pages deactivated

private:
    SwgCuiSkills2();
    SwgCuiSkills2(const SwgCuiSkills2 &);
    SwgCuiSkills2 &operator=(const SwgCuiSkills2 &);

    SwgCuiSkills2ProfessionList *m_professionList;                     // +0x88  page "pageProfessionList"
    SwgCuiSkills2MyStats *m_myStats;                                   // +0x8c  page "pageMyStats"
    SwgCuiSkills2Profession *m_profession;                             // +0x90  page "pageProfession"
    UITabbedPane *m_tabs;                                              // +0x94  "tabs"
};

#endif
