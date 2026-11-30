// SwgCuiResourceExtraction_Quantity.h -- the quantity dialog of the hopper page ("/res.QuantityPage", mediator name "WS_ResourceExtraction_Quantity"): a slider and a text box choose
// how much of a hopper resource to retrieve or discard; Ok sends the request, Cancel closes.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_SWGCUIRESOURCEEXTRACTION_QUANTITY_H
#define SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_SWGCUIRESOURCEEXTRACTION_QUANTITY_H

#include "Object.h"   // Watcher<Object> (NetworkId based containers) needs the complete type
#include "CuiMediator.h"
#include "NetworkId.h"
#include "UIEventCallback.h"
#include "UINotification.h"

namespace MessageDispatch { class Callback; }

class UIButton;
class UIPage;
class UISliderbar;
class UIText;
class UITextbox;

class SwgCuiResourceExtraction_Quantity : public CuiMediator, public UIEventCallback, public UINotification
{
public:
    explicit SwgCuiResourceExtraction_Quantity(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnSliderbarChanged(UIWidget *context);
    virtual void OnTextboxChanged(UIWidget *context);
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, Code notificationCode);

    // the resource, how much of it is in the hopper and whether the request discards it (else retrieves it into the inventory)
    void setInfo(const NetworkId &resource, float amount, bool discard);

    // the EmptyCompleted message handler
    void onEmptyCompleted(const bool &payload);

    const NetworkId &getResource() const { return m_resource; }
    bool getDiscard() const { return m_discard; }
    float getAmount() const { return m_amount; }
    bool getCloseNextFrame() const { return m_closeNextFrame; }
    UIButton *getButtonOk() const { return m_buttonOk; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UITextbox *getTextbox() const { return m_textbox; }
    UISliderbar *getSlider() const { return m_slider; }
    UIText *getTextResourceName() const { return m_textResourceName; }
    UIText *getTextRetrieval() const { return m_textRetrieval; }
    UIText *getTextDiscard() const { return m_textDiscard; }

protected:
    virtual ~SwgCuiResourceExtraction_Quantity();

    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiResourceExtraction_Quantity(const SwgCuiResourceExtraction_Quantity &);
    SwgCuiResourceExtraction_Quantity &operator=(const SwgCuiResourceExtraction_Quantity &);

    NetworkId m_resource;                   // +0x90
    UIButton *m_buttonOk;                   // +0x98
    UIButton *m_buttonCancel;               // +0x9c
    UITextbox *m_textbox;                   // +0xa0
    UISliderbar *m_slider;                  // +0xa4
    UIText *m_textResourceName;             // +0xa8
    UIText *m_textRetrieval;                // +0xac
    UIText *m_textDiscard;                  // +0xb0
    bool m_updatingText;                    // +0xb4
    bool m_discard;                         // +0xb5
    bool m_closeNextFrame;                  // +0xb6
    float m_amount;                         // +0xb8
    MessageDispatch::Callback *m_callback;  // +0xbc
};

#endif
