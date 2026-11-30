// SwgCuiCraftAssemblyDialogOption.h -- the little dialog the assembly page opens when an ingredient fits more than one option of a draft schematic slot: a list of the valid
// options with a description each; OK transfers the object into the slot with the chosen option.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_SWGCUICRAFTASSEMBLYDIALOGOPTION_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_SWGCUICRAFTASSEMBLYDIALOGOPTION_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

class CachedNetworkId;
class ClientObject;
class UIButton;
class UIList;
class UIText;

class SwgCuiCraftAssemblyDialogOption : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;      // "SwgCuiCraftAssemblyDialogOption", the debug name

    explicit SwgCuiCraftAssemblyDialogOption(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);

    // lists the options of slot `slotIndex` that `transferringObject` can fill, or transfers right away when there is exactly one (or `optionIndex` >= 0)
    void setSlot(const ClientObject &transferringObject, int slotIndex, int optionIndex = -1);

    // ---- test / diagnostics access
    UIButton *getButtonOk() const { return m_buttonOk; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UIList *getList() const { return m_list; }
    UIText *getText() const { return m_text; }
    const CachedNetworkId &getObject() const { return *m_object; }
    int getSlotIndex() const { return m_slotIndex; }

protected:
    virtual void performActivate();
    virtual void performDeactivate();
    virtual ~SwgCuiCraftAssemblyDialogOption();

private:
    SwgCuiCraftAssemblyDialogOption();
    SwgCuiCraftAssemblyDialogOption(const SwgCuiCraftAssemblyDialogOption &);
    SwgCuiCraftAssemblyDialogOption &operator=(const SwgCuiCraftAssemblyDialogOption &);

    void update();
    void completeTransfer(int optionIndex);

    UIButton *m_buttonOk;                   // +88  "buttonOk"
    UIButton *m_buttonCancel;               // +8C  "buttonCancel"
    UIList *m_list;                         // +90  "list"
    UIText *m_text;                         // +94  "text"
    CachedNetworkId *m_object;              // +98
    int m_slotIndex;                        // +9C
};

#endif
