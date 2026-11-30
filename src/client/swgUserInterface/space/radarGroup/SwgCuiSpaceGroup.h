// SwgCuiSpaceGroup.h -- the group window of the space HUD: one status entry (name, shield / armor bars, a direction arrow or circle towards the ship) per SHIP of the
// player's group, stacked in a composite, with a collapse / expand button pair.
//
//
// Original layout (sizeof 0xa4): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 MessageDispatch::Callback * | +0x8c UIComposite *members ("members") | +0x90 UIPage *sample
// ("sample") | +0x94 UIButton *collapse ("buttoncollapse") | +0x98 UIButton *expand ("buttonexpand") | +0x9c int numberOfMembers | +0xa0 bool collapsed | +0xa1 bool dirty.
// Seven transceivers are connected in the constructor (GroupObject MembersChanged / MemberAdded / MemberRemoved / MemberShipsChanged / MemberShipAdded / MemberShipRemoved and
// CreatureObject GroupChanged); every handler only sets the dirty byte.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACEGROUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACEGROUP_H

#include "CuiMediator.h"
#include "GroupObject.h"
#include "NetworkId.h"
#include "UIEventCallback.h"
#include "Unicode.h"

#include <utility>
#include <vector>

class CreatureObject;
class UIButton;
class UIComposite;
class UIPage;
class UIWidget;
namespace MessageDispatch { class Callback; }

// The per ship record the entry pages are filled from (GroupData, layout +0 NetworkId ship | +8 name | +0x14 float distance | +0x18 int passengers | +0x1c float
// shield | +0x20 float armor | +0x24 bool outOfRange | +0x25 bool leader | +0x26 bool playerShip).
struct SwgCuiSpaceGroupData
{
    SwgCuiSpaceGroupData();
    NetworkId ship;
    Unicode::String name;
    float distanceFromPlayer;
    int numberOfPassengers;
    float shield;
    float armor;
    bool outOfRange;
    bool leader;
    bool playerShip;
};

namespace SwgCuiSpaceGroupNamespace
{
    // the data property names the entry pages carry (statics, initialised)
    extern const char *const ShipNetworkID;             // "ShipNetworkID"
    extern const char *const LocalizedDisplayName;      // "LocalizedDisplayName"
    extern const char *const IsLeader;                  // "IsLeader"
    extern const char *const IsPlayerShip;              // "IsPlayerShip"
    extern const char *const NumberOfPassengers;        // "NumberOfPassengers"

    float distanceFromPlayer(const Object *object);                                         // the player of Game::getPlayer, 0.0 without either
    void setHealth(UIPage &entry, float shield, float armor);
    void populateMemberData(UIPage &entry, const SwgCuiSpaceGroupData &data);
    void updateMemberLocationArrow(UIPage &entry, const Object *ship);
    void updateInformation(UIPage &entry);
    NetworkId getShipNetworkId(const UIBaseObject &entry);
    Unicode::String getLocalizedDisplayName(const UIBaseObject &entry);
    bool getIsLeader(const UIBaseObject &entry);
    bool getIsPlayerShip(const UIBaseObject &entry);
    int getNumberOfPassengers(const UIBaseObject &entry);
}

class SwgCuiSpaceGroup : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;          // "SwgCuiSpaceGroupStatus"

    explicit SwgCuiSpaceGroup(UIPage &page);

    // the steps SwgCuiHudWindowManagerSpace performs around the constructor: the "GroupStatus" page is shown then hidden, the mediator is
    // built, setSettingsAutoSizeLocation(true, true), setStickyVisible(true), activate; the caller adds it to the HUD workspace
    // For a host WITHOUT the space HUD window manager only: SwgCuiHudWindowManagerSpace (space/hud, SpaceHudHost) performs these steps itself and asks SpaceHud::registerHudMediator
    // for the bare constructor; register `[](UIPage &page) { return new SwgCuiSpaceGroup(page); }` under "SwgCuiSpaceGroup", NOT this function (the steps would run twice).
    static SwgCuiSpaceGroup *createForHud(UIPage &groupStatusPage);

    // ---- UIEventCallback (the sub-object at +0x84) ----------------------------------------------------------------------------------------------------------
    virtual void OnButtonPressed(UIWidget *context);

    // ---- CuiMediator --------------------------------------------------------------------------------------------------------------------------------------------
    virtual void update(float deltaTimeSecs);

    // ---- the seven message handlers (each sets the dirty byte) --------------------------------------------------------------------------------------------------
    void onMembersChanged(const GroupObject &group);
    void onMemberAdded(const std::pair<GroupObject *, const GroupObject::GroupMember *> &payload);
    void onMemberRemoved(const std::pair<GroupObject *, const GroupObject::GroupMember *> &payload);
    void onGroupChanged(const CreatureObject &creature);
    void onMemberShipsChanged(const GroupObject &group);
    void onMemberShipAdded(const std::pair<GroupObject *, const GroupObject::GroupShipFormationMember *> &payload);
    void onMemberShipRemoved(const std::pair<GroupObject *, const GroupObject::GroupShipFormationMember *> &payload);

    // one entry page per ship of the player's group (only the first while collapsed)
    void populateData();

    // test / tool access
    UIComposite *getMembers() const { return m_members; }
    UIPage *getSample() const { return m_sample; }
    UIButton *getCollapseButton() const { return m_collapse; }
    UIButton *getExpandButton() const { return m_expand; }
    int getNumberOfMembers() const { return m_numberOfMembers; }
    bool isCollapsed() const { return m_collapsed; }
    bool isDirty() const { return m_dirty; }

protected:
    virtual ~SwgCuiSpaceGroup();
    virtual void performActivate();                             // slot 9: updating on, dirty
    virtual void performDeactivate();                           // slot 10: updating off

private:
    SwgCuiSpaceGroup();
    SwgCuiSpaceGroup(const SwgCuiSpaceGroup &);
    SwgCuiSpaceGroup &operator=(const SwgCuiSpaceGroup &);

    MessageDispatch::Callback *m_callback;      // +0x88
    UIComposite *m_members;                     // +0x8c
    UIPage *m_sample;                           // +0x90
    UIButton *m_collapse;                       // +0x94
    UIButton *m_expand;                         // +0x98
    int m_numberOfMembers;                      // +0x9c
    bool m_collapsed;                           // +0xa0
    bool m_dirty;                               // +0xa1
};

#endif
