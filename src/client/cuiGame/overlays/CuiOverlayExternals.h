// CuiOverlayExternals.h -- the UNIMPLEMENTED log of the overlay library.
#ifndef SWG_CLIENT_CUIGAME_OVERLAYS_CUIOVERLAYEXTERNALS_H
#define SWG_CLIENT_CUIGAME_OVERLAYS_CUIOVERLAYEXTERNALS_H

namespace CuiOverlayExternals
{
    // logs "UNIMPLEMENTED: <what>" once per distinct text (never silently succeeds)
    void unimplemented(const char *what);
    // test support
    void resetUnimplementedLog();
    unsigned int getUnimplementedCount();
}

#endif
