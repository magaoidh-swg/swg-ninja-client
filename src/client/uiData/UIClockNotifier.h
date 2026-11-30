// UIClockNotifier.h -- the observer side of the UI clock: the per-frame notification server the widgets listen to for their animation / auto-scroll updates.
#ifndef SWG_CLIENT_UIDATA_UICLOCKNOTIFIER_H
#define SWG_CLIENT_UIDATA_UICLOCKNOTIFIER_H

#include "UINotification.h"

namespace UIClockNotifier
{
    // the notification server of UIClock::gUIClock
    UINotificationServer &server();
}

#endif
