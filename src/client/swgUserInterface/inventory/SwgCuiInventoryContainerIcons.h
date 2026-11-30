// SwgCuiInventoryContainerIcons.h -- the icons view of an inventory container: the object icons (CuiWidget3dObjectListViewer) in a UIVolumePage grid.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_SWGCUIINVENTORYCONTAINERICONS_H
#define SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_SWGCUIINVENTORYCONTAINERICONS_H

#include "CuiMediator.h"
#include "SwgCuiInventoryContainer.h"
#include "UIEventCallback.h"

#include <string>
#include <utility>

class ClientObject;
class CuiIconViewer;
class InventoryVolumePage;
namespace MessageDispatch { class Callback; }

class SwgCuiInventoryContainerIcons : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;   // "SwgCuiInventoryContainerIcons"

    explicit SwgCuiInventoryContainerIcons(UIPage &page);

    void setContainerMediator(SwgCuiInventoryContainer *containerMediator);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnVolumePageSelectionChanged(UIWidget *context);
    virtual void OnHoverIn(UIWidget *context);
    virtual void OnHoverOut(UIWidget *context);

    void onListReset(const bool &payload);
    void onSelection(const std::pair<int, ClientObject *> &payload);
    void onIconCallback();

    InventoryVolumePage *getVolumePage() { return m_volume; }

    // test / diagnostics access
    SwgCuiInventoryContainer *getContainerMediator() const { return m_containerMediator; }
    bool isUpdatingSelection() const { return m_updatingSelection; }
    long getOriginalIconSize() const { return m_originalIconSize; }

protected:
    virtual void performActivate();
    virtual void performDeactivate();
    virtual ~SwgCuiInventoryContainerIcons();

private:
    SwgCuiInventoryContainerIcons();
    SwgCuiInventoryContainerIcons(const SwgCuiInventoryContainerIcons &);
    SwgCuiInventoryContainerIcons &operator=(const SwgCuiInventoryContainerIcons &);

    ClientObject *findDropDestination(UIWidget &context, std::string &slotName);
    void reset();
    void updateIcons();
    void updateSelection();
    void addObjectIcon(ClientObject &obj);

    InventoryVolumePage *m_volume;                                                            // +88 "volume"
    InventoryVolumePage *m_ownedVolume;                                                       // the adapter over the real UIVolumePage (not in the original)
    MessageDispatch::Callback *m_callback;                                                    // +8C
    SwgCuiInventoryContainer *m_containerMediator;                                            // +90
    bool m_updatingSelection;                                                                 // +94
    long m_originalIconSize;                                                                  // +98
    class IconCallback;                                                                       // SwgCuiInventoryContainerIconsNamespace::MyIconCallback
    IconCallback *m_iconCallback;                                                             // +9C
};

#endif
