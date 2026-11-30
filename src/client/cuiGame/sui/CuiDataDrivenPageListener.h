// CuiDataDrivenPageListener.h -- the UIEventCallback a data driven (server) page puts on its page: it turns the widget notifications into
// CuiDataDrivenPage::onEvent calls with the SuiEventTypes the server subscribes to.
#ifndef SWG_CLIENT_CUIGAME_SUI_CUIDATADRIVENPAGELISTENER_H
#define SWG_CLIENT_CUIGAME_SUI_CUIDATADRIVENPAGELISTENER_H

#include "UIEventCallback.h"

class CuiDataDrivenPage;
class UIButton;

class CuiDataDrivenPageListener : public UIEventCallback
{
public:
    CuiDataDrivenPageListener(CuiDataDrivenPage *owner, UIWidget *okButton, UIWidget *cancelButton, UIWidget *closeButton);
    virtual ~CuiDataDrivenPageListener();

    virtual void OnShow(UIWidget *context);                       // onEvent(8)
    virtual void OnHide(UIWidget *context);                       // onEvent(8)
    virtual void OnEnable(UIWidget *context);                     // onEvent(3)
    virtual void OnDisable(UIWidget *context);                    // onEvent(3)
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnCheckboxSet(UIWidget *context);                // onEvent(2)
    virtual void OnCheckboxUnset(UIWidget *context);              // onEvent(2)
    virtual void OnSliderbarChanged(UIWidget *context);           // onEvent(5)
    virtual void OnTabbedPaneChanged(UIWidget *context);          // onEvent(6)
    virtual void OnVolumePageSelectionChanged(UIWidget *context); // onEvent(4)
    virtual void OnGenericSelectionChanged(UIWidget *context);    // onEvent(4)

    CuiDataDrivenPage *getOwner() const { return m_owner; }

private:
    CuiDataDrivenPageListener(const CuiDataDrivenPageListener &);
    CuiDataDrivenPageListener &operator=(const CuiDataDrivenPageListener &);

    CuiDataDrivenPage *m_owner;       // +4
    UIWidget *m_okButton;             // +8
    UIWidget *m_cancelButton;         // +0xc
    UIWidget *m_closeButton;          // +0x10
};

#endif
