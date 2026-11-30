// SwgCuiCombatQueue.h -- the combat queue window: one item (icon + name) per queued command of the ClientCommandQueue that is flagged "addToCombatQueue", cooldown
// bars that drain after the server removes a command, the name of the target, a "clear queue" and a "peace" button.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_SWGCUICOMBATQUEUE_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_SWGCUICOMBATQUEUE_H

#include "ClientCommandQueue.h"
#include "CombatHudHost.h"
#include "CreatureObject.h"
#include "CuiMediator.h"
#include "Transceiver.h"
#include "UIEventCallback.h"

#include <map>

class UIButton;
class UIImage;
class UIPage;
class UIText;

class SwgCuiCombatQueue : public CuiMediator, public UIEventCallback
{
public:
    static const char *const ActionCollapse;       // "combatQueueCollapse"
    static const char *const ActionExpand;         // "combatQueueExpand"
    static const char *const ActionClear;          // "clearCombatQueue"
    static const char *const PopupItemClear;       // "combatQueue_clear"
    static const char *const PopupItemLabel;       // "Dump"

    // The cooldown of a removed command: `total` is the wait time the server announced, `remaining` counts down (map<uint, Cooldown> node +0x14 / +0x18)
    struct Cooldown
    {
        Cooldown() : total(0.0f), remaining(0.0f) {}
        Cooldown(float t, float r) : total(t), remaining(r) {}
        float total;
        float remaining;
    };
    typedef std::map<uint32_t, Cooldown> CooldownMap;

    // SwgCuiCombatQueue::SwgCuiCombatQueueAction (a CuiAction)
    class SwgCuiCombatQueueAction : public CombatHud::Action
    {
    public:
        explicit SwgCuiCombatQueueAction(SwgCuiCombatQueue &owner) : m_owner(owner) {}
        virtual bool performAction(const std::string &id, const Unicode::String &params);
        SwgCuiCombatQueue &getOwner() const { return m_owner; }

    private:
        SwgCuiCombatQueue &m_owner;                // +4
    };

    explicit SwgCuiCombatQueue(UIPage &page);

    // ---- UIEventCallback face -------------------------------------------------------------------------------------------------------------
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);        // the context menu of the item list
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnPopupMenuSelection(UIWidget *context);                   // it only asks the widget for IsA(TUIPopupMenu)

    // ---- the queue ---------------------------------------------------------------------------------------------------------------------------
    void updateTargetName();                       // the HUD calls it when the player's target changes (SwgCuiHudWindowManager)
    void setVisibleFlag(bool visible);             // the "combatQueueCollapse" / "combatQueueExpand" actions
    static void clearQueue();                      // removes every command that is shown in the queue
    void updateVisibility();
    void rebuildFromQueue();
    UIPage *addItem(uint32_t sequenceId, const ClientCommandQueue::Entry *entry);
    UIPage *getFreeItem();
    UIPage *findItem(uint32_t sequenceId);
    void setCooldown(uint32_t sequenceId, float waitTime);
    // fills one item widget: the command icon, the localized command name and the item name (the sequence id)
    void populateItem(UIPage &item, uint32_t sequenceId, const ClientCommandQueue::Entry *entry);

    // the message callbacks
    void onCommandAdded(const ClientCommandQueue::Messages::Added::Payload &payload);
    void onCommandRemoving(const ClientCommandQueue::Messages::Removing::Payload &payload);
    void onStatesChanged(const CreatureObject &creature);

    UIPage *getVolumePage() const { return m_volumePage; }
    UIPage *getSampleItem() const { return m_sampleItem; }
    UIButton *getButtonClear() const { return m_buttonClear; }
    UIButton *getButtonPeace() const { return m_buttonPeace; }
    UIText *getTargetNameText() const { return m_targetNameText; }
    int getItemCount() const { return m_itemCount; }
    bool getVisibleFlag() const { return m_visibleFlag; }
    const CooldownMap &getCooldowns() const { return m_cooldowns; }
    const UIString &getStringAttack() const { return m_stringAttack; }
    CombatHud::ObjectId getLastTarget() const { return m_lastTarget; }
    SwgCuiCombatQueueAction *getAction() const { return m_action; }

protected:
    virtual ~SwgCuiCombatQueue();

    virtual void performActivate();
    virtual void performDeactivate();

public:
    virtual void update(float deltaTimeSecs);

private:
    SwgCuiCombatQueue();
    SwgCuiCombatQueue(const SwgCuiCombatQueue &);
    SwgCuiCombatQueue &operator=(const SwgCuiCombatQueue &);

    UIPage *m_volumePage;                          // +88 ("VolumePage", type 0x27)
    UIPage *m_sampleItem;                          // +8c ("SampleItem", type 0x19)
    UIButton *m_buttonClear;                       // +90 ("ClearButton")
    UIButton *m_buttonPeace;                       // +94 ("PeaceAttackButton")
    UIText *m_targetNameText;                      // +98 ("TargetNameText")
    UIString m_stringAttack;                       // +9c (the CodeData string "stringAttack"; the original loads it twice, +9c and +a8, and uses neither)
    UIString m_stringAttack2;                      // +a8
    SwgCuiCombatQueueAction *m_action;             // +b4
    CombatHud::ObjectId m_lastTarget;              // +b8
    MessageDispatch::Callback *m_callback;         // +c8
    int m_itemCount;                               // +d0
    bool m_visibleFlag;                            // +d4
    CooldownMap m_cooldowns;                       // +d8
};

#endif
