// SwgCuiOpt.h -- the options window: a tabbed pane with one SwgCuiOptBase pane per tab (afk, alarm, chat, chat colors, combat, controls, graphics, misc, sound, terrain, ui),
// the OK and Cancel buttons, and the saving of the option files when a tab changes or the window closes.
//
// Original layout (sizeof 0x9c): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 map<int, SwgCuiOptBase *> * | +0x8c UITabbedPane *tabs | +0x90 buttonOk | +0x94 buttonCancel
//   | +0x98 bool keepChanges.  A process-wide static holds the pane whose tab is shown.
// The pane keys of the map (and so the order of every loop): 0 afk, 1 alarm, 2 chat, 3 chatColors, 4 combat, 5 controls, 6 graphics, 7 misc, 8 sound, 9 terrain, 10 ui.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_OPTIONS_SWGCUIOPT_H
#define SWG_CLIENT_SWGUSERINTERFACE_OPTIONS_SWGCUIOPT_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

#include <map>

class SwgCuiOptBase;
class UIButton;
class UITabbedPane;

class SwgCuiOpt : public CuiMediator, public UIEventCallback
{
public:
    enum PaneKey { PK_afk, PK_alarm, PK_chat, PK_chatColors, PK_combat, PK_controls, PK_graphics, PK_misc, PK_sound, PK_terrain, PK_ui, PK_count };

    explicit SwgCuiOpt(UIPage &page);

    virtual bool close();                                                  // slot 2: the pane values are reverted unless OK was pressed
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnTabbedPaneChanged(UIWidget *context);

    SwgCuiOptBase *getPane(PaneKey key) const;                             // the map lookup
    UITabbedPane *getTabs() const { return m_tabs; }
    UIButton *getButtonOk() const { return m_buttonOk; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    bool getKeepChanges() const { return m_keepChanges; }

    // the pane whose tab is shown; asks it to read its widgets again (the Game calls this when brightness / contrast / gamma changed)
    static SwgCuiOptBase *getActivePane();
    static void queryActivePaneWidgetValues();

protected:
    virtual ~SwgCuiOpt();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiOpt();
    SwgCuiOpt(const SwgCuiOpt &);
    SwgCuiOpt &operator=(const SwgCuiOpt &);

    std::map<int, SwgCuiOptBase *> *m_panes;                               // +0x88
    UITabbedPane *m_tabs;                                                  // +0x8c "tabs"
    UIButton *m_buttonOk;                                                  // +0x90 "buttonOk"
    UIButton *m_buttonCancel;                                              // +0x94 "buttonCancel"
    bool m_keepChanges;                                                    // +0x98
};

#endif
