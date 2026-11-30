// CuiIMEIndicator.h -- the indicator window part of CuiIMEManager: the name of the IME indicator window the interface kind uses and its (de)activation.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISC_CUIIMEINDICATOR_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISC_CUIIMEINDICATOR_H

#include <string>

namespace CuiIMEIndicator
{
    void setIndicator(const char *windowName);
    void activate(bool activateIt);
    const std::string &getIndicatorName();              // the name stored at +4 (empty: none)
    bool isEnabled();                                   // the Win32 IME's own enabled flag
    void setEnabled(bool enabled);                      // the flag part (only a Win32 IME, "ja" locale, would call it)
    void reset();                                       // forgets the name and the flag (tests)
}

#endif
