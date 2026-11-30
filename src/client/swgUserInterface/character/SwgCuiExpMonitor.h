// SwgCuiExpMonitor.h -- one experience monitor: a drop down with the skills the player can still learn, a bar showing how much of the selected skill's experience
// the player has, and the experience name next to it.  SwgCuiExpMonitorBox (SwgCuiExpMonitorBox.h) puts several of them on the heads-up display.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 comboSkill (UIComboBox) | +0x8c textExp (UIText, optional) | +0x90 pageBar (UIPage)
//   | +0x94 MessageDispatch::Callback * | +0x98 UIColor colorComplete (UIColor::green) | +0x9c UIColor colorDefault (UIColor::yellow) | +0xa0 int index (the
//   CuiSkillManager experience monitor slot) | +0xa4 bool initialized  (sizeof 0xa8)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUIEXPMONITOR_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUIEXPMONITOR_H

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "UITypes.h"

#include <string>
#include <utility>

class CreatureObject;
class PlayerObject;
class UIPage;
class UIText;
class UIWidget;
namespace MessageDispatch { class Callback; }

class SwgCuiExpMonitor : public CuiMediator, public UIEventCallback
{
public:
    SwgCuiExpMonitor(UIPage &page, int index);

    // vtable slot 4: once the player has a PlayerObject the list is built and the monitor stops updating
    virtual void update(float deltaTimeSecs);

    virtual void OnGenericSelectionChanged(UIWidget *context);         // the combo box selection changed -> update bar

    // the message handlers (OwnedTransceiver callbacks of performActivate)
    void onSkillsChanged(const CreatureObject &creature);
    void onExperienceChanged(const PlayerObject &player);
    void onPlayerSetup(const CreatureObject &creature);
    void onExpMonitorSkillChanged(const std::pair<int, std::string> &change);

    // rebuilds the combo box from CuiSkillManager::getAcquirableSkills (sorted by localized name, one entry per name) and selects the monitor's skill
    void rebuildSkillList();
    // bar width (x87: width * experience / cost), bar colour, tooltip, experience name
    void updateBar();

    int getIndex() const { return m_index; }
    bool isInitialized() const { return m_initialized; }
    UIWidget *getComboSkill() const { return m_comboSkill; }
    UIText *getTextExp() const { return m_textExp; }
    UIPage *getPageBar() const { return m_pageBar; }
    const UIColor &getColorComplete() const { return m_colorComplete; }
    const UIColor &getColorDefault() const { return m_colorDefault; }

protected:
    virtual ~SwgCuiExpMonitor();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiExpMonitor();
    SwgCuiExpMonitor(const SwgCuiExpMonitor &);
    SwgCuiExpMonitor &operator=(const SwgCuiExpMonitor &);

    UIWidget *m_comboSkill;                                            // +0x88 "comboSkill" (TUIComboBox)
    UIText *m_textExp;                                                 // +0x8c "textExp" (optional)
    UIPage *m_pageBar;                                                 // +0x90 "pageBar"
    MessageDispatch::Callback *m_callback;                             // +0x94
    UIColor m_colorComplete;                                           // 0x98 property "colorComplete" (default UIColor::green)
    UIColor m_colorDefault;                                            // 0x9c property "colorDefault" (default UIColor::yellow)
    int m_index;                                                       // +0xa0
    bool m_initialized;                                                // +0xa4
};

#endif
