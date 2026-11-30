// CuiIMEIndicator.cpp -- see CuiIMEIndicator.h.
#include "CuiIMEIndicator.h"

#include "CuiMediatorFactory.h"
#include "UIIMEManager.h"
#include "UIManager.h"

namespace
{
    std::string s_indicatorName;     // CuiIMEManager +4 (the original keeps the caller's string pointer; the callers pass literals)
}

void CuiIMEIndicator::setIndicator(const char *windowName)
{
    const std::string newName = windowName ? windowName : "";
    if (!s_indicatorName.empty() && s_indicatorName != newName)
        CuiMediatorFactory::deactivateInWorkspace(s_indicatorName.c_str());      // the previous window
    s_indicatorName = newName;
}

void CuiIMEIndicator::activate(bool activateIt)
{
    if (s_indicatorName.empty())
        return;
    if (activateIt && UIManager::gUIManager().getUIIMEManager().GetEnabled())    // vtable +0x18
    {
        CuiMediatorFactory::activateInWorkspace(s_indicatorName.c_str(), false, true);
        return;
    }
    CuiMediatorFactory::deactivateInWorkspace(s_indicatorName.c_str());
}

const std::string &CuiIMEIndicator::getIndicatorName() { return s_indicatorName; }

void CuiIMEIndicator::reset() { s_indicatorName.clear(); }
