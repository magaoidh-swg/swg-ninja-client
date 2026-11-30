// CuiIMEIndicator.h -- the indicator window part of CuiIMEManager: the name of the IME indicator window the interface kind uses and its (de)activation.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISC_CUIIMEINDICATOR_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISC_CUIIMEINDICATOR_H

#include <string>

namespace CuiIMEIndicator
{
    void setIndicator(const char *windowName);
    void activate(bool activate);
    const std::string &getIndicatorName();              // the name stored at +4 (empty: none)
    void reset();                                       // forgets the name (tests)
}

#endif
