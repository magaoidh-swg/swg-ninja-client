// SharedObjectTemplateClientData.h -- abstract DataResource base of the client-side per-template data
// (ClientObjectTemplate data blocks, created through the "clientDataFile" template parameter).
//
// The vtable is [0] the pure destructor, [1] addReference, [2] releaseReference, [3] preloadAssets, [4] garbageCollect and
// [5] the pure release.  The class has no members of its own: sizeof == sizeof(DataResource).
#ifndef SWG_SHARED_GAME_SHAREDOBJECTTEMPLATECLIENTDATA_H
#define SWG_SHARED_GAME_SHAREDOBJECTTEMPLATECLIENTDATA_H

#include "DataResource.h"

class SharedObjectTemplateClientData : public DataResource
{
public:
    virtual ~SharedObjectTemplateClientData() = 0;
protected:
    explicit SharedObjectTemplateClientData(const char *filename);
private:
    SharedObjectTemplateClientData();
    SharedObjectTemplateClientData(const SharedObjectTemplateClientData &);
    SharedObjectTemplateClientData &operator=(const SharedObjectTemplateClientData &);
};

#endif
