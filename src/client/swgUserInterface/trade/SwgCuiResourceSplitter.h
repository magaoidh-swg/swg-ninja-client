// SwgCuiResourceSplitter.h -- the dialog that splits a quantity off a resource container or a factory crate ("/pda.SplitResource.main", mediator name "ResourceSplitter"): a
// slider and a text box choose the amount, Ok sends the split command ("resourceContainerSplit" / "factoryCrateSplit").
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TRADE_SWGCUIRESOURCESPLITTER_H
#define SWG_CLIENT_SWGUSERINTERFACE_TRADE_SWGCUIRESOURCESPLITTER_H

#include "Object.h"   // Watcher<Object> (CuiInventoryManager.h) needs the complete type
#include "CuiInventoryManager.h"
#include "CuiMediator.h"
#include "NetworkId.h"
#include "UIEventCallback.h"

namespace MessageDispatch { class Callback; }

class CuiIconViewer;
class SwgCuiSplitterViewer;
class UIButton;
class UIPage;
class UISliderbar;
class UIText;
class UITextbox;

class SwgCuiResourceSplitter : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiResourceSplitter(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnSliderbarChanged(UIWidget *context);
    virtual bool OnMessage(UIWidget *context, const UIMessage &message);

    void onSplitContainer(const CuiInventoryManager::Messages::SplitContainer::Payload &payload);

    UITextbox *getAmountTextbox() const { return m_splitAmountTextBox; }
    UIText *getMaxText() const { return m_splitMaxText; }
    UISliderbar *getSlider() const { return m_splitAmountSlider; }
    UIButton *getOkButton() const { return m_okButton; }
    UIButton *getCancelButton() const { return m_cancelButton; }
    UIText *getNameText() const { return m_textName; }
    const NetworkId &getInventoryNetworkId() const { return m_inventoryNetworkId; }
    const NetworkId &getContainerNetworkId() const { return m_containerNetworkId; }
    bool getInitializePending() const { return m_initialize; }
    CuiIconViewer *getViewer() const { return m_viewer; }

    void initialize();
    void requestSplit();

protected:
    virtual ~SwgCuiResourceSplitter();

    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiResourceSplitter(const SwgCuiResourceSplitter &);
    SwgCuiResourceSplitter &operator=(const SwgCuiResourceSplitter &);

    MessageDispatch::Callback *m_callback;          // +0x88
    UITextbox *m_splitAmountTextBox;                // +0x8c
    UIText *m_splitMaxText;                         // +0x90
    UISliderbar *m_splitAmountSlider;               // +0x94
    UIButton *m_okButton;                           // +0x98
    UIButton *m_cancelButton;                       // +0x9c
    NetworkId m_inventoryNetworkId;                 // +0xa0
    NetworkId m_containerNetworkId;                 // +0xa8
    CuiIconViewer *m_viewer;                        // +0xb0 (the widget "viewer" seen through the CuiIconViewer interface)
    SwgCuiSplitterViewer *m_splitterViewer;         // the same widget through the splitter's extra calls
    bool m_initialize;                              // +0xb4
    UIText *m_textName;                             // +0xb8
};

#endif
