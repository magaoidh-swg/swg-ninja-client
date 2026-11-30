// CuiIMEIndicator.cpp -- see CuiIMEIndicator.h.
#include "CuiIMEIndicator.h"

#include "CuiMediatorFactory.h"

namespace
{
    std::string s_indicatorName;     // CuiIMEManager +4 (the original keeps the caller's string pointer; the callers pass literals)
    bool s_imeEnabled = false;       // the Win32 IME's own enabled flag (GetEnabled), set only by its SetEnabled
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
    if (activateIt && s_imeEnabled)    // this manager's own GetEnabled, NOT the UI's IME manager
    {
        CuiMediatorFactory::activateInWorkspace(s_indicatorName.c_str(), false, true);
        return;
    }
    CuiMediatorFactory::deactivateInWorkspace(s_indicatorName.c_str());
}

const std::string &CuiIMEIndicator::getIndicatorName() { return s_indicatorName; }

bool CuiIMEIndicator::isEnabled() { return s_imeEnabled; }

void CuiIMEIndicator::setEnabled(bool enabled) { s_imeEnabled = enabled; }

void CuiIMEIndicator::reset() { s_indicatorName.clear(); s_imeEnabled = false; }
