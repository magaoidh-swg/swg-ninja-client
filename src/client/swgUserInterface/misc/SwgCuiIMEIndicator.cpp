// SwgCuiIMEIndicator.cpp -- see SwgCuiIMEIndicator.h.
#include "SwgCuiIMEIndicator.h"

#include "UIPage.h"

SwgCuiIMEIndicator::SwgCuiIMEIndicator(UIPage &page)
: CuiMediator("SwgCuiIMEIndicator", page)
{
    setStickyVisible(true);
    setSettingsAutoSizeLocation(false, true);
}

SwgCuiIMEIndicator::~SwgCuiIMEIndicator()
{
}

SwgCuiIMEIndicatorSpace::SwgCuiIMEIndicatorSpace(UIPage &page)
: CuiMediator("SwgCuiIMEIndicatorSpace", page)
{
    setStickyVisible(true);
    setSettingsAutoSizeLocation(false, true);
}

SwgCuiIMEIndicatorSpace::~SwgCuiIMEIndicatorSpace()
{
}
