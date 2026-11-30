// GraphicsHost.h -- the few services the 2005 clientGraphics code calls into that are NOT part of this package:
//   * the Os window part (sharedFoundation Os::getWindow, engineOwnsWindow, application-active and the five
//     window-event hook setters) -- Os has no window code
//   * LocalMachineOptionManager::registerOption (float, int) -- shared-utility-services milestone 1
//   * the module-load notification (debug helper) and the texture file source (TreeFile::open is an instance VFS in
//     this repository, the original is a static AbstractFile factory).
// Every hook defaults to "not provided". Calling a service that has no provider logs "UNIMPLEMENTED <service>" once and behaves as the
// original does when the service reports "nothing" (null window, false, option variable keeps its default). Nothing here pretends to
// succeed: Graphics::install on a host without a window provider still runs the exact call sequence but the plugin gets window == NULL.
#ifndef SWG_CLIENT_GRAPHICS_CORE_GRAPHICSHOST_H
#define SWG_CLIENT_GRAPHICS_CORE_GRAPHICSHOST_H

#include <cstdint>
#include <vector>

struct HWND__;

struct GraphicsHost
{
    typedef void (*Handler)();
    typedef bool (*Query)();

    // ---- Os window part --------------------------------------------------------------------------------------
    HWND__ *(*getWindow)();                          // Os::getWindow
    bool    (*engineOwnsWindow)();                   // Os::engineOwnsWindow
    bool    (*isApplicationActive)();                // flag; setSystemMouseCursorPosition only warps the cursor when set
    void    (*setWindowActivatedHandler)(Handler);   // Graphics passes (re-applies the cursor clip rectangle)
    void    (*setHardwareMouseCursorQuery)(Query);   // Graphics passes (getHardwareMouseCursorEnabled)
    void    (*setOtherAdapterRectsHandler)(void *);  // Graphics passes Gl_api slot 6 (getOtherAdapterRects) or NULL on remove
    void    (*setWindowPositionHandler)(Handler);    // Graphics passes (stores the window's screen position)
    void    (*setDisplayModeChangedHandler)(Handler);// Graphics passes (forwards to Gl_api slot 3) or NULL on remove

    // ---- LocalMachineOptionManager ----------------------------------------------------------------------------
    void (*registerFloatOption)(float *variable, const char *section, const char *name);
    void (*registerIntOption)(int *variable, const char *section, const char *name);

    // ---- debug helper -------------------------------------------------------------------------------------------
    bool (*noteModuleLoaded)(const char *fileName);  // the original returns false when its callback list is empty
};

namespace GraphicsHostServices
{
    const GraphicsHost &get();
    void set(const GraphicsHost &host);              // replaces the whole table (a NULL member means "not provided")
    void reset();                                    // back to "nothing provided"

    // Logs "UNIMPLEMENTED <what>" the first time it is called for a given text.
    void unimplemented(const char *what);

    // Wrappers that apply the "not provided" fallback described above.
    HWND__ *getWindow();
    bool    engineOwnsWindow();
    bool    isApplicationActive();
    void    registerFloatOption(float *variable, const char *section, const char *name);
    void    registerIntOption(int *variable, const char *section, const char *name);
    bool    noteModuleLoaded(const char *fileName);
}

// ---------------------------------------------------------------------------------------------------------------------
// File source used by Texture::load (the original calls TreeFile::open(name, priority, allowFail) which returns an AbstractFile that
// supports read(void*, int); here the seam hands out the whole file image).
struct GraphicsFileSource
{
    // Returns true and fills `data` with the complete file when `fileName` can be opened.
    bool (*openFile)(const char *fileName, std::vector<uint8_t> &data);
    // TreeFile::isLoggingFiles (always false in the shipped client); TextureList::install opens the default texture when set.
    bool (*isLoggingFiles)();
};

namespace GraphicsFileSources
{
    void set(const GraphicsFileSource &source);
    const GraphicsFileSource &get();
    bool openFile(const char *fileName, std::vector<uint8_t> &data);   // false (+ UNIMPLEMENTED once) when no source is installed
}

#endif
