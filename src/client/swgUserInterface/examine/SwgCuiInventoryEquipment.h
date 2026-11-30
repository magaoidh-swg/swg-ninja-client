// SwgCuiInventoryEquipment.h -- the equipment ("paperdoll") page of the inventory: a CuiWidget3dPaperdoll ("CharacterViewer") showing the worn items of a character with
// zoom in / zoom out / turn left / turn right / centre buttons and the character name ("label").
#ifndef SWG_CLIENT_SWGUSERINTERFACE_EXAMINE_SWGCUIINVENTORYEQUIPMENT_H
#define SWG_CLIENT_SWGUSERINTERFACE_EXAMINE_SWGCUIINVENTORYEQUIPMENT_H

#include "CuiMediator.h"
#include "ExamineHost.h"

class ClientObject;
class UIButton;
class UIPage;
class UIText;

namespace MessageDispatch
{
    class Callback;
}

class SwgCuiInventoryEquipment : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiInventoryEquipment(UIPage &page);

    // shows `object` (null: nothing) on the paperdoll and its name in the label
    void setObject(ClientObject *object);

    // UIEventCallback::OnButtonPressed
    virtual void OnButtonPressed(UIWidget *context);

    // the step the turn buttons rotate the character by: the float at = (float)(PI * 0.25f), initialised by (the static initialiser of the unit)
    static float getTurnStep();
    // the step the zoom buttons change the target zoom by (the float)
    static float getZoomStep() { return 0.2f; }
    // the camera box handed to CuiWidget3dPaperdoll::setObject: min (0, 0, 0), max (0, 1.65, 1.0) (stack constants 0x3fd33333 / 0x3f800000)
    static float getCameraTop() { return 1.65f; }
    static float getCameraDepth() { return 1.0f; }

    // views for the tests
    ExamineHost::Paperdoll *getPaperdoll() const { return m_paperdoll; }
    UIButton *getZoomInButton() const { return m_zoomInButton; }
    UIButton *getZoomOutButton() const { return m_zoomOutButton; }
    UIButton *getLeftButton() const { return m_leftButton; }
    UIButton *getRightButton() const { return m_rightButton; }
    UIButton *getCenterButton() const { return m_centerButton; }
    UIText *getLabel() const { return m_label; }

protected:
    virtual ~SwgCuiInventoryEquipment();

public:
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiInventoryEquipment(const SwgCuiInventoryEquipment &);
    SwgCuiInventoryEquipment &operator=(const SwgCuiInventoryEquipment &);

    ExamineHost::Paperdoll *m_paperdoll;                      // +88 ("CharacterViewer")
    UIButton *m_zoomInButton;                                 // +8c
    UIButton *m_zoomOutButton;                                // +90
    UIButton *m_leftButton;                                   // +94
    UIButton *m_rightButton;                                  // +98
    UIButton *m_centerButton;                                 // +9c
    UIText *m_label;                                          // +a0
    MessageDispatch::Callback *m_callback;                    // +a4
};

#endif
