// SwgCuiWeaponGroupAssignment.h -- the weapon group window ("WS_WeaponGroupAssignment", page "/space.weapongroupassignment"): the groups of the piloted ship on the left, the weapons
// that are not in the selected group on the top, the ones that are on the bottom, Add / Remove between them and the attributes of the selected weapons.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUIWEAPONGROUPASSIGNMENT_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUIWEAPONGROUPASSIGNMENT_H

#include "CuiMediator.h"
#include "NetworkId.h"
#include "UIEventCallback.h"

class ShipObject;
class UIButton;
class UIList;
class UIPage;
class UIText;
struct UIMessage;
namespace MessageDispatch { class Callback; }

class SwgCuiWeaponGroupAssignment : public UIEventCallback, public CuiMediator
{
public:
    static const char *const MediatorName;                                                          // "WS_WeaponGroupAssignment"
    static const char *const PagePath;                                                              // "/space.weapongroupassignment"
    static const char *const WeaponIndexProperty;                                                   // "weaponindex" (UILowerString) of a weapon row

    explicit SwgCuiWeaponGroupAssignment(UIPage &page);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);
    void onWeaponGroupsResetForShip(const NetworkId &shipId);                                       // ShipWeaponGroupManager::Messages::WeaponGroupsResetForShip
    void updateWeaponDescriptions();

    // ---- private in the original; public for the tests ----------------------------------------------------------------------------------------------------------------
    void initializeUi();
    void initializeGroupListUi();
    void setSelectedWeaponGroup(int groupNumber);
    ShipObject *getShipObject() const;

    UIList *getWeaponGroupList() const { return m_weaponGroupList; }
    UIList *getAllWeaponsList() const { return m_allWeaponsList; }
    UIList *getWeaponsInSelectedGroupList() const { return m_weaponsInSelectedGroupList; }
    UIButton *getAddButton() const { return m_addButton; }
    UIButton *getRemoveButton() const { return m_removeButton; }
    UIText *getTextAttribsTop() const { return m_textAttribsTop; }
    UIText *getTextAttribsBottom() const { return m_textAttribsBottom; }
    const NetworkId &getShipId() const { return m_shipId; }
    int getSelectedGroup() const { return m_selectedGroup; }

protected:
    virtual ~SwgCuiWeaponGroupAssignment();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiWeaponGroupAssignment();
    SwgCuiWeaponGroupAssignment(const SwgCuiWeaponGroupAssignment &);
    SwgCuiWeaponGroupAssignment &operator=(const SwgCuiWeaponGroupAssignment &);

    UIList *m_weaponGroupList;                                                                      // +0x88 "leftlist"
    UIList *m_allWeaponsList;                                                                       // +0x8C "toplist"
    UIList *m_weaponsInSelectedGroupList;                                                           // +0x90 "bottomlist"
    UIButton *m_addButton;                                                                          // +0x94 "addbutton"
    UIButton *m_removeButton;                                                                       // +0x98 "removebutton"
    NetworkId m_shipId;                                                                             // +0xA0
    int m_selectedGroup;                                                                            // +0xA8
    MessageDispatch::Callback *m_callback;                                                          // +0xAC
    UIText *m_textAttribsTop;                                                                       // +0xB0 "topTextAttribs"
    UIText *m_textAttribsBottom;                                                                    // +0xB4 "bottomTextAttribs"
};

#endif
