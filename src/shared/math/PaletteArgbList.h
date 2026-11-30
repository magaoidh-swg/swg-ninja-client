// PaletteArgbList.h -- registry of loaded palettes keyed by their (normalised) file name.
#ifndef SWG_SHARED_MATH_PALETTEARGBLIST_H
#define SWG_SHARED_MATH_PALETTEARGBLIST_H

#include "PaletteArgb.h"

class PaletteArgbList
{
public:
    static void install();
    static void remove();
    static bool isInstalled();

    // Returns a palette with its reference count incremented, or nullptr when `create` is false and the
    // palette is not tracked.
    static PaletteArgb *fetch(const CrcString &name, bool create = true);
    // drops the map entry for the palette (does not delete it)
    static void stopTracking(const PaletteArgb &palette);
    // number of tracked palettes (std::map::size)
    static size_t trackedCount();

    // registry callback "fetch palette by name without creating"; release callback
    static PaletteArgb *fetchExisting(const char *name);
    static void releasePalette(PaletteArgb *palette);
    // when the asset registry is enabled, register the "pal" handlers.  The registry entry point is a
    // parameter because the registry is not part of this package.
    typedef PaletteArgb *(*FetchHandler)(const char *);
    typedef void (*ReleaseHandler)(PaletteArgb *);
    typedef void (*RegisterFunction)(const char *extension, FetchHandler fetch, ReleaseHandler release);
    static void registerAssetHandlers(bool registryEnabled, RegisterFunction registerFunction);

private:
    struct KeyLess { bool operator()(const CrcString *a, const CrcString *b) const { return *a < *b; } };
    typedef std::map<const CrcString *, PaletteArgb *, KeyLess> Map;

    static Map             *ms_map;
    static bool             ms_installed;
    static std::recursive_mutex &lock();
};

#endif
