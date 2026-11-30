// SwgCuiShipView.h -- the ship view window ("WS_ShipView", page "/space.shipview"): the 3D view of one ship of the player's datapad with its title, the condition of the chassis
// and every installed component in percent, and the Manage / Group / Launch / Travel buttons of a space terminal.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUISHIPVIEW_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUISHIPVIEW_H

#include "CuiMediator.h"
#include "GroupObject.h"
#include "NetworkId.h"
#include "ShipObject.h"
#include "UIEventCallback.h"
#include "Watcher.h"

class CuiWidget3dObjectListViewer;
class UIButton;
class UIPage;
class UIText;
namespace MessageDispatch { class Callback; }

class SwgCuiShipView : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;                                                          // "WS_ShipView"
    static const char *const PagePath;                                                              // "/space.shipview"

    explicit SwgCuiShipView(UIPage &page);

    void setShip(ShipObject *ship);
    void setTerminal(const NetworkId &terminal);
    ShipObject *getShip() const { return m_ship.getPointer(); }

    virtual void OnButtonPressed(UIWidget *context);
    virtual void update(float deltaTimeSecs);
    void onComponentsChanged(ShipObject &ship);                                                     // ShipObject::Messages::ComponentsChanged
    // the four group callbacks of performActivate: each one runs populateGroupButton
    void onGroupMembersChanged(const GroupObject &group);                                           // GroupObject::Messages::MembersChanged
    void onCreatureGroupChanged(const CreatureObject &creature);                                    // CreatureObject::Messages::GroupChanged
    void onGroupMemberAdded(const GroupObject::Messages::MemberAdded::Payload &payload);            // GroupObject::Messages::MemberAdded
    void onGroupMemberRemoved(const GroupObject::Messages::MemberRemoved::Payload &payload);        // GroupObject::Messages::MemberRemoved

    // ---- private in the original; public for the tests --------------------------------------------------------------------------------------------------------------------------
    void clearUi();
    void populateUi();
    void setupViewer();
    void populateUiText();
    void populateGroupButton();

    UIText *getTitle() const { return m_title; }
    UIText *getStatsAttribs() const { return m_statsAttribs; }
    UIText *getStatsValues() const { return m_statsValues; }
    UIButton *getManageButton() const { return m_manageButton; }
    UIButton *getGroupButton() const { return m_groupButton; }
    UIButton *getLaunchButton() const { return m_launchButton; }
    UIButton *getTravelButton() const { return m_travelButton; }
    CuiWidget3dObjectListViewer *getShipViewer() const { return m_shipViewer; }

    static const NetworkId &getTerminal();
    static float getTimer();
    static void resetStateForTests();

    static const float UpdateSeconds;                                                               // 1.0f: the text is rebuilt this often (compared in update)
    static const float MaxRangeFromTerminal;                                                        // 16.0f (0x41800000): the window closes when the terminal is further away

protected:
    virtual ~SwgCuiShipView();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiShipView();
    SwgCuiShipView(const SwgCuiShipView &);
    SwgCuiShipView &operator=(const SwgCuiShipView &);

    MessageDispatch::Callback *m_callback;                                                          // +0x88
    Watcher<ShipObject> m_ship;                                                                     // +0x8C (vptr), the ship at +0x90
    CuiWidget3dObjectListViewer *m_shipViewer;                                                      // +0x94 "shipviewer"
    UIText *m_title;                                                                                // +0x98 "title"
    UIText *m_statsAttribs;                                                                         // +0x9C "statsattribs"
    UIText *m_statsValues;                                                                          // +0xA0 "statsvalues"
    UIButton *m_manageButton;                                                                       // +0xA4 "buttonmanage"
    UIButton *m_groupButton;                                                                        // +0xA8 "buttongroup"
    UIButton *m_launchButton;                                                                       // +0xAC "buttonlaunch"
    UIButton *m_travelButton;                                                                       // +0xB0 "buttontravel"
};

#endif
