// UIClockNotifier.cpp -- see UIClockNotifier.h.
#include "UIClockNotifier.h"

#include "UIClock.h"

UINotificationServer &UIClockNotifier::server() { return UIClock::gUIClock(); }
