// SwgCuiGroup.h -- the group window: one status panel (name, health / action / mind bars) per OTHER member of the player's group, stacked in a composite, with the
// leader / loot master marks in front of the names, a context menu to dismiss a member / leave / disband the group, and a focus mark on the member that is the player's
// look at target.
//
//
// Original layout (sizeof 0xb0): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 UIComposite *composite | +0x8c UIPage *sample (a held duplicate of the "sample" child) |
//   +0x90 vector<SwgCuiMfdStatus *> * (one per other member) | +0x94 MessageDispatch::Callback * | +0x98 bool a member page is pressed | +0xa0 NetworkId the member the
//   context menu was opened for | +0xa8 bool the user resized the window | +0xac int the window belongs to the space interface (Game when it was built).
// The six transceivers connected in the constructor: GroupObject MembersChanged / LootMasterChanged / LootRuleChanged and CreatureObject GroupChanged refresh the window
// when they concern the player's group; GroupObject MemberAdded / MemberRemoved do nothing (their handlers are a bare return).  performActivate adds
// CreatureObject LookAtTargetChanged (updates the focus mark).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SOCIAL_SWGCUIGROUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_SOCIAL_SWGCUIGROUP_H

#include "CuiMediator.h"
#include "GroupObject.h"
#include "NetworkId.h"
#include "UIEventCallback.h"
#include "Unicode.h"

#include <string>
#include <utility>
#include <vector>

class CreatureObject;
class SwgCuiMfdStatus;
class UIPage;
class UIWidget;
namespace MessageDispatch { class Callback; }

class SwgCuiGroup : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiGroup(UIPage &page);

    // UIEventCallback -
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnPopupMenuSelection(UIWidget *context);
    virtual void OnWidgetRectChanging(UIWidget *context, UIRect &rect);

    virtual void update(float deltaTimeSecs);                             // slot 4 (CuiMediator::update only)

    // ---- the window ---------------------------------------------------------------------------------------------------------------------------------------------------
    void refresh();                                                       // one status panel per other group member
    void clear();                                                         // no panels, no height
    void updateVisibility();                                              // the window is shown while the player is in a group
    void updateSize(int previousMemberCount);                             // the page grows / shrinks by the height of the panels added / removed
    void updateFocus();                                                   // the focus mark on the player's look at target

    // ---- message handlers -------------------------------------------------------------------------------------------------------------------------------------------
    void onMembersChanged(const GroupObject &group);
    void onMemberAdded(const std::pair<GroupObject *, const GroupObject::GroupMember *> &change);
    void onMemberRemoved(const std::pair<GroupObject *, const GroupObject::GroupMember *> &change);
    void onGroupChanged(const CreatureObject &creature);
    void onLootChanged(const GroupObject &group);                         // loot master and loot rule
    void onLookAtTargetChanged(const CreatureObject &creature);

    // ---- pure text rules (static, no window needed) ----------------------------------------------------------------------------------------------------------------
    // the mark in front of a member's name -- "\#00ff44 (" + "L" (leader) + ":" (both) + the loot rule code (loot master) + ") \#."; empty for any other member
    static Unicode::String formatMemberPrefix(const GroupObject *group, const NetworkId &memberId);
    // "FF" free for all, "ML" master looter, "LO" lottery, "RN" random; empty for an unknown rule
    static Unicode::String getLootRuleCode(int lootRule);
    // the name shown for a member that is not in the world: <decoded name>\#aaaaaa<out of range suffix>\#.
    static Unicode::String formatOutOfRangeName(const std::string &memberName);

    UIPage *getComposite() const { return m_composite; }
    UIPage *getSample() const { return m_sample; }
    size_t getMemberPanelCount() const { return m_panels->size(); }
    SwgCuiMfdStatus *getMemberPanel(size_t index) const { return (*m_panels)[index]; }
    const NetworkId &getContextTarget() const { return m_contextTarget; }
    bool isUserResized() const { return m_userResized; }
    bool isMouseDown() const { return m_mouseDown; }
    bool isSpaceWindow() const { return m_isSpace; }

    static const char *const CommandDismiss;                              // "dismissGroupMember"
    static const char *const CommandDisband;                              // "disband"
    static const char *const CommandLeave;                                // "leaveGroup"
    static const char *const ItemKick;                                    // "group_kick"
    static const char *const ItemDisband;                                 // "group_disband"
    static const char *const ItemLeave;                                   // "group_leave"
    static const char *const PropertyMemberId;                            // "MemberId"
    static const char *const ChildIconFocus;                              // child "IconFocus" of a member page

protected:
    virtual ~SwgCuiGroup();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiGroup();
    SwgCuiGroup(const SwgCuiGroup &);
    SwgCuiGroup &operator=(const SwgCuiGroup &);

    UIPage *m_composite;                                                  // +0x88 "composite" (UIComposite, type 0x11)
    UIPage *m_sample;                                                     // +0x8c a duplicate of the "sample" page, held
    std::vector<SwgCuiMfdStatus *> *m_panels;                             // +0x90
    MessageDispatch::Callback *m_callback;                                // +0x94
    bool m_mouseDown;                                                     // +0x98
    NetworkId m_contextTarget;                                            // +0xa0
    bool m_userResized;                                                   // +0xa8
    bool m_isSpace;                                                       // +0xac
};

#endif
