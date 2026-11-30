// SetupStrings.h -- string-table access of the SwgClientSetup reconstruction.
//
// The original loads its texts with CString::LoadString from the executable's RT_STRING resources (English 1033 and Japanese 1041 tables,
// rebuilt in SwgClientSetup.rc). The resource module defaults to the executable; tests that link the .rc into a DLL point it there.
#ifndef SWG_CLIENT_SETUP_SETUP_STRINGS_H
#define SWG_CLIENT_SETUP_SETUP_STRINGS_H

#include <string>

struct HINSTANCE__;

namespace SetupStrings
{
    void setResourceModule(HINSTANCE__ *module);
    HINSTANCE__ *getResourceModule();
    std::wstring load(unsigned int id);   // CString::LoadString: empty when the id does not exist
}

#endif
