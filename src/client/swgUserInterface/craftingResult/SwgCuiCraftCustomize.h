// SwgCuiCraftCustomize.h -- the last window of a crafting session ("WS_CraftCustomize", page /Craft.Customize): the name of the new item, its colours (up to four colour
// pickers), an alternative appearance, a 3D preview and the number of items (a manufacture schematic) or the practice flag (a prototype).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_SWGCUICRAFTCUSTOMIZE_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_SWGCUICRAFTCUSTOMIZE_H

#include "CraftResultHost.h"
#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "Unicode.h"
#include "Watcher.h"

#include <vector>

class SwgCuiInventoryInfo;
class TangibleObject;
class UIButton;
class UICheckbox;
class UIComboBox;
class UIComposite;
class UIPage;
class UISliderbar;
class UITextbox;

namespace MessageDispatch
{
    class Callback;
}

class SwgCuiCraftCustomize : public CuiMediator, public UIEventCallback
{
public:
    enum { NumColorPickers = 4 };

    static const char *const MediatorName;      // "WS_CraftCustomize"
    static const char *const PagePath;          // "/Craft.Customize"

    explicit SwgCuiCraftCustomize(UIPage &page);

    virtual void performActivate();
    virtual void performDeactivate();
    virtual void update(float deltaTimeSecs);
    virtual bool close();

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnSliderbarChanged(UIWidget *context);
    virtual void OnTextboxChanged(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);

    // ---- views for the tests ------------------------------------------------------------------------------------------------------------------
    UIButton *getButtonNext() const { return m_buttonNext; }
    UIButton *getButtonPractice() const { return m_buttonPractice; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UIButton *getButtonReset() const { return m_buttonReset; }
    UITextbox *getTextboxName() const { return m_textboxName; }
    UITextbox *getTextboxLimit() const { return m_textboxLimit; }
    UIComboBox *getComboAppearance() const { return m_comboAppearance; }
    UISliderbar *getSliderLimit() const { return m_sliderLimit; }
    UIComposite *getCompositeColor() const { return m_compositeColor; }
    UIPage *getPageCustom() const { return m_pageCustom; }
    UICheckbox *getCheckPractice() const { return m_checkPractice; }
    CraftResultHost::ObjectListViewer *getViewer() const { return m_viewer; }
    CraftResultHost::ColorPicker *getColorPicker(int i) const { return m_colorPicker[i]; }
    SwgCuiInventoryInfo *getInfo() const { return m_info; }
    const std::vector<Watcher<TangibleObject> > &getObjects() const { return *m_objects; }
    bool getTransition() const { return m_transition; }
    bool getWasPrototype() const { return m_wasPrototype; }
    bool getIgnoreTextboxLimit() const { return m_ignoreTextboxLimit; }
    bool getPractice() const { return m_practice; }
    bool getSessionEnded() const { return m_sessionEnded; }

    void onComplete(const bool &wasPrototype);
    void onSessionEnded(const bool &normalExit);

protected:
    virtual ~SwgCuiCraftCustomize();

private:
    SwgCuiCraftCustomize(const SwgCuiCraftCustomize &);
    SwgCuiCraftCustomize &operator=(const SwgCuiCraftCustomize &);

    void setupCustomizations();
    void storeCustomizationInfo(const Unicode::String &name, int limit);

    UIButton *m_buttonNext;                              // +88
    UIButton *m_buttonPractice;                          // +8c
    UIButton *m_buttonCancel;                            // +90
    UIButton *m_buttonReset;                             // +94
    bool m_transition;                                   // +98
    MessageDispatch::Callback *m_callback;               // +9c
    UITextbox *m_textboxName;                            // +a0
    UITextbox *m_textboxLimit;                           // +a4
    bool m_wasPrototype;                                 // +a8
    UIComboBox *m_comboAppearance;                       // +ac
    UISliderbar *m_sliderLimit;                          // +b0
    UIComposite *m_compositeColor;                       // +b4
    CraftResultHost::ColorPicker *m_colorPicker[NumColorPickers];   // +b8
    UIPage *m_pageCustom;                                // +c8
    CraftResultHost::ObjectListViewer *m_viewer;         // +cc
    UICheckbox *m_checkPractice;                         // +d0
    std::vector<Watcher<TangibleObject> > *m_objects;    // +d4
    bool m_ignoreTextboxLimit;                           // +d8
    bool m_practice;                                     // +d9
    SwgCuiInventoryInfo *m_info;                         // +dc
    bool m_sessionEnded;                                 // +e0
};

#endif
