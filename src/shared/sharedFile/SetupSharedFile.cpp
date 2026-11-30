// SetupSharedFile.cpp -- see SetupSharedFile.h.
#include "SetupSharedFile.h"
#include "ConfigSharedFile.h"
#include "FileClasses.h"
#include "FileStreamer.h"
#include "Iff.h"
#include "TreeFile.h"

void SetupSharedFile::install(bool useFileStreamerThread, unsigned int skuBits)
{
    ConfigSharedFile::install();
    FileStreamerFile::install();
    FileStreamer::install(useFileStreamerThread);
    // OsFile::install is empty
    TreeFile::install(skuBits);
    MemoryFile::install();
    ZlibFile::install();
    Iff::install();
}
