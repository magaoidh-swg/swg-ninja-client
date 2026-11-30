// SwgCuiCraftAssembly.h -- the assembly page of a crafting session: the slots of the draft schematic with the ingredients in them, the inventory / hopper container views the
// ingredients are dragged from, the info view of the selected ingredient and the next / back buttons.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_SWGCUICRAFTASSEMBLY_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_SWGCUICRAFTASSEMBLY_H

#include "CraftMessages.h"
#include "CuiContainerSelectionChanged.h"
#include "CuiMediator.h"
#include "NetworkId.h"
#include "SwgCuiContainerProviderFilter.h"
#include "SwgCuiInventoryContainerFilter.h"
#include "UIEventCallback.h"
#include "UITypes.h"
#include "ObjectAttributeManager.h"
#include "Vector.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

class ClientObject;
class CuiIconViewer;
class ManufactureSchematicObject;
class SwgCuiContainerProviderDefault;
class SwgCuiCraftAssemblyDialogOption;
class SwgCuiInventoryContainer;
class UIButton;
class UICheckbox;
class UIImage;
class UIImageStyle;
class UIPage;
class UITabbedPane;
class UIText;
class UIWidget;
namespace MessageDispatch { class Callback; }

class SwgCuiCraftAssembly : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;        // "WS_CraftAssembly", the CuiMediatorFactory name
    static const char *const PagePath;            // "/Craft.Assembly"
    static const char *const BaseName;            // "SwgCuiCraftAssembly", the debug name

    explicit SwgCuiCraftAssembly(UIPage &page);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnCheckboxSet(UIWidget *context);
    virtual void OnCheckboxUnset(UIWidget *context);
    virtual void OnTabbedPaneChanged(UIWidget *context);

    virtual bool close();

    bool overrideDoubleClick(const UIWidget &viewerWidget);                       // what the container icon callback calls
    void onSelectionChanged(const CuiContainerSelectionChanged::Payload &payload);
    void checkSizes();
    void onAttributesChanged(const NetworkId &id);

    // the tooltip addition of an ingredient icon: which slots the object can be put in
    static void createObjectTooltipString(const ClientObject &obj, Unicode::String &str);

    // ---- test / diagnostics access
    int getMaxNumSlots() const { return m_maxNumSlots; }
    UIButton *getButtonBack() const { return m_buttonBack; }
    UIButton *getButtonNext() const { return m_buttonNext; }
    UIText *getTextDesc() const { return m_textDesc; }
    UIText *getTextComplexity() const { return m_textComplexity; }
    UIText *getTextSchematic() const { return m_textSchematic; }
    SwgCuiInventoryContainer *getContainerHopper() const { return m_containerHopper; }
    SwgCuiInventoryContainer *getContainerInventory() const { return m_containerInventory; }
    CuiMediator *getHopperInfo() const { return m_hopperInfo; }
    UIWidget *getViewer() const { return m_viewer; }
    SwgCuiCraftAssemblyDialogOption *getDialogOption() const { return m_dialogOption; }
    UIWidget *getSlotViewer(int index) const { return const_cast<SwgCuiCraftAssembly *>(this)->findSlotViewer(index); }
    UIText *getSlotText(int index) const;
    UIText *getSlotTextLoading(int index) const;
    UIPage *getSlotQualityBar(int index) const;
    UITabbedPane *getTabs() const { return m_tabs; }
    UICheckbox *getCheckFilter() const { return m_checkFilter; }
    UIPage *getVolumeSlots() const { return m_volumeSlots; }
    UIPage *getPageUnloadHopper() const { return m_pageUnloadHopper; }
    UIPage *getPageUnloadInventory() const { return m_pageUnloadInventory; }
    ClientObject *getDummyObject() const { return m_dummyObject; }
    SwgCuiContainerProviderDefault *getContainerProviderInventory() const { return m_containerProviderInventory; }
    SwgCuiContainerProviderDefault *getContainerProviderHopper() const { return m_containerProviderHopper; }
    SwgCuiInventoryContainerFilter *getContainerFilter() const;
    SwgCuiContainerProviderFilter *getProviderFilter() const;
    int getSelectedSlot() const { return m_selectedSlot; }
    int getHoverSlot() const { return m_hoverSlot; }
    const std::string &getOverrideShaderName() const { return m_overrideShaderName; }
    const std::pair<uint32_t, uint32_t> &getCurrentDraftSchematic() const { return m_currentDraftSchematic; }
    UIColor getColorRequiredFilled() const { return m_colorRequiredFilled; }
    UIColor getColorRequiredEmpty() const { return m_colorRequiredEmpty; }
    UIColor getColorOptionalFilled() const { return m_colorOptionalFilled; }
    UIColor getColorOptionalEmpty() const { return m_colorOptionalEmpty; }
    UIColor getColorRequiredEmptyInvalid() const { return m_colorRequiredEmptyInvalid; }
    UIColor getColorOptionalEmptyInvalid() const { return m_colorOptionalEmptyInvalid; }

    // the private members the tests drive (the original calls them from the message receivers only)
    void resetSlotsForTest() { resetSlots(); }
    void updateIconStateForTest(const ClientObject *selected, bool showBlocked, bool handleViewer) { updateIconState(selected, showBlocked, handleViewer); }
    bool objectCanGoInSlotForTest(const ClientObject &obj, int slotNum, int &slotContents, int &slotMaxContents, int &optionIndex)
    {
        return objectCanGoInSlot(obj, slotNum, slotContents, slotMaxContents, optionIndex);
    }
    void updateQualityBarForTest(int i) { updateQualityBar(i); }
    void updateSchematicTextForTest() { updateSchematicText(); }

protected:
    virtual void performActivate();
    virtual void performDeactivate();
    virtual ~SwgCuiCraftAssembly();

private:
    SwgCuiCraftAssembly();
    SwgCuiCraftAssembly(const SwgCuiCraftAssembly &);
    SwgCuiCraftAssembly &operator=(const SwgCuiCraftAssembly &);

    typedef std::vector<UIText *> TextVector;
    typedef std::vector<UIWidget *> ViewerVector;
    typedef std::vector<UIImage *> IconVector;
    typedef std::vector<UIPage *> QualityBarVector;

public:
    class ContainerFilter;
    class ProviderFilter;

private:
    friend class ProviderFilter;

    UIWidget *findSlotViewer(const UIWidget *context);
    int findSlotViewerIndex(const UIWidget *context);
    UIWidget *findSlotViewer(int index);
    void hoverSlot(UIWidget *slotViewer);
    Vector findSlotPosition_o(int index);

    void onComplexityChange(const ClientObject &target);
    void onManufactureSchematicChange(const ManufactureSchematicObject &schem);
    void onSlotTransferStatusChanged(const bool &);
    void onStageChange(const int &stage);
    void onSessionEnded(const bool &);
    void onAssembling(const int &);
    void onDoneAssembling(const int &);

    void resetSlots();
    void enableSlots();
    void updateIconState(const ClientObject *selectedObj, bool showBlocked, bool handleViewer);
    bool objectCanGoInSlot(const ClientObject &obj, int slotNum, int &slotContents, int &slotMaxContents, int &optionIndex);
    void updateSchematicText();
    void updateQualityBar(int i);

    SwgCuiInventoryContainer *getActiveContainer();                               // the page's container: the hopper's when it is active, else the inventory's

    TextVector *m_textSlots;                                  // +88
    TextVector *m_textLoadingSlots;                           // +8C
    ViewerVector *m_viewerSlots;                              // +90
    IconVector *m_iconSlots;                                  // +94 (never filled: null entries)
    QualityBarVector *m_qualityBarSlots;                      // +98
    int m_maxNumSlots;                                        // +9C
    UIButton *m_buttonBack;                                   // +A0 "buttonBack"
    UIButton *m_buttonNext;                                   // +A4 "buttonNext"
    UIText *m_textDesc;                                       // +A8 "textDesc"
    UIText *m_textComplexity;                                 // +AC "textComplexity"
    UIText *m_textSchematic;                                  // +B0 "textSchematic"
    SwgCuiInventoryContainer *m_containerHopper;              // +B4 "containerHopper"
    SwgCuiInventoryContainer *m_containerInventory;           // +B8 "containerInventory"
    CuiMediator *m_hopperInfo;                                // +BC SwgCuiInventoryInfo "hopperInfo"
    UIWidget *m_viewer;                                       // +C0 "viewer" (CuiWidget3dObjectListViewer)
    int m_selectedSlot;                                       // +C4
    int m_hoverSlot;                                          // +C8
    Vector m_selectedTarget;                                  // +CC
    Vector m_hoverTarget;                                     // +D8
    MessageDispatch::Callback *m_callback;                    // +E4
    UIColor m_colorRequiredFilled;                            // +E8
    UIColor m_colorRequiredEmpty;                             // +EC "colorReqEmpty"
    UIColor m_colorOptionalFilled;                            // +F0
    UIColor m_colorOptionalEmpty;                             // +F4 "colorOptEmpty"
    UIColor m_colorRequiredEmptyInvalid;                      // +F8 "colorReqEmptyInvalid"
    UIColor m_colorOptionalEmptyInvalid;                      // +FC "colorOptEmptyInvalid"
    SwgCuiCraftAssemblyDialogOption *m_dialogOption;          // +100 "dialogOption"
    ContainerFilter *m_containerFilter;                       // +104
    ProviderFilter *m_providerFilter;                         // +108
    ClientObject *m_dummyObject;                              // +10C "object/resource_container/shared_simple.iff"
    bool m_transitionForward;                                 // +110
    std::string m_overrideShaderName;                         // +114 "overrideShader"
    UIPage *m_pageUnloadHopper;                               // +120 "pageUnloadHopper"
    UIPage *m_pageUnloadInventory;                            // +124 "pageUnloadInventory"
    UIImageStyle *m_iconSlotInvalid;                          // +128
    UIImageStyle *m_iconSlotValid;                            // +12C
    UIImageStyle *m_iconSlotValidBlocked;                     // +130
    UIColor m_iconColorInvalid;                               // +134 red
    UIColor m_iconColorValid;                                 // +138 green
    UIColor m_iconColorValidBlocked;                          // +13C yellow
    SwgCuiContainerProviderDefault *m_containerProviderInventory;   // +140
    SwgCuiContainerProviderDefault *m_containerProviderHopper;      // +144
    UITabbedPane *m_tabs;                                     // +148 "tabs"
    UICheckbox *m_checkFilter;                                // +14C "checkFilter"
    UIPage *m_volumeSlots;                                    // +150 "volumeSlots" (UIVolumePage)
    std::pair<uint32_t, uint32_t> m_currentDraftSchematic;    // +154
};

#endif
