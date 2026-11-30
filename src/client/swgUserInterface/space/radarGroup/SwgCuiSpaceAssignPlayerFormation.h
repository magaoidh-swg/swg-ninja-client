// SwgCuiSpaceAssignPlayerFormation.h -- the window in which the leader of a space group chooses the flight formation and drags each player of the group onto a place of the
// formation: a list of formation names, a picture of the formation with one slot per ship and the members of the group to drop onto the slots.  "Done" closes the window and sends
// the formation and the slot of every player to the server (the commands setFormation and setFormationSlot).
//
//
// Original layout (sizeof 0xd8): UIEventCallback (4) | +4 CuiMediator (0x84) | +0x88 MessageDispatch::Callback * | +0x8c UIButton *buttonDone | +0x90 UIVolumePage *volumeMembers |
// +0x94 UIVolumePage *volumeFormations | +0x98 UIPage *formationShips | +0x9c UIText *formationNameText | +0xa0 UIButton *formationButtonNameSample | +0xa4 UIPage *playerSample |
// +0xa8 UIPage *shipSample | +0xac vector<UIPage *> playerData | +0xb8 vector<UIPage *> playerShips | +0xc4 vector<string> formationNames | +0xd0 int currentFormation |
// +0xd4 float elapsedTime (never read).
// The pages of the lists are duplicates of the samples; their data lives in properties (IsPlayer / IsShip / IsFormationName, Index, ShipCurrentPlayerIndex,
// PlayerCurrentShipIndex, PlayerName, PlayerNetworkID, FormationNameIndex).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACEASSIGNPLAYERFORMATION_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACEASSIGNPLAYERFORMATION_H

#include "CreatureObject.h"
#include "CuiMediator.h"
#include "GroupObject.h"
#include "NetworkId.h"
#include "UIEventCallback.h"
#include "Vector.h"
#include "Vector2d.h"

#include <string>
#include <utility>
#include <vector>

class UIButton;
class UIPage;
class UIText;
class UIVolumePage;
class UIWidget;
struct UIMessage;
namespace MessageDispatch { class Callback; }

namespace SwgCuiSpaceAssignPlayerFormationNamespace
{
    // the names of the page properties (the static UILowerStrings, initialised in this order)
    extern const char *const IsPlayer;
    extern const char *const IsShip;
    extern const char *const IsFormationName;
    extern const char *const Index;
    extern const char *const ShipCurrentPlayerIndex;
    extern const char *const PlayerCurrentShipIndex;
    extern const char *const PlayerName;
    extern const char *const PlayerNetworkID;
    extern const char *const FormationNameIndex;

    const float TimeUntilGroupCheck = 5.0f;                  // cs_timeUntilGroupCheck (no code reads it in this build)

    void setTextValue(UIText *uiText, const std::string &text);                                     // pre-localized text, truncated to 31 characters
    void setTextValue(const UIPage *uiPage, const std::string &text);                               // the child "text"
    void setTextValue(UIButton *uiButton, const std::string &text);
    UIBaseObject *duplicateObjectAsPlayer(const UIBaseObject *uiBaseObject);
    UIBaseObject *duplicateObjectAsShip(const UIBaseObject *uiBaseObject);
    UIBaseObject *duplicateObjectAsFormationName(const UIBaseObject *uiBaseObject);
    bool isPlayer(const UIBaseObject *uiBaseObject);
    bool isShip(const UIBaseObject *uiBaseObject);
    bool isFormationName(const UIBaseObject *uiBaseObject);
    int getPlayerIndex(const UIBaseObject *uiBaseObject);
    void setPlayerIndex(UIBaseObject *uiBaseObject, int index);
    int getPlayerCurrentShipIndex(const UIBaseObject *uiBaseObject);
    void setPlayerCurrentShipIndex(UIBaseObject *uiBaseObject, int index);
    int getShipIndex(const UIBaseObject *uiBaseObject);
    void setShipIndex(UIBaseObject *uiBaseObject, int index);
    int getShipCurrentPlayerIndex(const UIBaseObject *uiBaseObject);
    void setShipCurrentPlayerIndex(UIBaseObject *uiBaseObject, int index);
    void populatePlayerData(UIPage *uiPlayerPage, const GroupObject::GroupMember &data);
    void populateShipData(UIPage *uiShipPage, const GroupObject::GroupMember &data);
    void clearShipOfPlayerData(UIPage *uiShipPage);
    void populateShipWithPlayerData(UIPage *uiShipPage, UIPage *uiPlayerPage);
    NetworkId getPlayerNetworkId(const UIBaseObject *uiBaseObject);
    NetworkId getShipNetworkId(const UIBaseObject *uiBaseObject);
    int getFormationNameIndex(const UIBaseObject *uiBaseObject);
    void setFormationNameIndex(UIBaseObject *uiBaseObject, int index);
    Vector minimumValues(const Vector &vector1, const Vector &vector2);
    Vector maximumValues(const Vector &vector1, const Vector &vector2);
    Vector2d minimumValues(const Vector2d &vector2d1, const Vector2d &vector2d2);
    Vector2d maximumValues(const Vector2d &vector2d1, const Vector2d &vector2d2);
}

class SwgCuiSpaceAssignPlayerFormation : public UIEventCallback, public CuiMediator
{
public:
    typedef std::vector<UIPage *> PageList;
    typedef std::vector<std::string> FormationNameList;

    static const char *const MediatorName;                  // "SwgCuiSpaceAssignPlayerFormation"
    static const char *const PagePath;                      // "/space.formation"

    explicit SwgCuiSpaceAssignPlayerFormation(UIPage &page);

    // UIEventCallback -
    virtual void OnButtonPressed(UIWidget *context);
    virtual bool OnMessage(UIWidget *context, const UIMessage &message);

    // the group messages -
    void onMembersChanged(const GroupObject &group);
    void onGroupChanged(const CreatureObject &creature);
    void onMemberAdded(const std::pair<GroupObject *, const GroupObject::GroupMember *> &payload);
    void onMemberRemoved(const std::pair<GroupObject *, const GroupObject::GroupMember *> &payload);
    void onMemberShipsChanged(const GroupObject &group);
    void onMemberShipAdded(const std::pair<GroupObject *, const GroupObject::GroupShipFormationMember *> &payload);
    void onMemberShipRemoved(const std::pair<GroupObject *, const GroupObject::GroupShipFormationMember *> &payload);

    // drops the player page `playerWidget` on the ship page `shipWidget` (the ship it stood on is emptied or takes the player that stood on the target)
    void associatePlayerWithShip(UIWidget *playerWidget, UIWidget *shipWidget) const;
    void populateFormationNames();
    void populateGroupMembersAndShips();
    void updateShipLayoutForCurrentFormation();
    void updateServer() const;

    // test access
    const PageList &getPlayerData() const { return m_playerData; }
    const PageList &getPlayerShips() const { return m_playerShips; }
    const FormationNameList &getFormationNames() const { return m_formationNames; }
    int getCurrentFormation() const { return m_currentFormation; }
    void setCurrentFormation(int index) { m_currentFormation = index; }
    UIButton *getDoneButton() const { return m_done; }
    UIVolumePage *getVolumeMembers() const { return m_volumeMembers; }
    UIVolumePage *getVolumeFormations() const { return m_volumeFormations; }
    UIPage *getFormationShips() const { return m_formgraphShips; }
    UIText *getFormationNameText() const { return m_formationNameText; }
    UIPage *getPlayerSample() const { return m_playerSample; }
    UIPage *getShipSample() const { return m_shipSample; }

protected:
    virtual ~SwgCuiSpaceAssignPlayerFormation();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiSpaceAssignPlayerFormation();
    SwgCuiSpaceAssignPlayerFormation(const SwgCuiSpaceAssignPlayerFormation &);
    SwgCuiSpaceAssignPlayerFormation &operator=(const SwgCuiSpaceAssignPlayerFormation &);

    MessageDispatch::Callback *m_callback;                  // +0x88
    UIButton *m_done;                                       // +0x8c
    UIVolumePage *m_volumeMembers;                          // +0x90
    UIVolumePage *m_volumeFormations;                       // +0x94
    UIPage *m_formgraphShips;                               // +0x98
    UIText *m_formationNameText;                            // +0x9c
    UIButton *m_formationButtonNameSample;                  // +0xa0
    UIPage *m_playerSample;                                 // +0xa4
    UIPage *m_shipSample;                                   // +0xa8
    PageList m_playerData;                                  // +0xac
    PageList m_playerShips;                                 // +0xb8
    FormationNameList m_formationNames;                     // +0xc4
    int m_currentFormation;                                 // +0xd0
    float m_elapsedTime;                                    // +0xd4
};

#endif
