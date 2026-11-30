// see GraphicsHost.h
#include "clientGraphics/GraphicsHost.h"
#include "Log.h"

#include <set>
#include <string>

namespace
{
    GraphicsHost s_host = {};
    GraphicsFileSource s_files = {};
}

const GraphicsHost &GraphicsHostServices::get() { return s_host; }
void GraphicsHostServices::set(const GraphicsHost &host) { s_host = host; }
void GraphicsHostServices::reset() { s_host = GraphicsHost(); }

void GraphicsHostServices::unimplemented(const char *what)
{
    static std::set<std::string> reported;
    if (reported.insert(what).second)
        Log::write("UNIMPLEMENTED %s (no provider installed, see GraphicsHost.h)", what);
}

HWND__ *GraphicsHostServices::getWindow()
{
    if (s_host.getWindow)
        return s_host.getWindow();
    unimplemented("Os::getWindow");
    return nullptr;
}

bool GraphicsHostServices::engineOwnsWindow()
{
    if (s_host.engineOwnsWindow)
        return s_host.engineOwnsWindow();
    unimplemented("Os::engineOwnsWindow");
    return false;
}

bool GraphicsHostServices::isApplicationActive()
{
    if (s_host.isApplicationActive)
        return s_host.isApplicationActive();
    unimplemented("Os application-active flag");
    return false;
}

void GraphicsHostServices::registerFloatOption(float *variable, const char *section, const char *name)
{
    if (s_host.registerFloatOption)
        s_host.registerFloatOption(variable, section, name);
    else
        unimplemented("LocalMachineOptionManager::registerOption(float)");
}

void GraphicsHostServices::registerIntOption(int *variable, const char *section, const char *name)
{
    if (s_host.registerIntOption)
        s_host.registerIntOption(variable, section, name);
    else
        unimplemented("LocalMachineOptionManager::registerOption(int)");
}

bool GraphicsHostServices::noteModuleLoaded(const char *fileName)
{
    // returns 0 when its (debug-only) callback list is empty: that is exactly the "no provider" behaviour, no log needed.
    return s_host.noteModuleLoaded ? s_host.noteModuleLoaded(fileName) : false;
}

void GraphicsFileSources::set(const GraphicsFileSource &source) { s_files = source; }
const GraphicsFileSource &GraphicsFileSources::get() { return s_files; }

bool GraphicsFileSources::openFile(const char *fileName, std::vector<uint8_t> &data)
{
    if (!s_files.openFile)
    {
        GraphicsHostServices::unimplemented("TreeFile::open (texture file source)");
        return false;
    }
    return s_files.openFile(fileName, data);
}
