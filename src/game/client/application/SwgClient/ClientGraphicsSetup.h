// SetupClientGraphics::install up to TextureList, plus the engine seams clientGraphics needs
// ClientGraphicsSetup.h -- wires src/client/graphics/core (the Graphics class over the recon_s2NN_r.dll plugin) into SwgClient_r.exe.
//   * GraphicsHost (Os window part, LocalMachineOptionManager) and GraphicsFileSource (texture files through the TreeFile VFS);
//   * the reconstructed steps of SetupClientGraphics::install, in the original order; the steps whose classes are not reconstructed yet
//     are logged as UNIMPLEMENTED (see ClientGraphicsSetup.cpp).
#ifndef SWG_CLIENT_APPLICATION_CLIENTGRAPHICSSETUP_H
#define SWG_CLIENT_APPLICATION_CLIENTGRAPHICSSETUP_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

class ConfigFile;
class TreeFile;

namespace ClientGraphicsSetup
{
    // Installs the GraphicsHost / GraphicsFileSource seams for `window` and `vfs` (both must outlive the graphics system).
    void installHost(HWND window, const TreeFile &vfs);

    // SetupClientGraphics::install with the client's Data (defaults); false when Graphics::install failed.
    bool install(const ConfigFile &config);

    // the screen shot key (DirectInput::setScreenShotFunction): ++[ClientGraphics] screenShotNumber, sprintf("screenShot%04d"), Graphics::screenShot(name).
    // The counter is the option registered at install, so it is saved with the local machine options and the numbering continues across runs.
    // The file is written to the current directory with the extension of the configured format (.tga / .bmp / .jpg).
    bool takeScreenShot();
}

#endif
