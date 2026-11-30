// SwgCuiShipComponentDetail.h -- the component detail window ("WS_ShipComponentDetail", page "/space.componentdetails"): the ship drawn from above as a membrane, one button per
// installed component, the numbers of the ship (speed, turn rates, hit points, shields, mass, capacitor) and, for the component whose button was pressed, its attributes and
// a health bar.  Icons on the component buttons show low hit points, low power and a disabled component.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUISHIPCOMPONENTDETAIL_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUISHIPCOMPONENTDETAIL_H

#include "CuiMediator.h"
#include "ShipObject.h"
#include "StringId.h"
#include "UIEventCallback.h"
#include "Watcher.h"

#include <string>
#include <vector>

class CuiWidget3dObjectListViewer;
class UIButton;
class UIComposite;
class UIImage;
class UIPage;
class UIText;
namespace MessageDispatch { class Callback; }

class SwgCuiShipComponentDetail : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;                                                          // "WS_ShipComponentDetail"
    static const char *const PagePath;                                                              // "/space.componentdetails"
    static const char *const SlotNameProperty;                                                      // "slotname" (UILowerString) of a slot button

    explicit SwgCuiShipComponentDetail(UIPage &page);

    void setShip(ShipObject *ship);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void update(float deltaTimeSecs);

    // ---- private in the original; public for the tests ----------------------------------------------------------------------------------------------------------------
    void populateUI();
    void updateUI();
    void clearUI();
    void updateShipSelectionVisuals() const;
    static UIButton *getButtonFromSlotPage(UIBaseObject &slotPage);
    static UIImage *getHitpointsImageFromSlotPage(UIBaseObject &slotPage);
    static UIImage *getUnpoweredImageFromSlotPage(UIBaseObject &slotPage);
    static UIImage *getDisabledImageFromSlotPage(UIBaseObject &slotPage);
    // "<localized pre label>: <value with one decimal>[<localized units>]\n" appended to text
    static void appendShipItemToText(Unicode::String &text, const StringId &preLabel, float value, const StringId &units);

    ShipObject *getShip() const { return m_ship.getPointer(); }
    CuiWidget3dObjectListViewer *getShipViewer() const { return m_shipViewer; }
    UIPage *getDetailsPage() const { return m_detailsPage; }
    UIPage *getIndicatorLine() const { return m_indicatorLine; }
    UIComposite *getSlotsComposite() const { return m_slotsComposite; }
    UIPage *getSlotSample() const { return m_slotSample; }
    UIText *getSlotInfoText() const { return m_slotInfoText; }
    UIText *getSlotName() const { return m_slotName; }
    UIPage *getHealthBar() const { return m_healthBar; }
    UIPage *getHealthBarHolster() const { return m_healthBarHolster; }
    UIText *getShipInfoText() const { return m_shipInfoText; }
    UIText *getDamageText() const { return m_damageText; }
    const std::string &getSelectedSlotName() const { return m_selectedSlotName; }
    const std::string &getLastUpdatedSlotName() const { return m_lastUpdatedSlotName; }

    static const std::vector<UIButton *> &getSlotButtons();
    static void resetStateForTests();

protected:
    virtual ~SwgCuiShipComponentDetail();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiShipComponentDetail();
    SwgCuiShipComponentDetail(const SwgCuiShipComponentDetail &);
    SwgCuiShipComponentDetail &operator=(const SwgCuiShipComponentDetail &);

    MessageDispatch::Callback *m_callback;                                                          // +0x88
    Watcher<ShipObject> m_ship;                                                                     // +0x8C (vptr), the ship at +0x90
    CuiWidget3dObjectListViewer *m_shipViewer;                                                      // +0x94 "shipviewer"
    UIPage *m_detailsPage;                                                                          // +0x98 "sampledetails"
    UIPage *m_indicatorLine;                                                                        // +0x9C "indicator"
    UIComposite *m_slotsComposite;                                                                  // +0xA0 "slots"
    UIPage *m_slotSample;                                                                           // +0xA4 "slotsample"
    UIText *m_slotInfoText;                                                                         // +0xA8 "slotinfotext"
    UIText *m_slotName;                                                                             // +0xAC "slotname"
    UIPage *m_healthBar;                                                                            // +0xB0 "healthbar"
    UIPage *m_healthBarHolster;                                                                     // +0xB4 "healthbarholster"
    UIText *m_shipInfoText;                                                                         // +0xB8 "shipinfotext"
    std::string m_selectedSlotName;                                                                 // +0xBC
    std::string m_lastUpdatedSlotName;                                                              // +0xC8
    UIText *m_damageText;                                                                           // +0xD4 "damagetext"
};

#endif
