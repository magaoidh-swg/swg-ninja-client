// UIEventCallback.h -- listener interface a UIWidget notifies (OnShow/OnHide/OnEnable/...).
#ifndef SWG_CLIENT_UI_UIEVENTCALLBACK_H
#define SWG_CLIENT_UI_UIEVENTCALLBACK_H

#include "UIString.h"
#include "UITypes.h"

class UIWidget;
struct UIMessage;

class UIEventCallback
{
public:
    UIEventCallback() {}
    virtual ~UIEventCallback() {}

    virtual bool OnMessage(UIWidget *, const UIMessage &) { return true; }
    virtual void OnShow(UIWidget *) {}
    virtual void OnHide(UIWidget *) {}
    virtual void OnHoverIn(UIWidget *) {}
    virtual void OnHoverOut(UIWidget *) {}
    virtual void OnEnable(UIWidget *) {}
    virtual void OnDisable(UIWidget *) {}
    virtual void OnActivate(UIWidget *) {}
    virtual void OnDeactivate(UIWidget *) {}
    virtual void OnDrop(UIWidget *) {}
    virtual void OnWidgetDataChanged(const UIWidget *, const UINarrowString &, const UIString &) {}
    virtual void OnButtonPressed(UIWidget *) {}
    virtual void OnCheckboxSet(UIWidget *) {}
    virtual void OnCheckboxUnset(UIWidget *) {}
    virtual void OnDropdownboxSelectionChanged(UIWidget *) {}
    virtual void OnListboxSelectionChanged(UIWidget *) {}
    virtual void OnListboxDataSourceChanged(UIWidget *) {}
    virtual void OnListboxDoubleClicked(UIWidget *) {}
    virtual void OnSliderbarChanged(UIWidget *) {}
    virtual void OnSliderplaneChanged(UIWidget *) {}
    virtual void OnTextboxChanged(UIWidget *) {}
    virtual void OnTextboxOverflow(UIWidget *) {}
    virtual void OnTabbedPaneChanged(UIWidget *) {}
    virtual void OnPopupMenuSelection(UIWidget *) {}
    virtual void OnVolumePageSelectionChanged(UIWidget *) {}
    virtual void OnWidgetRectChanging(UIWidget *, UIRect &) {}
    virtual void OnWidgetRectChanged(UIWidget *) {}
    virtual void OnGenericSelectionChanged(UIWidget *) {}
    virtual void OnRunScript(UIWidget *) {}
    virtual void OnSizeChanged(UIWidget *) {}
    virtual void OnTreeRowExpansionToggled(UIWidget *, int) {}
};

#endif
