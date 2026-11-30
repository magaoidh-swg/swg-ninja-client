// CuiConsentManager.h -- the yes / no consent windows of the client ("askconsent", the group invitation, the server's ConsentRequestMessage).
//
#ifndef SWG_CLIENT_CUIGAME_OVERLAYS_CUICONSENTMANAGER_H
#define SWG_CLIENT_CUIGAME_OVERLAYS_CUICONSENTMANAGER_H

#include "Unicode.h"

#include <cstddef>

class CuiConsent;

class CuiConsentManager
{
public:
    typedef void (*CallbackFunction)(int id, bool response);

    static int askLocalConsent(const Unicode::String &question, CallbackFunction callback);
    static void showConsentWindow(const Unicode::String &question, int id, bool clientOnly);
    static void setWindowAtPlacement(CuiConsent *consent, int placement);
    static void handleResponse(int id, bool response);
    static void dismissLocalConsentRequest(int id);

    // ---- inspection and reset for the tests (not in the image) --------------------------------------------------------------------------------------------------
    static int getNextId();
    static size_t getConsentCount();                                                                 // map size (the local requests waiting for an answer)
    static size_t getWidgetCount();                                                                  // map size
    static size_t getPlacementCount();                                                               // map size
    static CuiConsent *findWindow(int id);                                                           // the widget map entry, null when none
    static void resetForTest();                                                                      // the three maps empty, the next id 0
};

#endif
