// SwgCuiSkills2MyStats.h -- the "my stats" page of the skills window: three tables with the player's skill modifiers, experience and certifications, and the
// "show the experience monitor" check box.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 tableMods (UITable) | +0x8c tableExp | +0x90 tableCerts | +0x94 MessageDispatch::Callback *
//   | +0x98 checkExpMonitor (UICheckbox) | +0x9c ExpMonitorCallbackReceiver * (8 bytes: vptr, mediator)  (sizeof 0xa0)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUISKILLS2MYSTATS_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUISKILLS2MYSTATS_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

class CreatureObject;
class PlayerObject;
class UICheckbox;
class UIPage;
class UIWidget;
namespace MessageDispatch { class Callback; }

class SwgCuiSkills2MyStats : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiSkills2MyStats(UIPage &page);

    virtual void OnCheckboxSet(UIWidget *context);                     // CuiPreferences::setUseExpMonitor(check box state)
    virtual void OnCheckboxUnset(UIWidget *context);

    // one row per skill modifier the creature has, except the ones named "private_..." -- column 0 the localized modifier name (cell name = the modifier)
    // column 1 "%+d" of the value, or "%+d/%+d" (value, value + bonus) when there is a bonus; tooltip of column 0: name, "\n", the modifier description
    void updateMods();
    // one row per experience type -- localized experience name, "%+d" of the amount; tooltip: name, "\n", the experience description
    void updateExperience();
    // one row per command whose name starts with "cert_" -- the localized command name (tooltip: the same text)
    void updateCertifications();

    // ExpMonitorCallbackReceiver::performCallback: the check box follows CuiPreferences::getUseExpMonitor
    void updateExpMonitorCheckbox();

    // the message handlers (OwnedTransceiver callbacks of performActivate)
    void onSkillModsChanged(const CreatureObject &creature);
    void onExperienceChanged(const PlayerObject &player);
    void onCommandsChanged(const PlayerObject &player);

    UIWidget *getTableMods() const { return m_tableMods; }
    UIWidget *getTableExp() const { return m_tableExp; }
    UIWidget *getTableCerts() const { return m_tableCerts; }
    UICheckbox *getCheckExpMonitor() const { return m_checkExpMonitor; }

protected:
    virtual ~SwgCuiSkills2MyStats();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiSkills2MyStats();
    SwgCuiSkills2MyStats(const SwgCuiSkills2MyStats &);
    SwgCuiSkills2MyStats &operator=(const SwgCuiSkills2MyStats &);

    class ExpMonitorCallbackReceiver;

    UIWidget *m_tableMods;                                             // +0x88  "tableMods" (TUITable)
    UIWidget *m_tableExp;                                              // +0x8c  "tableExp"
    UIWidget *m_tableCerts;                                            // +0x90  "tableCerts"
    MessageDispatch::Callback *m_callback;                             // +0x94
    UICheckbox *m_checkExpMonitor;                                     // +0x98  "checkExpMonitor"
    ExpMonitorCallbackReceiver *m_receiver;                            // +0x9c
};

#endif
