// SwgCuiIMEIndicator.h -- the input method indicator window: a sticky visible window that sizes itself with its saved settings and shows the IME state through its page.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISC_SWGCUIIMEINDICATOR_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISC_SWGCUIIMEINDICATOR_H

#include "CuiMediator.h"

class UIPage;

class SwgCuiIMEIndicator : public CuiMediator
{
public:
    explicit SwgCuiIMEIndicator(UIPage &page);          // setStickyVisible(true), setSettingsAutoSizeLocation(false, true)

protected:
    virtual ~SwgCuiIMEIndicator();

private:
    SwgCuiIMEIndicator();
    SwgCuiIMEIndicator(const SwgCuiIMEIndicator &);
    SwgCuiIMEIndicator &operator=(const SwgCuiIMEIndicator &);
};

class SwgCuiIMEIndicatorSpace : public CuiMediator
{
public:
    explicit SwgCuiIMEIndicatorSpace(UIPage &page);     // setStickyVisible(true), setSettingsAutoSizeLocation(false, true)

protected:
    virtual ~SwgCuiIMEIndicatorSpace();

private:
    SwgCuiIMEIndicatorSpace();
    SwgCuiIMEIndicatorSpace(const SwgCuiIMEIndicatorSpace &);
    SwgCuiIMEIndicatorSpace &operator=(const SwgCuiIMEIndicatorSpace &);
};

#endif
