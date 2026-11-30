// SwgCuiInventoryContainerFilter.h -- the hook a page installs on an inventory container view (SwgCuiInventoryContainer::setFilter): it may take over the UI messages of
// the icons and brings the icon callback of the page.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CONTAINERS_PROVIDERS_SWGCUIINVENTORYCONTAINERFILTER_H
#define SWG_CLIENT_SWGUSERINTERFACE_CONTAINERS_PROVIDERS_SWGCUIINVENTORYCONTAINERFILTER_H

class CuiIconManagerCallback;
class UIWidget;
struct UIMessage;

class SwgCuiInventoryContainerFilter
{
public:
    explicit SwgCuiInventoryContainerFilter(CuiIconManagerCallback *callback = nullptr) : iconCallback(callback) {}
    virtual bool overrideMessage(const UIWidget *widget, const UIMessage &msg) const;
    virtual ~SwgCuiInventoryContainerFilter() {}

    CuiIconManagerCallback *iconCallback;   // +4
};

#endif
