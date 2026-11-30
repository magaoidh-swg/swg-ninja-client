// SwgCuiStatMigration.h -- the stat migration window ("WS_StatMigration" -> /PDA.StatMigration): the nine base attributes (health, strength, constitution,
// action, quickness, stamina, mind, focus, willpower) with their current value, a slider for the target value inside the species' limits and the
// points left to spend; OK sends the targets once every point is spent, Cancel closes.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUISTATMIGRATION_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUISTATMIGRATION_H

#include "CuiMediator.h"
#include "Receiver.h"
#include "UIEventCallback.h"
#include "Unicode.h"

#include <functional>
#include <string>
#include <utility>
#include <vector>

class UIButton;
class CreatureObject;
class UIPage;
class UIText;

class SwgCuiStatMigration : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;      // "WS_StatMigration"
    static const char *const PagePath;          // "/PDA.StatMigration"
    enum { StatCount = 9 };

    struct Services
    {
        std::function<bool(int out[StatCount])> getBaseAttributes;                          // false without a player creature
        std::function<bool(std::vector<std::pair<int, int> > &limits)> getRacialMinMaxes;   // false without a creature / template
        std::function<void(const std::string &command, const Unicode::String &params)> sendPlayerCommand;
        std::function<bool()> isSinglePlayer;
    };
    static Services &services();

    explicit SwgCuiStatMigration(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnSliderbarChanged(UIWidget *context);
    void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);

    // the window shows `creature`; with the species limits at hand the stats are read from it.  The Services read the player's creature, the only one the
    // HUD ever shows (the id of ShowStatMigration is the player's)
    void setCreature(const CreatureObject *creature);
    void updateFromCreature();
    void sendTargets();
    // for the tests
    int getPointsLeft() const { return m_pointsLeft; }
    const std::vector<std::pair<int, int> > &getStats() const { return m_stats; }
    void setTargets(const std::vector<int> &targets, int pointsLeft);                 // the body of receiveMessage
    // for the self-test: every stat page has its slider "stat" and the texts "current" / "target"
    bool hasAllStatWidgets() const;

protected:
    virtual ~SwgCuiStatMigration();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiStatMigration();
    SwgCuiStatMigration(const SwgCuiStatMigration &);
    SwgCuiStatMigration &operator=(const SwgCuiStatMigration &);

    void updatePointsLeft();
    void updateStats();
    UIWidget *slider(size_t index) const;                                             // page->GetChild("stat") as a UISliderbar

    MessageDispatch::MemberFunctionReceiver<SwgCuiStatMigration> m_receiver;          // +0x88
    std::vector<std::pair<int, int> > m_stats;                                        // +0x94 (current, target)
    std::vector<UIPage *> m_statPages;                                                // +0xa0
    int m_pointsLeft;                                                                 // +0xac
    UIText *m_pointsLeftText;                                                         // +0xb0
    UIButton *m_buttonOk;                                                             // +0xb4
    UIButton *m_buttonCancel;                                                         // +0xb8
    std::vector<std::pair<int, int> > m_limits;                                       // +0xc0
    std::vector<int> m_sliderTargets;                                                 // +0xcc
};

#endif
