// SwgCuiSpaceGroupLaunch.h -- the "launch into space" window of a ship owner: a list with one row per group member that stands in the same cell as the player (name, a
// status image notInvited / accepted / kicked / declined and an invite / kick / re-invite / waiting button), an OK and a Cancel button.  The invited members that accepted are
// the passengers of the launch (getAcceptedMembers, read by the ticket purchase window).
//
//
// Original layout (sizeof 0xbc): UIEventCallback (4) | +4 CuiMediator (0x84) | +0x88 MessageDispatch::Callback * | +0x8c UIButton *buttonCancel | +0x90 UIButton *buttonOk |
// +0x94 UIPage *sample | +0x98 UIComposite *members | +0x9c bool dirty | +0xa0 map<NetworkId, UIPage *> pages by member | +0xac set<Watcher<CreatureObject>> members in the cell |
// +0xb8 float elapsed.  Row data lives in properties of the row page and of every widget below it (HasMemberData, NetworkID, ImageState, ButtonState and the button kind marks).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACEGROUPLAUNCH_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACEGROUPLAUNCH_H

#include "CreatureObject.h"
#include "CuiMediator.h"
#include "GroupObject.h"
#include "GroupSpaceLaunch.h"
#include "NetworkId.h"
#include "UIEventCallback.h"
#include "Unicode.h"
#include "Watcher.h"

#include <map>
#include <set>
#include <vector>

class UIButton;
class UIComposite;
class UIPage;
class UIWidget;
namespace MessageDispatch { class Callback; }

namespace SwgCuiSpaceGroupLaunchNamespace
{
    enum ImageState { IS_none, IS_notInvited, IS_accepted, IS_kicked, IS_declinedImage };        // the switch values 1 .. 4
    enum ButtonState { BS_none, BS_invite, BS_kick, BS_reinvite, BS_waiting };

    extern const char *const HasMemberData;
    extern const char *const NetworkID;
    extern const char *const ImageStateProperty;      // "ImageState"
    extern const char *const ButtonStateProperty;     // "ButtonState"
    extern const char *const InviteButton;
    extern const char *const KickButton;
    extern const char *const ReinviteButton;
    extern const char *const WaitingButton;

    void setBaseData(UIPage &page, const NetworkId &id, const Unicode::String &name);
    void updateStatus(UIPage &page);
    bool getHasMemberData(const UIBaseObject &object);
    NetworkId getNetworkId(const UIBaseObject &object);
    void setNetworkId(UIBaseObject &object, const NetworkId &id);
    ImageState getImageState(const UIBaseObject &object);
    void setImageState(UIBaseObject &object, ImageState state);
    ButtonState getButtonState(const UIBaseObject &object);
    void setButtonState(UIBaseObject &object, ButtonState state);
    bool getIsInviteButton(const UIBaseObject &object);
    bool getIsKickButton(const UIBaseObject &object);
    bool getIsReinviteButton(const UIBaseObject &object);
    bool getIsWaitingButton(const UIBaseObject &object);
    UIWidget *getInviteButton(const UIPage &page);
    UIWidget *getKickButton(const UIPage &page);
    UIWidget *getReInviteButton(const UIPage &page);
}

class SwgCuiSpaceGroupLaunch : public UIEventCallback, public CuiMediator
{
public:
    typedef std::set<NetworkId> NetworkIdSet;
    // a creature watcher ordered by the creature's address (the key of the original's set)
    struct CreatureWatcherLess
    {
        bool operator()(const Watcher<CreatureObject> &a, const Watcher<CreatureObject> &b) const { return a.getPointer() < b.getPointer(); }
    };
    typedef std::set<Watcher<CreatureObject>, CreatureWatcherLess> CreatureWatcherSet;

    static const char *const MediatorName;                  // "SwgCuiSpaceGroupLaunch"
    static const char *const PagePath;                      // "/space.spaceGroupLaunch"

    explicit SwgCuiSpaceGroupLaunch(UIPage &page);

    // the passengers that accepted (a process wide set); reset empties it and makes the next populate forget the rows
    static const NetworkIdSet &getAcceptedMembers();
    static void resetAcceptedMembers();

    // UIEventCallback (vtable, [11]) -
    virtual void OnButtonPressed(UIWidget *context);

    // CuiMediator -
    virtual void update(float deltaTimeSecs);

    // the group messages (the labels: set the dirty byte)
    void onMembersChanged(const GroupObject &group);
    void onMemberAdded(const std::pair<GroupObject *, const GroupObject::GroupMember *> &payload);
    void onMemberRemoved(const std::pair<GroupObject *, const GroupObject::GroupMember *> &payload);
    void onGroupChanged(const CreatureObject &creature);
    // the answer of an invited member (GroupSpaceLaunch::Messages::InvitationAnswered)
    void onReceivedInvitation(const std::pair<NetworkId, bool> &answer);
    void onDeclinedInvitation(const NetworkId &id);
    void kickoutInvitedPlayer(const NetworkId &id);
    void sendInviteToPlayer(const NetworkId &id);           // waiting state + the controller message 0x436 (NetworkId)
    void reset();

    // the members of the player's group (not the player) that are players... standing in the player's cell
    static void findPotentialPassengersInSameCell(CreatureWatcherSet &membersInSameCell);
    void populate(const CreatureWatcherSet &membersInSameCell);

    // the controller message 0x436 (inviteOtherGroupMembersToLaunchIntoSpace) leaves through this function (default: GameNetwork::send of an ObjControllerMessage)
    typedef void (*InviteSender)(const NetworkId &member);
    static InviteSender &inviteSender();
    static void resetInviteSender();

    // test / tool access
    UIButton *getCancelButton() const { return m_buttonCancel; }
    UIButton *getOkButton() const { return m_buttonOk; }
    UIPage *getSample() const { return m_sample; }
    UIComposite *getMembers() const { return m_members; }
    bool isDirty() const { return m_dirty; }
    UIPage *findMemberPage(const NetworkId &id) const;
    const CreatureWatcherSet &getMembersInSameCell() const { return m_membersInSameCell; }

protected:
    virtual ~SwgCuiSpaceGroupLaunch();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiSpaceGroupLaunch();
    SwgCuiSpaceGroupLaunch(const SwgCuiSpaceGroupLaunch &);
    SwgCuiSpaceGroupLaunch &operator=(const SwgCuiSpaceGroupLaunch &);

    MessageDispatch::Callback *m_callback;      // +0x88
    UIButton *m_buttonCancel;                   // +0x8c
    UIButton *m_buttonOk;                       // +0x90
    UIPage *m_sample;                           // +0x94
    UIComposite *m_members;                     // +0x98
    bool m_dirty;                               // +0x9c
    std::map<NetworkId, UIPage *> m_memberPagesById;     // +0xa0
    CreatureWatcherSet m_membersInSameCell;     // +0xac
    float m_elapsedTimeSeconds;                 // +0xb8
};

#endif
