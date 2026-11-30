// SwgCuiAvatarSetupProf.h -- the profession screen of character creation: a combo box of the professions, one creature per profession turning on a turntable
// in the 3D viewer, the description, the starting skills and the attribute table of the chosen profession; Back returns to the appearance screen, Next goes to the
// summary (name) screen.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 buttonBack | +0x8c buttonNext | +0x90 combo | +0x94 pageDescription | +0x98 textDescription | +0x9c pageSkills
//   | +0xa0 textSkills | +0xa4 listSkills | +0xa8 pageAttributes | +0xac textAttributes | +0xb0 tableAttributes | +0xb4 viewer | +0xb8 selected index | +0xbc vector<Watcher<CreatureObject>> *
//   | +0xc0 CuiTurntableAdapter * | +0xc4 last selected attribute row | +0xc8 transition finished.   (This reconstruction keeps the member ORDER, not the binary layout.)
// The viewer, the turntable, the creatures and the profession / skill data are reached through SwgCuiCreationHost.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUIAVATARSETUPPROF_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUIAVATARSETUPPROF_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

#include <vector>

class UIButton;
class UIComboBox;
class UIList;
class UIPage;
class UITable;
class UIText;

class SwgCuiAvatarSetupProf : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiAvatarSetupProf(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnShow(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);
    virtual void update(float deltaTimeSecs);

    void updateProfessionInfo(bool playSound);

    // views for the tests
    UIComboBox *getCombo() const { return m_combo; }
    UIButton *getButtonBack() const { return m_buttonBack; }
    UIButton *getButtonNext() const { return m_buttonNext; }
    UIList *getListSkills() const { return m_listSkills; }
    UITable *getTableAttributes() const { return m_tableAttributes; }
    UIText *getTextDescription() const { return m_textDescription; }
    UIText *getTextSkills() const { return m_textSkills; }
    UIText *getTextAttributes() const { return m_textAttributes; }
    UIWidget *getViewer() const { return m_viewer; }
    const std::vector<void *> &getCreatures() const { return m_creatures; }
    int getSelectedIndex() const { return m_selectedIndex; }
    bool isTransitionFinished() const { return m_transitionFinished; }
    long getLastSelectedAttribute() const { return m_lastSelectedAttribute; }

protected:
    virtual ~SwgCuiAvatarSetupProf();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiAvatarSetupProf();
    SwgCuiAvatarSetupProf(const SwgCuiAvatarSetupProf &);
    SwgCuiAvatarSetupProf &operator=(const SwgCuiAvatarSetupProf &);

    void removeCreaturesFromViewer();                                  // the loop share

    UIButton *m_buttonBack;                                            // +0x88  "buttonBack"
    UIButton *m_buttonNext;                                            // +0x8c  "buttonNext"
    UIComboBox *m_combo;                                               // +0x90  "combo"
    UIPage *m_pageDescription;                                         // +0x94  "pageDescription"
    UIText *m_textDescription;                                         // +0x98  "textDescription"
    UIPage *m_pageSkills;                                              // +0x9c  "pageSkills"
    UIText *m_textSkills;                                              // +0xa0  "textSkills"
    UIList *m_listSkills;                                              // +0xa4  "listSkills"
    UIPage *m_pageAttributes;                                          // +0xa8  "pageAttributes"
    UIText *m_textAttributes;                                          // +0xac  "textAttributes"
    UITable *m_tableAttributes;                                        // +0xb0  "tableAttributes"
    UIWidget *m_viewer;                                                // +0xb4  "viewer" (CuiWidget3dObjectListViewer)
    int m_selectedIndex;                                               // +0xb8
    std::vector<void *> m_creatures;                                   // +0xbc  (Watcher<CreatureObject> in the original)
    void *m_turntable;                                                 // +0xc0  CuiTurntableAdapter *
    long m_lastSelectedAttribute;                                      // +0xc4
    bool m_transitionFinished;                                         // +0xc8
};

#endif
